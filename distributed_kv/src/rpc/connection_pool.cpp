#include "dkv/rpc/connection_pool.h"

#include "dkv/rpc/net_util.h"

namespace dkv {

ConnectionPool::~ConnectionPool() {
  std::lock_guard<std::mutex> lock(mu_);
  for (auto& [_, q] : idle_) {
    while (!q.empty()) {
      net::Close(q.front());
      q.pop();
    }
  }
}

int ConnectionPool::Acquire(const std::string& host, uint16_t port) {
  auto key = Key(host, port);
  {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = idle_.find(key);
    if (it != idle_.end() && !it->second.empty()) {
      int sock = it->second.front();
      it->second.pop();
      return sock;
    }
  }
  return net::Connect(host, port);
}

void ConnectionPool::Release(const std::string& host, uint16_t port, int sock, bool healthy) {
  if (!healthy || sock < 0) {
    if (sock >= 0) {
      net::Close(sock);
    }
    return;
  }
  std::lock_guard<std::mutex> lock(mu_);
  idle_[Key(host, port)].push(sock);
}

std::string ConnectionPool::Key(const std::string& host, uint16_t port) const {
  return host + ":" + std::to_string(port);
}

}  // namespace dkv
