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

const char* relayWhyName(uint8_t w) {
  switch (w) {
    case RW_SUN:    return "sol";
    case RW_FILL:   return "horas minimas";
    case RW_MANUAL: return "manual";
  }
  return "";
}

static const uint32_t PROBE_WINDOW_MS = 12000;  // (resistencias) ver más abajo
static const uint32_t RELAY_SETTLE_MS = 20000;  // tras encender una carga, el inversor tarda en subir
static const uint32_t RELAY_EVAL_MS = 600000;   // apagarse por importación antes de esto = prueba fallida
static const uint32_t RELAY_BACKOFF_MAX_MS = 3600000; // esperas tras pruebas fallidas: 10, 20, 40, 60 min  // si hay bajada antes de esto, el sondeo "falló"

void Controller::reset() {
  demand_ = 0;
  failures_ = 0;
  upStreak_ = 0;
  downSeen_ = true;
  for (int k = 0; k < NUM_CH; k++) cap_[k] = 1;
  for (int i = 0; i < NUM_RELAYS; i++) {
    relayOn_[i] = false; relayCond_[i] = false; relayWhy_[i] = RW_OFF; relayBackoffMs_[i] = 0;
  }
}

void Controller::setClock(bool valid, int minuteOfDay) {
  clockValid_ = valid && minuteOfDay >= 0 && minuteOfDay < 1440;
  if (!clockValid_) return;
  // Cambio de día de cada relé: al pasar por el final de su franja de completar
  if (lastMinute_ >= 0 && lastMinute_ != minuteOfDay) {
    for (int i = 0; i < NUM_RELAYS; i++) {
      int e = rl[i].fillEndMin;
      bool crossed = lastMinute_ < minuteOfDay ? (e > lastMinute_ && e <= minuteOfDay)
                                               : (e > lastMinute_ || e <= minuteOfDay);  // pasa por medianoche
      if (crossed) relayOnMsDay_[i] = 0;
    }
  }
  lastMinute_ = minuteOfDay;
  minuteOfDay_ = minuteOfDay;
}

void Controller::restoreRelay(int i, uint32_t onMs, uint32_t minutesAgo) {
  if (!clockValid_) return;
  uint32_t sinceChange = (minuteOfDay_ - rl[i].fillEndMin + 1440) % 1440;
  if (minutesAgo > sinceChange || onMs > 86400000u) return;
  relayOnMsDay_[i] += onMs;
}

static bool inSpan(int t, int a, int b) {
  if (a == b) return true;
  if (a < b) return t >= a && t < b;
  return t >= a || t < b;  // franja que cruza la medianoche
}

bool Controller::relayInWindow(int i) const {
  if (!clockValid_) return true;
  return inSpan(minuteOfDay_, rl[i].winStartMin, rl[i].winEndMin);
}

bool Controller::relayNeedsFill(int i) const {
  const RelayParams& r = rl[i];
  if (!r.enabled || !clockValid_ || r.minHoursDay <= 0) return false;
  if (r.fillStartMin == r.fillEndMin) return false;
  if (!inSpan(minuteOfDay_, r.fillStartMin, r.fillEndMin)) return false;
  return relayOnMsDay_[i] < (uint32_t)(r.minHoursDay * 3600000.0f);
}

void Controller::relaySet(int i, bool on, uint8_t why, uint32_t now) {
  if (relayOn_[i] != on) { relayOn_[i] = on; relayChangeMs_[i] = now; relayCond_[i] = false; }
  relayWhy_[i] = on ? why : RW_OFF;
}

// Suma el tiempo encendido de cada relé (para las horas mínimas)
void Controller::relayAccount(uint32_t now) {
  if (accountStarted_) {
    uint32_t dt = now - lastAccountMs_;
    if (dt > 600000) dt = 0;  // salto raro (no debería pasar): no contar
    for (int i = 0; i < NUM_RELAYS; i++)
      if (relayOn_[i] && relayOnMsDay_[i] < 0xF0000000u) relayOnMsDay_[i] += dt;
  }
  lastAccountMs_ = now;
  accountStarted_ = true;
}

