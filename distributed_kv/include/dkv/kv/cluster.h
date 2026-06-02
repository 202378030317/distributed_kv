#pragma once

#include "dkv/kv/shard_node.h"
#include "dkv/meta/meta_store.h"
#include "dkv/raft/raft_node.h"
#include "dkv/shard/consistent_hash.h"

namespace dkv {
class RaftTransport;
}

#include <map>
#include <memory>
#include <mutex>
#include <string>

namespace dkv {

struct ClusterConfig {
  NodeId node_id{0};
  std::vector<PeerAddress> peers;
  std::size_t shard_count{8};
  std::size_t cache_capacity{1024};
  std::string data_root{"./data"};
  bool use_etcd{false};
  std::string etcd_endpoint{"http://127.0.0.1:2379"};
};

// Cluster coordinator: consistent hashing + per-shard Raft/LSM + etcd metadata.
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

}  // namespace dkv
