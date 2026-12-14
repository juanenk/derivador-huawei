#pragma once
#include "Arduino.h"
class Preferences { public:
  bool begin(const char*, bool = false) { return true; } void end() {} bool clear() { return true; }
  String getString(const char*, String d = String()) { return d; } size_t putString(const char*, const String& v) { return v.length(); }
  double getDouble(const char*, double d = 0) { return d; } size_t putDouble(const char*, double) { return 8; } };
