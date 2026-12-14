#pragma once
#include <functional>
struct OTAStub { void setHostname(const char*) {} void setPassword(const char*) {} void onStart(std::function<void()>) {} void begin() {} void handle() {} };
inline OTAStub ArduinoOTA;
