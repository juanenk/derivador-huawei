// Stub mínimo de Arduino para compilar y probar en PC (no se usa en el ESP32)
#pragma once
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cmath>
using std::isnan;
#include <string>
#include <chrono>
#include <thread>
#include <functional>
#define HIGH 1
#define LOW 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define PROGMEM
#define IRAM_ATTR
inline uint32_t millis() {
  using namespace std::chrono;
  static auto t0 = steady_clock::now();
  return (uint32_t)duration_cast<milliseconds>(steady_clock::now() - t0).count();
}
inline void delay(uint32_t ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t, uint8_t) {}
inline int digitalRead(uint8_t) { return 1; }
#if !defined(__GLIBC__) || (__GLIBC__ == 2 && __GLIBC_MINOR__ < 38)
inline size_t strlcpy(char* d, const char* s, size_t n) { size_t l = strlen(s); if (n) { size_t c = l < n - 1 ? l : n - 1; memcpy(d, s, c); d[c] = 0; } return l; }
#endif
class String {
 public:
  std::string s;
  String() {}
  String(const char* c) : s(c ? c : "") {}
  String(const std::string& x) : s(x) {}
  String(int v) : s(std::to_string(v)) {}
  const char* c_str() const { return s.c_str(); }
  size_t length() const { return s.size(); }
  bool concat(const char* c) { s += c; return true; }
  bool concat(const char* c, unsigned int n) { s.append(c, n); return true; }
  bool concat(char c) { s += c; return true; }
  bool reserve(unsigned int n) { s.reserve(n); return true; }
  char operator[](unsigned int i) const { return s[i]; }
  String& operator+=(const String& o) { s += o.s; return *this; }
  String& operator+=(const char* o) { s += o; return *this; }
  friend String operator+(const String& a, const String& b) { return String(a.s + b.s); }
  friend String operator+(const String& a, const char* b) { return String(a.s + b); }
  friend String operator+(const char* a, const String& b) { return String(std::string(a) + b.s); }
  bool operator==(const String& o) const { return s == o.s; }
  String toString() const { return *this; }
};
struct SerialStub { void begin(int) {} template <typename... A> void printf(const char* f, A... a) { ::printf(f, a...); } void println(const char* s) { puts(s); } };
inline SerialStub Serial;
struct EspStub { uint64_t getEfuseMac() { return 0x1234; } void restart() {} };
inline EspStub ESP;
