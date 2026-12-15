// Lee un inversor/SmartLogger real con el mismo código que el ESP32 (solo lectura).
// Uso: leer_real <ip> <0=SDongle|1=SmartLogger> <unit inversor> [unit contador] [lecturas]
#include <cstdlib>
#include "huawei.h"
int main(int argc, char** argv) {
  if (argc < 4) { printf("Uso: %s <ip> <0|1> <unit inversor> [unit contador] [lecturas]\n", argv[0]); return 2; }
  HuaweiSource src = atoi(argv[2]) ? HuaweiSource::SmartLogger : HuaweiSource::Inverter;
  int meterUnit = argc > 4 ? atoi(argv[4]) : 11, n = argc > 5 ? atoi(argv[5]) : 3;
  HuaweiReader r; HuaweiData d;
  r.configure(argv[1], 502, (uint8_t)atoi(argv[3]), 50, true, src, (uint8_t)meterUnit);
  int fails = 0;
  for (int i = 0; i < n; i++) {
    bool ok = r.poll(d);
    Measurement m = HuaweiReader::toMeasurement(d, false);
    printf("ok=%d  FV=%d W  inversor=%d W  red=%+.0f W (+ = compra)  %s\n", ok, d.pvInputW, d.activeW, m.gridImportW, d.lastError);
    if (!ok) fails++;
    delay(3000);
  }
  return fails ? 1 : 0;
}
