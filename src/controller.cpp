// controller.cpp - ver explicación en controller.h
#include "controller.h"

static inline bool elapsed(uint32_t now, uint32_t since, uint32_t ms) {
  return (uint32_t)(now - since) >= ms;  // seguro ante desbordamiento de millis()
}
static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

const char* ctrlStateName(CtrlState s) {
  switch (s) {
    case CtrlState::Disabled:  return "DESACTIVADO";
    case CtrlState::NoData:    return "SIN DATOS";
    case CtrlState::NoSun:     return "SIN SOL";
    case CtrlState::Manual:    return "MANUAL";
    case CtrlState::Rising:    return "SUBIENDO";
    case CtrlState::Holding:   return "ESPERA";
    case CtrlState::Stable:    return "ESTABLE";
    case CtrlState::Falling:   return "BAJANDO";
    case CtrlState::Saturated: return "SATURADO";
    case CtrlState::OverTemp:  return "SOBRETEMPERATURA";
  }
  return "?";
}

static const uint32_t PROBE_WINDOW_MS = 12000;  // si hay bajada antes de esto, el sondeo "falló"

void Controller::reset() {
  demand_ = 0;
  failures_ = 0;
  upStreak_ = 0;
  downSeen_ = true;
  for (int k = 0; k < NUM_CH; k++) cap_[k] = 1;
  for (int i = 0; i < NUM_RELAYS; i++) { relayOn_[i] = false; relayCond_[i] = false; }
}

float Controller::capacityW() const {
  float c = 0;
  for (int k = 0; k < NUM_CH; k++)
    if (ch[k].enabled) c += ch[k].ratedW * clampf(ch[k].maxDuty, 0, 1);
  return c;
}

void Controller::setManual(int channel, float duty, uint32_t durationMs, uint32_t nowMs) {
  manualCh_ = channel;
  manualDuty_ = clampf(duty, 0, 1);
  manualUntil_ = nowMs + durationMs;
  if (manualUntil_ == 0) manualUntil_ = 1;
}

void Controller::allOff(ControlOutput& o, CtrlState s, uint32_t now) {
  demand_ = 0;
  for (int k = 0; k < NUM_CH; k++) o.duty[k] = 0;
  for (int i = 0; i < NUM_RELAYS; i++) {
    if (relayOn_[i]) { relayOn_[i] = false; relayChangeMs_[i] = now; }
    relayCond_[i] = false;
    o.relay[i] = false;
  }
  o.demandW = 0;
  o.state = s;
}

