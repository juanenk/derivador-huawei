// Stub de WiFiClient sobre sockets POSIX (pruebas en PC)
#pragma once
#include "Arduino.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
class WiFiClient {
  int fd_ = -1;
 public:
  int connect(const char* host, uint16_t port, int32_t /*timeout*/) {
    stop();
    fd_ = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(port);
    if (inet_pton(AF_INET, host, &a.sin_addr) != 1) { stop(); return 0; }
    if (::connect(fd_, (sockaddr*)&a, sizeof(a)) != 0) { stop(); return 0; }
    fcntl(fd_, F_SETFL, O_NONBLOCK);
    return 1;
  }
  uint8_t connected() {
    if (fd_ < 0) return 0;
    char c; int n = recv(fd_, &c, 1, MSG_PEEK);
    if (n == 0) { stop(); return 0; }
    if (n < 0 && errno != EAGAIN && errno != EWOULDBLOCK) { stop(); return 0; }
    return 1;
  }
  void stop() { if (fd_ >= 0) close(fd_); fd_ = -1; }
  int setNoDelay(bool) { return 0; }
  size_t write(const uint8_t* b, size_t n) { if (fd_ < 0) return 0; ssize_t r = send(fd_, b, n, MSG_NOSIGNAL); return r < 0 ? 0 : r; }
  int available() { if (fd_ < 0) return 0; char buf[256]; int n = recv(fd_, buf, sizeof buf, MSG_PEEK); return n > 0 ? n : 0; }
  int read() { uint8_t c; return read(&c, 1) == 1 ? c : -1; }
  int read(uint8_t* b, size_t n) { if (fd_ < 0) return -1; ssize_t r = recv(fd_, b, n, 0); return r > 0 ? (int)r : -1; }
};
