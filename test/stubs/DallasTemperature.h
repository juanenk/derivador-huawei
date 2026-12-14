#pragma once
#include "OneWire.h"
#define DEVICE_DISCONNECTED_C -127
class DallasTemperature { public: DallasTemperature(OneWire*) {} void begin() {} void setWaitForConversion(bool) {} bool setResolution(uint8_t) { return true; }
  void requestTemperatures() {} float getTempCByIndex(uint8_t) { return 25; } };
