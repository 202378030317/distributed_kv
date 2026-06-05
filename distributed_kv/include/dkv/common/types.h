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
// 节点地址信息：描述集群中一个节点的网络位置。
  struct PeerAddress {
    NodeId node_id{0};
    std::string host;
    uint16_t raft_port{0};
    uint16_t rpc_port{0};
  };
// 分片元数据：描述一个分片的集群信息。  
  struct ShardMeta {
    ShardId shard_id{0};
    NodeId leader_node{0};
    std::vector<NodeId> replicas;
  };
// 操作状态：表示操作成功或失败。
  struct Status {
    bool ok{true};
    std::string message;
    // 两个静态工厂
    static Status OK() { return {}; }
    static Status Error(std::string msg) {
      Status s;
      s.ok = false;
      s.message = std::move(msg);
      return s;
    }
  };
}
