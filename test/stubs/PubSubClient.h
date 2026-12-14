#pragma once
#include "WiFiClient.h"
#include <functional>
typedef uint8_t byte;
class PubSubClient { public:
  PubSubClient(WiFiClient&) {}
  PubSubClient& setServer(const char*, uint16_t) { return *this; } bool setBufferSize(uint16_t) { return true; }
  PubSubClient& setCallback(std::function<void(char*, uint8_t*, unsigned int)>) { return *this; }
  bool connect(const char*, const char*, uint8_t, bool, const char*) { return true; }
  bool connect(const char*, const char*, const char*, const char*, uint8_t, bool, const char*) { return true; }
  bool connected() { return true; } void disconnect() {} bool loop() { return true; }
  bool publish(const char*, const char*) { return true; } bool publish(const char*, const char*, bool) { return true; } bool subscribe(const char*) { return true; } };
