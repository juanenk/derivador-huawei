#pragma once
#include "Arduino.h"
#include "WiFiClient.h"
#include <ctime>
enum wl_status_t { WL_IDLE_STATUS, WL_CONNECTED };
enum wifi_mode_t { WIFI_STA = 1, WIFI_AP, WIFI_AP_STA };
struct IPAddress { String toString() const { return "0.0.0.0"; } };
struct WiFiStub {
  wl_status_t status() { return WL_CONNECTED; } bool mode(wifi_mode_t) { return true; }
  bool softAP(const char*, const char*) { return true; } bool softAPdisconnect(bool) { return true; }
  void persistent(bool) {} bool setHostname(const char*) { return true; } bool setAutoReconnect(bool) { return true; }
  wl_status_t begin(const char*, const char*) { return WL_CONNECTED; } IPAddress localIP() { return {}; } int8_t RSSI() { return -60; }
};
inline WiFiStub WiFi;
inline void configTzTime(const char*, const char*, const char* = nullptr, const char* = nullptr) {}
inline bool getLocalTime(struct tm*, uint32_t = 5000) { return false; }
