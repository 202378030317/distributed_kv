#include "dkv/rpc/net_util.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "Ws2_32.lib")
using socket_t = SOCKET;
constexpr socket_t kInvalid = INVALID_SOCKET;
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using socket_t = int;
constexpr socket_t kInvalid = -1;
#endif

#include <cstring>

namespace dkv::net {

namespace {

bool g_inited = false;

}  // namespace

bool Init() {
#ifdef _WIN32
  if (g_inited) {
    return true;
  }
  WSADATA wsa;
  if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
    return false;
  }
#endif
  g_inited = true;
  return true;
}

void Cleanup() {
#ifdef _WIN32
  if (g_inited) {
    WSACleanup();
    g_inited = false;
  }
#endif
}

int ListenTcp(uint16_t port) {
  socket_t sock = ::socket(AF_INET, SOCK_STREAM, 0);
  if (sock == kInvalid) {
    return -1;
  }
  int yes = 1;
  setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&yes), sizeof(yes));
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_addr.s_addr = INADDR_ANY;
  addr.sin_port = htons(port);
  if (bind(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
    Close(static_cast<int>(sock));
    return -1;
  }
  if (listen(sock, 64) != 0) {
    Close(static_cast<int>(sock));
    return -1;
  }
  return static_cast<int>(sock);
}

int Accept(int server_sock) {
  socket_t client = ::accept(static_cast<socket_t>(server_sock), nullptr, nullptr);
  return client == kInvalid ? -1 : static_cast<int>(client);
}

int Connect(const std::string& host, uint16_t port) {
  socket_t sock = ::socket(AF_INET, SOCK_STREAM, 0);
  if (sock == kInvalid) {
    return -1;
  }
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(port);
#ifdef _WIN32
  InetPtonA(AF_INET, host.c_str(), &addr.sin_addr);
#else
  inet_pton(AF_INET, host.c_str(), &addr.sin_addr);
#endif
  if (::connect(sock, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) != 0) {
    Close(static_cast<int>(sock));
    return -1;
  }
  return static_cast<int>(sock);
}

bool SendAll(int sock, const std::string& data) {
  const char* buf = data.data();
  std::size_t left = data.size();
  while (left > 0) {
#ifdef _WIN32
    int n = send(static_cast<socket_t>(sock), buf, static_cast<int>(left), 0);
#else
    ssize_t n = send(sock, buf, left, 0);
#endif
    if (n <= 0) {
      return false;
    }
    buf += n;
    left -= static_cast<std::size_t>(n);
  }
  return true;
}

bool SendBytes(int sock, const void* data, std::size_t len) {
  const char* buf = static_cast<const char*>(data);
  std::size_t left = len;
  while (left > 0) {
#ifdef _WIN32
    int n = send(static_cast<socket_t>(sock), buf, static_cast<int>(left), 0);
#else
    ssize_t n = send(sock, buf, left, 0);
#endif
    if (n <= 0) {
      return false;
    }
    buf += n;
    left -= static_cast<std::size_t>(n);
  }
  return true;
}

bool RecvBytes(int sock, void* data, std::size_t len) {
  char* buf = static_cast<char*>(data);
  std::size_t left = len;
  while (left > 0) {
#ifdef _WIN32
    int n = recv(static_cast<socket_t>(sock), buf, static_cast<int>(left), 0);
#else
    ssize_t n = recv(sock, buf, left, 0);
#endif
    if (n <= 0) {
      return false;
    }
    buf += n;
    left -= static_cast<std::size_t>(n);
  }
  return true;
}

bool SendU64(int sock, uint64_t value) {
  return SendBytes(sock, &value, sizeof(value));
}

bool RecvU64(int sock, uint64_t& value) {
  return RecvBytes(sock, &value, sizeof(value));
}

bool RecvLine(int sock, std::string& line) {
  line.clear();
  char ch = 0;
  while (true) {
#ifdef _WIN32
    int n = recv(static_cast<socket_t>(sock), &ch, 1, 0);
#else
    ssize_t n = recv(sock, &ch, 1, 0);
#endif
    if (n <= 0) {
      return false;
    }
    if (ch == '\n') {
      break;
    }
    line.push_back(ch);
  }
  return true;
}

void Close(int sock) {
#ifdef _WIN32
  closesocket(static_cast<socket_t>(sock));
#else
  close(sock);
#endif
}

}  // namespace dkv::net