// Sin regulación (sin sol, sin datos, sobretemperatura): solo siguen las horas mínimas
void Controller::relaysIdle(uint32_t now, ControlOutput& o) {
  for (int i = 0; i < NUM_RELAYS; i++) {
    if (relayNeedsFill(i)) {
      if (relayOn_[i] || elapsed(now, relayChangeMs_[i], rl[i].minOffMs)) relaySet(i, true, RW_FILL, now);
    } else if (relayOn_[i]) {
      // Lo que se encendió con sol se apaga sin esperar: ya no hay con qué pagarlo
      relaySet(i, false, RW_OFF, now);
    }
    o.relay[i] = relayOn_[i];
    o.relayWhy[i] = relayWhy_[i];
  }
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
    relaySet(i, false, RW_OFF, now);
    o.relay[i] = false;
    o.relayWhy[i] = RW_OFF;
  }
  o.demandW = 0;
  o.state = s;
}

ControlOutput Controller::update(const Measurement& m, uint32_t now) {
  ControlOutput o;

  if (m.valid) { lastValidMs_ = now; everValid_ = true; }
  relayAccount(now);

  // --- Modo manual (pruebas de cableado). Respeta la sobretemperatura.
  if (manualUntil_ != 0) {
    if ((int32_t)(manualUntil_ - now) > 0 && !overTemp) {
      allOff(o, CtrlState::Manual, now);
      if (manualCh_ >= 0 && manualCh_ < NUM_CH) o.duty[manualCh_] = manualDuty_;
      if (manualCh_ >= NUM_CH && manualCh_ < NUM_CH + NUM_RELAYS && manualDuty_ > 0.5f) {
        relaySet(manualCh_ - NUM_CH, true, RW_MANUAL, now);
        o.relay[manualCh_ - NUM_CH] = true;
        o.relayWhy[manualCh_ - NUM_CH] = RW_MANUAL;
      }
      return o;
    }
    manualUntil_ = 0;
  }

  if (!enabled)  { allOff(o, CtrlState::Disabled, now); return o; }
  // Sin regulación: resistencias apagadas; los relés solo para completar horas mínimas
  auto idle = [&](CtrlState s) {
    demand_ = 0;
    for (int k = 0; k < NUM_CH; k++) o.duty[k] = 0;
    relaysIdle(now, o);
    o.demandW = 0;
    o.state = s;
    return o;
  };
  if (overTemp)  return idle(CtrlState::OverTemp);
  if (!everValid_ || elapsed(now, lastValidMs_, p.dataTimeoutMs)) return idle(CtrlState::NoData);
  if (!m.valid) {
    // Sin dato nuevo en este ciclo: mantener la última salida
    distribute(o, m);
    for (int i = 0; i < NUM_RELAYS; i++) { o.relay[i] = relayOn_[i]; o.relayWhy[i] = relayWhy_[i]; }
    o.demandW = demand_;
    o.state = CtrlState::Holding;
    return o;
  }
  if (m.pvInputW < p.minPvW) return idle(CtrlState::NoSun);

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

  updateRelays(m, now, o, true, inverterAtMax);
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

void Controller::updateRelays(const Measurement& m, uint32_t now, ControlOutput& o, bool sunOk, bool inverterAtMax) {
  const float cap = capacityW();
  const float imp = m.gridImportW;
  bool changed = false;  // como mucho un cambio por ciclo, para ver su efecto antes del siguiente

  // Orden de prioridad (1 primero; a igualdad, el relé 1 primero)
  int ord[NUM_RELAYS];
  for (int i = 0; i < NUM_RELAYS; i++) ord[i] = i;
  for (int a = 0; a < NUM_RELAYS; a++)
    for (int b = a + 1; b < NUM_RELAYS; b++)
      if (rl[ord[b]].priority < rl[ord[a]].priority) { int t = ord[a]; ord[a] = ord[b]; ord[b] = t; }

  // 1) Relés encendidos: ¿apagar alguno? Se mira de menor a mayor prioridad.
  bool importCounted = false;  // la importación solo apaga a uno: el de menor prioridad
  for (int n = NUM_RELAYS - 1; n >= 0; n--) {
    const int i = ord[n];
    const RelayParams& r = rl[i];
    if (!relayOn_[i]) continue;
    if (!r.enabled) { relaySet(i, false, RW_OFF, now); changed = true; continue; }
    // Prueba que falla (importación poco después de encender): una bomba o unas luces se apagan
    // sin esperar su mínimo encendido, para no pagar red; un compresor (aire) siempre lo respeta.
    // Ventana para juzgar la prueba: al menos 10 min, y más si el mínimo encendido es largo
    uint32_t evalMs = r.minOnMs + r.offDelayMs + RELAY_SETTLE_MS + 60000;
    if (evalMs < RELAY_EVAL_MS) evalMs = RELAY_EVAL_MS;
    const bool probing = relayWhy_[i] == RW_SUN && !elapsed(now, relayChangeMs_[i], evalMs);
    const bool minOnOk = elapsed(now, relayChangeMs_[i], r.minOnMs) || (probing && r.kind != RK_AC);
    if (relayNeedsFill(i)) { relayWhy_[i] = RW_FILL; relayCond_[i] = false; continue; }
    if (relayWhy_[i] == RW_FILL || relayWhy_[i] == RW_MANUAL) relayWhy_[i] = RW_SUN;  // horas cumplidas: sigue si hay sol
    if (!sunOk || !relayInWindow(i)) {
      if (minOnOk && !changed) { relaySet(i, false, RW_OFF, now); changed = true; }
      continue;
    }
    bool cond = false;
    if (!importCounted && !elapsed(now, relayChangeMs_[i], RELAY_SETTLE_MS)) {
      importCounted = true;  // recién encendida: esperar a que el inversor suba antes de juzgar
    } else if (!importCounted) {
      cond = demand_ <= 1.0f && imp > p.targetImportW + p.bandW + r.allowImportW;
      importCounted = true;
    }
    if (cond && !relayCond_[i]) relayCondSinceMs_[i] = now;
    relayCond_[i] = cond;
    if (cond && !changed && elapsed(now, relayCondSinceMs_[i], r.offDelayMs) && minOnOk) {
      // ¿Prueba fallida? Si se apaga por importación poco después de encender, esperar más
      if (probing) {
        uint32_t b = relayBackoffMs_[i] ? relayBackoffMs_[i] * 2 : (r.minOffMs > 600000 ? r.minOffMs : 600000);
        relayBackoffMs_[i] = b > RELAY_BACKOFF_MAX_MS ? RELAY_BACKOFF_MAX_MS : b;
      } else {
        relayBackoffMs_[i] = 0;
      }
      relaySet(i, false, RW_OFF, now);
      changed = true;
    }
  }

  // 2) Relés apagados: ¿encender alguno? Solo el de más prioridad que pueda.
  bool candidateSeen = false;
  for (int n = 0; n < NUM_RELAYS; n++) {
    const int i = ord[n];
    const RelayParams& r = rl[i];
    if (relayOn_[i]) continue;
    if (!r.enabled) { relayCond_[i] = false; continue; }
    const bool minOffOk = elapsed(now, relayChangeMs_[i], r.minOffMs);
    if (relayNeedsFill(i)) {
      if (minOffOk && !changed) { relaySet(i, true, RW_FILL, now); changed = true; }
      continue;
    }
    if (!sunOk || !relayInWindow(i) || candidateSeen) { relayCond_[i] = false; continue; }
    candidateSeen = true;
    bool cond;
    if (cap >= r.loadW * 1.1f) {
      // Las resistencias hacen de sonda: si absorben de forma sostenida más que la carga, cabe
      cond = demand_ >= r.loadW * 1.1f;
    } else {
      // Prueba: la red no aporta, el inversor no está al máximo y, si hay resistencias, están llenas
      cond = imp <= p.targetImportW + p.bandW && !inverterAtMax && (cap <= 0 || demand_ >= cap - 1);
    }
    if (cond && !relayCond_[i]) relayCondSinceMs_[i] = now;
    relayCond_[i] = cond;
    const bool backoffOk = elapsed(now, relayChangeMs_[i], relayBackoffMs_[i]);
    if (cond && !changed && minOffOk && backoffOk && elapsed(now, relayCondSinceMs_[i], r.onDelayMs)) {
      relaySet(i, true, RW_SUN, now);
      changed = true;
      demand_ -= r.loadW;          // traspasar esa potencia de las resistencias a la carga
      if (demand_ < 0) demand_ = 0;
    }
  }

  for (int i = 0; i < NUM_RELAYS; i++) { o.relay[i] = relayOn_[i]; o.relayWhy[i] = relayWhy_[i]; }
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
