#pragma once

#include "dkv/kv/shard_node.h"
#include "dkv/meta/meta_store.h"
#include "dkv/raft/raft_node.h"
#include "dkv/shard/consistent_hash.h"

namespace dkv {
class RaftTransport;// RaftTransport 负责 Raft 节点之间的网络通信。
}

#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace dkv {

  struct ClusterConfig {
    NodeId node_id{0};                                  // 当前节点ID
    std::vector<PeerAddress> peers;                     // 集群所有节点列表
    std::size_t shard_count{8};                         // 分片数量（默认8）
    std::size_t cache_capacity{1024};                   // 缓存容量（默认1024条）
    std::string data_root{"./data"};                    // 数据存储根目录
    bool use_etcd{false};                               // 是否使用etcd（服务发现）
    std::string etcd_endpoint{"http://127.0.0.1:2379"}; // etcd地址
  };
  
  // 定义了 Cluster 类，作为 DKV 系统的集群协调中心
  class Cluster {
   public:
    Cluster(ClusterConfig config, RaftTransport* transport);
    ~Cluster();
  
    bool Open();
    void Start();
    void Stop();
  
    Status Put(const std::string& key, const std::string& value);
    Status Delete(const std::string& key);
    std::optional<std::string> Get(const std::string& key);
  
    ShardId Route(const std::string& key) const;
    void PublishMetadata();
    RaftNode& Raft(ShardId shard_id);
  
   private:
    ShardNode* ShardForKey(const std::string& key);
    void LoadMetadata();
  
    ClusterConfig config_;
    RaftTransport* transport_{nullptr};
    ConsistentHashRing ring_;
    std::unique_ptr<MetaStore> meta_;
    std::map<ShardId, std::unique_ptr<ShardNode>> shards_;
    mutable std::mutex mu_;
  };
}
