#include "dkv/kv/cluster.h"

#include "dkv/rpc/raft_transport.h"

#include <sstream>

namespace dkv {

    Cluster::Cluster(ClusterConfig config, RaftTransport* transport)
        : config_(std::move(config)),
          transport_(transport),
    // 创建元数据存储
          meta_(CreateMetaStore(config_.use_etcd, config_.etcd_endpoint)) {}
    // 停止集群并释放资源
    Cluster::~Cluster() { Stop(); }
    // 打开集群：创建分片、构建路由环、加载元数据
    bool Cluster::Open() {
      std::vector<ShardId> ids;
    // 构建一致性哈希环：
    // 创建分片ID列表：[0, 1, 2, ..., shard_count-1]
    // 设置到哈希环中（环内部会创建虚拟节点）
      for (ShardId i = 0; i < config_.shard_count; ++i) {
        ids.push_back(i);
      }
      ring_.SetShards(ids);
    // 为每个分片创建 Raft 配置：
    // 使用集群的节点ID
    // 使用集群的节点列表（所有副本节点）
      for (ShardId sid : ids) {
        RaftConfig rc;
        rc.node_id = config_.node_id;
        rc.peers = config_.peers;
        // 创建数据目录：
        // 例如：./data/shard_0、./data/shard_1，保证每个分片有独立的子目录
        auto dir = config_.data_root + "/shard_" + std::to_string(sid);
        // 创建 Raft 通信回调
        auto append_fn = MakeAppendSender(transport_, sid);
        auto vote_fn = MakeVoteSender(transport_, sid);
        auto pre_vote_fn = MakePreVoteSender(transport_, sid);
        // 最后创建分片节点：每个分片是一个独立的 ShardNode 对象，存储在 shards_ 映射中（键是分片ID，值是 unique_ptr）
        shards_[sid] = std::make_unique<ShardNode>(sid, dir, rc, append_fn, vote_fn,config_.cache_capacity, pre_vote_fn);
      }
      // 加载元数据并返回：LoadMetadata() 从 etcd 加载分片信息（当前是空实现）。
      LoadMetadata();
      return true;
    }
    
    void Cluster::Start() {
      for (auto& [_, shard] : shards_) {
        shard->Start();
      }
      PublishMetadata();
    }
    
    void Cluster::Stop() {
      for (auto& [_, shard] : shards_) {
        shard->Stop();
      }
    }
    
    Status Cluster::Put(const std::string& key, const std::string& value) {
      return ShardForKey(key)->Put(key, value);
    }
    
    Status Cluster::Delete(const std::string& key) {
      return ShardForKey(key)->Delete(key);
    }
    
    std::optional<std::string> Cluster::Get(const std::string& key) {
      return ShardForKey(key)->Get(key);
    }
    
    ShardId Cluster::Route(const std::string& key) const {
      return ring_.Locate(key);
    }
    
    void Cluster::PublishMetadata() {
      for (ShardId sid = 0; sid < config_.shard_count; ++sid) {
        std::ostringstream oss;
        oss << "leader=" << config_.node_id << ";replicas=" << config_.peers.size();
        meta_->Put("shard/" + std::to_string(sid), oss.str());
      }
    }
    
    ShardNode* Cluster::ShardForKey(const std::string& key) {
      auto sid = ring_.Locate(key);
      return shards_.at(sid).get();
    }
    
    void Cluster::LoadMetadata() {
      auto keys = meta_->ListPrefix("shard/");
      (void)keys;
    }
    
    RaftNode& Cluster::Raft(ShardId shard_id) {
      return shards_.at(shard_id)->Raft();
    }

}  // namespace dkv