ControlOutput Controller::update(const Measurement& m, uint32_t now) {
  ControlOutput o;

  if (m.valid) { lastValidMs_ = now; everValid_ = true; }

  // --- Modo manual (pruebas de cableado). Respeta la sobretemperatura.
  if (manualUntil_ != 0) {
    if ((int32_t)(manualUntil_ - now) > 0 && !overTemp) {
      allOff(o, CtrlState::Manual, now);
      if (manualCh_ >= 0 && manualCh_ < NUM_CH) o.duty[manualCh_] = manualDuty_;
      if (manualCh_ >= NUM_CH && manualCh_ < NUM_CH + NUM_RELAYS) o.relay[manualCh_ - NUM_CH] = manualDuty_ > 0.5f;
      return o;
    }
    manualUntil_ = 0;
  }

  if (!enabled)  { allOff(o, CtrlState::Disabled, now); return o; }
  if (overTemp)  { allOff(o, CtrlState::OverTemp, now); return o; }
  if (!everValid_ || elapsed(now, lastValidMs_, p.dataTimeoutMs)) { allOff(o, CtrlState::NoData, now); return o; }
  if (!m.valid) {
    // Sin dato nuevo en este ciclo: mantener la última salida
    distribute(o, m);
    for (int i = 0; i < NUM_RELAYS; i++) o.relay[i] = relayOn_[i];
    o.demandW = demand_;
    o.state = CtrlState::Holding;
    return o;
  }
  if (m.pvInputW < p.minPvW) { allOff(o, CtrlState::NoSun, now); return o; }

  const float cap = capacityW();
  const float imp = m.gridImportW;
  const bool inverterAtMax = m.inverterActiveW >= p.inverterMaxW * (1.0f - p.inverterHeadroomPct / 100.0f);

  // Un sondeo que aguanta PROBE_WINDOW_MS sin provocar bajada = había margen => reiniciar penalización
  if (!downSeen_ && elapsed(now, lastUpMs_, PROBE_WINDOW_MS)) failures_ = 0;

  uint8_t sh = failures_ > 6 ? 6 : failures_;
  uint32_t hold = p.holdBaseMs << sh;
  if (hold > p.holdMaxMs) hold = p.holdMaxMs;

  CtrlState st;
  if (p.exportLimitW > 0) {
    st = followExport(imp, now);
  } else if (imp > p.targetImportW + p.bandW) {
    // Importando: quitar carga rápido
    float before = demand_;
    demand_ -= p.downGain * (imp - p.targetImportW);
    if (demand_ < 0) demand_ = 0;
    if (before > 0) {
      if (!downSeen_ && !elapsed(now, lastUpMs_, PROBE_WINDOW_MS) && failures_ < 250) failures_++;
      downSeen_ = true;
      lastDownMs_ = now;
    }
    upStreak_ = 0;
    st = CtrlState::Falling;
  } else if (imp < -p.bandW) {
    // Exportación real (transitorio del antivertido o falta de antivertido): subir ya
    demand_ += -imp + p.rampUpW;
    lastUpMs_ = now; downSeen_ = false;
    st = CtrlState::Rising;
  } else if (imp < p.targetImportW) {
    if (inverterAtMax) {
      st = CtrlState::Stable;  // el inversor ya da todo: no hay producción recortada que liberar
    } else if (elapsed(now, lastDownMs_, hold)) {
      // Rampa acelerada: cada subida consecutiva sin bajada intermedia sube un escalón más
      float step = p.rampUpW * (1 + upStreak_);
      if (step > p.rampMaxW) step = p.rampMaxW;
      demand_ += step;
      if (upStreak_ < 100) upStreak_++;
      lastUpMs_ = now; downSeen_ = false;
      st = CtrlState::Rising;
    } else {
      st = CtrlState::Holding;
    }
  } else {
    upStreak_ = 0;
    st = CtrlState::Stable;
  }

  demand_ = clampf(demand_, 0, cap);
  if (cap > 0 && demand_ >= cap - 1 && imp < p.targetImportW) st = CtrlState::Saturated;

  updateRelays(m, now, o);
  distribute(o, m);
  o.demandW = demand_;
  o.state = st;
  return o;
}

// Antivertido con exportación permitida: seguir una exportación pequeña, sin sondeos.
CtrlState Controller::followExport(float imp, uint32_t now) {
  const float exp = -imp;
  const float target = clampf(p.exportTargetW, 0, p.exportLimitW);
  const float err = exp - target;          // >0 sobra, <0 falta
  const float half = p.bandW / 2;
  if (err > half) {
    float step;
    if (exp >= target + 0.5f * (p.exportLimitW - target)) {
      // Exportación cerca del límite: el inversor está recortando y el excedente real
      // puede ser mucho mayor de lo que se ve. Rampa acelerada como al sondear.
      step = p.rampUpW * (1 + upStreak_);
      if (step > p.rampMaxW) step = p.rampMaxW;
      if (upStreak_ < 100) upStreak_++;
    } else {
      step = err;                          // el excedente se ve entero: subir lo justo
      upStreak_ = 0;
    }
    demand_ += step;
    lastUpMs_ = now;
    downSeen_ = false;
    failures_ = 0;
    return CtrlState::Rising;
  }
  upStreak_ = 0;
  if (err < -half) {
    float before = demand_;
    demand_ -= p.downGain * (-err);
    if (demand_ < 0) demand_ = 0;
    if (before > 0) lastDownMs_ = now;
    return CtrlState::Falling;
  }
  return CtrlState::Stable;
}

