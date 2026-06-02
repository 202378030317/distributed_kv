#pragma once

#include <cstdint>
#include <map>
#include <mutex>
#include <queue>
#include <string>

namespace dkv {

// TCP connection pool (doc: 连接复用).
class ConnectionPool {
 public:
  ConnectionPool() = default;
  ~ConnectionPool();

  int Acquire(const std::string& host, uint16_t port);
  void Release(const std::string& host, uint16_t port, int sock, bool healthy);

 private:
  std::string Key(const std::string& host, uint16_t port) const;

  std::mutex mu_;
  std::map<std::string, std::queue<int>> idle_;
};

}  // namespace dkv
