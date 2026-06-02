#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dkv {

using NodeId = uint64_t;
using ShardId = uint32_t;
using Term = uint64_t;
using LogIndex = uint64_t;

struct PeerAddress {
  NodeId node_id{0};
  std::string host;
  uint16_t raft_port{0};
  uint16_t rpc_port{0};
};

struct ShardMeta {
  ShardId shard_id{0};
  NodeId leader_node{0};
  std::vector<NodeId> replicas;
};

struct Status {
  bool ok{true};
  std::string message;

  static Status OK() { return {}; }
  static Status Error(std::string msg) {
    Status s;
    s.ok = false;
    s.message = std::move(msg);
    return s;
  }
};

}  // namespace dkv