void Controller::updateRelays(const Measurement& m, uint32_t now, ControlOutput& o) {
  for (int i = 0; i < NUM_RELAYS; i++) {
    RelayParams& r = rl[i];
    if (!r.enabled) {
      if (relayOn_[i]) { relayOn_[i] = false; relayChangeMs_[i] = now; }
      relayCond_[i] = false;
      o.relay[i] = false;
      continue;
    }
    bool cond;
    if (!relayOn_[i]) {
      // Las resistencias moduladas hacen de "sonda": si están absorbiendo de forma
      // sostenida más que lo que consume la carga todo/nada, hay sitio para ella.
      cond = demand_ >= r.loadW * 1.1f;
    } else {
      cond = demand_ <= 1.0f && m.gridImportW > p.targetImportW + p.bandW;
    }
    if (cond && !relayCond_[i]) relayCondSinceMs_[i] = now;
    relayCond_[i] = cond;

    if (!relayOn_[i]) {
      if (cond && elapsed(now, relayCondSinceMs_[i], r.onDelayMs) && elapsed(now, relayChangeMs_[i], r.minOffMs)) {
        relayOn_[i] = true;
        relayChangeMs_[i] = now;
        relayCond_[i] = false;
        demand_ -= r.loadW;          // traspasar esa potencia de las resistencias a la carga
        if (demand_ < 0) demand_ = 0;
      }
    } else {
      if (cond && elapsed(now, relayCondSinceMs_[i], r.offDelayMs) && elapsed(now, relayChangeMs_[i], r.minOnMs)) {
        relayOn_[i] = false;
        relayChangeMs_[i] = now;
        relayCond_[i] = false;
      }
    }
    o.relay[i] = relayOn_[i];
  }
}

void Controller::distribute(ControlOutput& o, const Measurement& m) {
  const float cap = capacityW();
  float d[NUM_CH] = {0, 0, 0};
  if (cap > 0 && demand_ > 0) {
    if (p.distribution == 0) {
      // Equilibrado: mismo porcentaje en las tres fases (el inversor entrega igual por fase)
      float f = clampf(demand_ / cap, 0, 1);
      for (int k = 0; k < NUM_CH; k++)
        if (ch[k].enabled) d[k] = f * clampf(ch[k].maxDuty, 0, 1);
    } else {
      // Secuencial: llenar la salida 1, luego la 2, luego la 3
      float left = demand_;
      for (int k = 0; k < NUM_CH; k++) {
        if (!ch[k].enabled || ch[k].ratedW <= 0) continue;
        float maxW = ch[k].ratedW * clampf(ch[k].maxDuty, 0, 1);
        float w = left < maxW ? left : maxW;
        d[k] = w / ch[k].ratedW;
        left -= w;
        if (left <= 0) break;
      }
    }
  }

  // Protección por fase (opcional): si una fase concreta importa, recortar su salida
  if (m.valid && m.hasPhases && p.phaseImportLimitW > 0) {
    for (int k = 0; k < NUM_CH; k++) {
      if (m.phaseImportW[k] > p.phaseImportLimitW && ch[k].ratedW > 0) {
        float excess = m.phaseImportW[k] - p.phaseImportLimitW;
        float c = d[k] - excess / ch[k].ratedW;
        cap_[k] = clampf(c < cap_[k] ? c : cap_[k], 0, 1);
      } else {
        cap_[k] = clampf(cap_[k] + 0.05f, 0, 1);
      }
    }
  }
  for (int k = 0; k < NUM_CH; k++) o.duty[k] = d[k] < cap_[k] ? d[k] : cap_[k];
}
