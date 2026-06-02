#pragma once

#include "dkv/kv/cluster.h"

#include <atomic>
#include <memory>
#include <thread>

namespace dkv {

class RpcServer {
 public:
  explicit RpcServer(ClusterConfig config);
  ~RpcServer();

  bool Start();
  void Stop();

 private:
  void HandleClient(int sock);

  struct Impl;
  std::unique_ptr<Impl> impl_;
  std::atomic<bool> running_{false};
  std::thread client_listener_;
};

}  // namespace dkv
