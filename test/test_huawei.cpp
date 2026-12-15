// Prueba de extremo a extremo del lector Huawei contra mock_huawei.py
// g++ -std=c++17 -Istubs -I../src test_huawei.cpp ../src/huawei.cpp -o th && ./th
#include <cassert>
#include "huawei.h"
#include "modbus_frame.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FALLO linea %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main() {
  // --- Tramas
  uint8_t b[12];
  mbtcp::buildReadHolding(b, 0x0102, 1, 37113, 2);
  const uint8_t exp[12] = {0x01, 0x02, 0, 0, 0, 6, 1, 3, 0x90, 0xF9, 0, 2};
  CHECK(memcmp(b, exp, 12) == 0);
  uint16_t out[2]; uint8_t exc = 0;
  const uint8_t ok[] = {0x01, 0x02, 0, 0, 0, 7, 1, 3, 4, 0xFF, 0xFF, 0xFF, 0x06};
  CHECK(mbtcp::parseReadHolding(ok, sizeof ok, 0x0102, 1, 2, out, &exc) == mbtcp::Status::Ok);
  CHECK(mbtcp::toI32(out) == -250);
  const uint8_t ex[] = {0x01, 0x02, 0, 0, 0, 3, 1, 0x83, 2};
  CHECK(mbtcp::parseReadHolding(ex, sizeof ex, 0x0102, 1, 2, out, &exc) == mbtcp::Status::Exception && exc == 2);
  CHECK(mbtcp::parseReadHolding(ok, sizeof ok, 0x0103, 1, 2, out, &exc) == mbtcp::Status::BadTid);
  CHECK(mbtcp::parseReadHolding(ok, 8, 0x0102, 1, 2, out, &exc) == mbtcp::Status::Short);

  // --- Contador trifásico (unit 1)
  HuaweiReader r; HuaweiData d;
  r.configure("127.0.0.1", 15020, 1, 10, true);
  bool p = r.poll(d);
  printf("unit1: ok=%d pv=%d act=%d meter=%d fases=%d/%d/%d pmax=%u err='%s'\n", p, d.pvInputW, d.activeW, d.meterW,
         d.phaseW[0], d.phaseW[1], d.phaseW[2], d.pMaxW, d.lastError);
  CHECK(p && d.pvInputW == 12345 && d.activeW == 11800 && d.meterW == -250 && d.pMaxW == 22000);
  CHECK(d.phasesOk && d.phaseW[0] == -100 && d.phaseW[2] == -70);
  Measurement m = HuaweiReader::toMeasurement(d, false);
  CHECK(m.valid && m.gridImportW == 250 && m.phaseImportW[1] == 80 && m.hasPhases);
  CHECK(HuaweiReader::toMeasurement(d, true).gridImportW == -250);
  CHECK(r.poll(d) && d.okCount == 2);   // segunda lectura reutilizando la conexión

  // --- Contador sin registros por fase (unit 2): debe seguir funcionando sin fases
  HuaweiReader r2; HuaweiData d2;
  r2.configure("127.0.0.1", 15020, 2, 10, true);
  CHECK(r2.poll(d2) && !d2.phasesOk && d2.meterW == -250);
  uint32_t errs = d2.errCount;
  CHECK(r2.poll(d2) && d2.errCount == errs);   // ya no vuelve a pedir 37132

  // --- SmartLogger: inversor (unit 3) y contador (unit 11) por separado, signo del contador al revés
  HuaweiReader r4; HuaweiData d4;
  r4.configure("127.0.0.1", 15020, 3, 10, true, HuaweiSource::SmartLogger, 11);
  bool p4 = r4.poll(d4);
  printf("smartlogger: ok=%d pv=%d act=%d meter=%d err='%s'\n", p4, d4.pvInputW, d4.activeW, d4.meterW, d4.lastError);
  CHECK(p4 && d4.pvInputW == 12345 && d4.activeW == 11800 && d4.meterW == -250 && d4.phasesOk);
  CHECK(d4.phaseW[0] == -500 && d4.phaseW[1] == 150 && d4.phaseW[2] == 100);
  Measurement m4 = HuaweiReader::toMeasurement(d4, false);
  CHECK(m4.gridImportW == 250 && m4.phaseImportW[0] == 500 && m4.phaseImportW[1] == -150);   // como con SDongle
  HuaweiReader r5; HuaweiData d5;
  r5.configure("127.0.0.1", 15020, 3, 10, true, HuaweiSource::SmartLogger, 12);   // contador inexistente
  CHECK(!r5.poll(d5) && d5.lastError[0]);

  // --- Sin servidor
  HuaweiReader r3; HuaweiData d3;
  r3.configure("127.0.0.1", 15999, 1, 10, true);
  CHECK(!r3.poll(d3) && d3.lastError[0]);
  printf("sin servidor: '%s'\n", d3.lastError);

  printf(fails ? "RESULTADO: %d fallos\n" : "RESULTADO: OK\n", fails);
  return fails;
}
