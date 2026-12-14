// Stub de WiFiClient sobre sockets del sistema: POSIX o Winsock (pruebas en PC)
#pragma once
#include "Arduino.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOUSER
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#endif
namespace netstub {
#ifdef _WIN32
using Socket = SOCKET;
static const Socket INVALID = INVALID_SOCKET;
static const int SEND_FLAGS = 0;
inline void init() { static bool done = false; if (!done) { WSADATA d; WSAStartup(MAKEWORD(2, 2), &d); done = true; } }
inline void closeSocket(Socket s) { closesocket(s); }
inline void setNonBlocking(Socket s) { u_long on = 1; ioctlsocket(s, FIONBIO, &on); }
inline bool wouldBlock() { return WSAGetLastError() == WSAEWOULDBLOCK; }
#else
using Socket = int;
static const Socket INVALID = -1;
static const int SEND_FLAGS = MSG_NOSIGNAL;
inline void init() {}
inline void closeSocket(Socket s) { ::close(s); }
inline void setNonBlocking(Socket s) { fcntl(s, F_SETFL, O_NONBLOCK); }
inline bool wouldBlock() { return errno == EAGAIN || errno == EWOULDBLOCK; }
#endif
}  // namespace netstub
class WiFiClient {
  netstub::Socket fd_ = netstub::INVALID;
  bool open() const { return fd_ != netstub::INVALID; }
 public:
  int connect(const char* host, uint16_t port, int32_t /*timeout*/) {
    stop();
    netstub::init();
    fd_ = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in a{}; a.sin_family = AF_INET; a.sin_port = htons(port);
    if (inet_pton(AF_INET, host, &a.sin_addr) != 1) { stop(); return 0; }
    if (::connect(fd_, (sockaddr*)&a, sizeof(a)) != 0) { stop(); return 0; }
    netstub::setNonBlocking(fd_);
    return 1;
  }
  uint8_t connected() {
    if (!open()) return 0;
    char c; int n = recv(fd_, &c, 1, MSG_PEEK);
    if (n == 0) { stop(); return 0; }
    if (n < 0 && !netstub::wouldBlock()) { stop(); return 0; }
    return 1;
  }
  void stop() { if (open()) netstub::closeSocket(fd_); fd_ = netstub::INVALID; }
  int setNoDelay(bool) { return 0; }
  size_t write(const uint8_t* b, size_t n) { if (!open()) return 0; int r = send(fd_, (const char*)b, (int)n, netstub::SEND_FLAGS); return r < 0 ? 0 : r; }
  int available() { if (!open()) return 0; char buf[256]; int n = recv(fd_, buf, sizeof buf, MSG_PEEK); return n > 0 ? n : 0; }
  int read() { uint8_t c; return read(&c, 1) == 1 ? c : -1; }
  int read(uint8_t* b, size_t n) { if (!open()) return -1; int r = recv(fd_, (char*)b, (int)n, 0); return r > 0 ? r : -1; }
};
