// huawei.cpp
#include "huawei.h"
#include "modbus_frame.h"

static const uint32_t WAIT_AFTER_CONNECT_MS = 1500;  // el SDongle necesita una pausa tras conectar
static const uint32_t RECONNECT_DELAY_MS = 3000;
static const uint32_t RESPONSE_TIMEOUT_MS = 2500;

void HuaweiReader::configure(const char* host, uint16_t port, uint8_t unitId, uint16_t gapMs, bool readPhases,
                             HuaweiSource source, uint8_t meterUnitId) {
  bool changed = strncmp(host, host_, sizeof(host_)) != 0 || port != port_ || unitId != unit_ ||
                 source != source_ || meterUnitId != meterUnit_;
  strlcpy(host_, host, sizeof(host_));
  port_ = port;
  unit_ = unitId;
  meterUnit_ = meterUnitId;
  source_ = source;
  gapMs_ = gapMs;
  readPhases_ = readPhases;
  if (changed) { disconnect(); phasesSupported_ = true; }
}

void HuaweiReader::disconnect() {
  client_.stop();
  connectedAtMs_ = 0;
}

void HuaweiReader::fail(HuaweiData& d, const char* msg) {
  strlcpy(d.lastError, msg, sizeof(d.lastError));
  d.errCount++;
  d.ok = false;
}

bool HuaweiReader::ensureConnected(HuaweiData& d) {
  if (client_.connected()) return true;
  connectedAtMs_ = 0;
  if (host_[0] == 0) { fail(d, "IP del inversor sin configurar"); return false; }
  if ((int32_t)(millis() - nextConnectMs_) < 0) return false;
  client_.stop();
  client_.setNoDelay(true);
  if (!client_.connect(host_, port_, 3000)) {
    nextConnectMs_ = millis() + RECONNECT_DELAY_MS;
    fail(d, "No conecta con el inversor (IP/puerto 502/Modbus TCP activado?)");
    return false;
  }
  connectedAtMs_ = millis();
  delay(WAIT_AFTER_CONNECT_MS);
  return true;
}

bool HuaweiReader::readRegs(uint8_t unit, uint16_t addr, uint16_t count, uint16_t* out, HuaweiData& d) {
  uint8_t req[12];
  uint8_t resp[9 + 2 * 16];
  if (count > 16) return false;
  while (client_.available()) client_.read();  // descartar restos

  uint16_t tid = tid_++;
  if (tid_ == 0) tid_ = 1;
  mbtcp::buildReadHolding(req, tid, unit, addr, count);
  if (client_.write(req, sizeof(req)) != sizeof(req)) { fail(d, "Error enviando peticion"); disconnect(); return false; }

  size_t got = 0, need = 6;
  uint32_t start = millis();
  while (got < need) {
    if (millis() - start > RESPONSE_TIMEOUT_MS) {
      snprintf(d.lastError, sizeof(d.lastError), "Timeout leyendo %u (unit id %u?)", addr, unit);
      d.errCount++; d.ok = false;
      disconnect();
      return false;
    }
    int n = client_.read(resp + got, need - got);
    if (n > 0) {
      got += n;
      if (got == 6) {
        need = mbtcp::frameLength(resp);
        if (need > sizeof(resp) || need < 9) { fail(d, "Respuesta Modbus con longitud invalida"); disconnect(); return false; }
      }
    } else {
      delay(2);
    }
  }
  uint8_t exc = 0;
  mbtcp::Status st = mbtcp::parseReadHolding(resp, got, tid, unit, count, out, &exc);
  if (st == mbtcp::Status::Exception) {
    snprintf(d.lastError, sizeof(d.lastError), "Excepcion Modbus %u en registro %u (unit id %u)", exc, addr, unit);
    d.errCount++;
    return false;  // la conexión sigue siendo válida
  }
  if (st != mbtcp::Status::Ok) {
    snprintf(d.lastError, sizeof(d.lastError), "Respuesta Modbus incorrecta (%d) en %u", (int)st, addr);
    d.errCount++;
    disconnect();
    return false;
  }
  if (gapMs_) delay(gapMs_);
  return true;
}

bool HuaweiReader::poll(HuaweiData& d) {
  if (!ensureConnected(d)) return false;
  return source_ == HuaweiSource::SmartLogger ? pollSmartLogger(d) : pollInverter(d);
}

bool HuaweiReader::pollSmartLogger(HuaweiData& d) {
  uint16_t r[2];
  if (!readRegs(unit_, 32294, 2, r, d)) return false;
  int32_t pv = mbtcp::toI32(r);
  if (!readRegs(unit_, 32290, 2, r, d)) return false;
  int32_t act = mbtcp::toI32(r);
  if (!readRegs(meterUnit_, 32278, 2, r, d)) return false;
  int32_t imp = mbtcp::toI32(r);   // >0 = comprando

  // Potencia por fase del contador (32335/32337/32339, W, >0 = comprando)
  d.phasesOk = false;
  if (readPhases_ && phasesSupported_) {
    uint16_t p[6];
    if (readRegs(meterUnit_, 32335, 6, p, d)) {
      for (int k = 0; k < 3; k++) d.phaseW[k] = -mbtcp::toI32(p + 2 * k);
      d.phasesOk = true;
    } else if (client_.connected()) {
      phasesSupported_ = false;     // contador sin esos registros: no volver a pedirlos
    } else {
      return false;
    }
  }
  d.pvInputW = pv;
  d.activeW = act;
  d.meterW = -imp;                  // al signo de Huawei/37113 (>0 = inyectando)
  d.ok = true;
  d.okCount++;
  d.lastOkMs = millis();
  d.lastError[0] = 0;
  return true;
}

bool HuaweiReader::pollInverter(HuaweiData& d) {
  uint16_t r[6];

  if (d.pMaxW == 0 && readRegs(unit_, 30075, 2, r, d)) d.pMaxW = mbtcp::toU32(r);

  if (!readRegs(unit_, 32064, 2, r, d)) return false;
  int32_t pv = mbtcp::toI32(r);
  if (!readRegs(unit_, 32080, 2, r, d)) return false;
  int32_t act = mbtcp::toI32(r);
  if (!readRegs(unit_, 37113, 2, r, d)) return false;
  int32_t meter = mbtcp::toI32(r);

  d.phasesOk = false;
  if (readPhases_ && phasesSupported_) {
    if (readRegs(unit_, 37132, 6, r, d)) {
      d.phaseW[0] = mbtcp::toI32(r);
      d.phaseW[1] = mbtcp::toI32(r + 2);
      d.phaseW[2] = mbtcp::toI32(r + 4);
      d.phasesOk = true;
    } else if (client_.connected()) {
      phasesSupported_ = false;  // contador monofásico o firmware sin esos registros
    } else {
      return false;
    }
  }

  d.pvInputW = pv;
  d.activeW = act;
  d.meterW = meter;
  d.ok = true;
  d.okCount++;
  d.lastOkMs = millis();
  d.lastError[0] = 0;
  return true;
}

Measurement HuaweiReader::toMeasurement(const HuaweiData& d, bool invertSign) {
  Measurement m;
  m.valid = d.ok;
  float s = invertSign ? 1.0f : -1.0f;  // Huawei: >0 inyecta. Controlador: >0 importa
  m.gridImportW = s * (float)d.meterW;
  m.hasPhases = d.phasesOk;
  for (int k = 0; k < 3; k++) m.phaseImportW[k] = s * (float)d.phaseW[k];
  m.pvInputW = (float)d.pvInputW;
  m.inverterActiveW = (float)d.activeW;
  return m;
}
