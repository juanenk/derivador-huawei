#pragma once
#include "Arduino.h"
#include <functional>
enum HTTPMethod { HTTP_GET, HTTP_POST };
class WebServer { public:
  WebServer(int) {} void on(const char*, HTTPMethod, std::function<void()>) {} void onNotFound(std::function<void()>) {}
  void begin() {} void handleClient() {} bool authenticate(const char*, const char*) { return true; } void requestAuthentication() {}
  bool hasArg(const char*) { return true; } String arg(const char*) { return "{}"; }
  void send(int, const char*, const String&) {} void send(int, const char*, const char*) {} void send_P(int, const char*, const char*) {} };
