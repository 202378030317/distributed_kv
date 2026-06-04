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
// 定义一个分布式集群节点所需的所有配置参数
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
  
    bool Open();  // 打开集群
    void Start(); // 启动所有服务
    void Stop();  // 结束所有服务
  
    Status Put(const std::string& key, const std::string& value);// 存储键值
    Status Delete(const std::string& key);                       // 删除键
    std::optional<std::string> Get(const std::string& key);      // 获取值
  
    ShardId Route(const std::string& key) const;// 计算key属于哪个分片
    void PublishMetadata();// 发布元数据到etcd/peers
    RaftNode& Raft(ShardId shard_id);// 获取指定分片的Raft节点
  
   private:
    ShardNode* ShardForKey(const std::string& key);// 获取key对应的分片节点
    void LoadMetadata();                           // 加载集群元数据

    ClusterConfig config_;                                 // 集群配置
    RaftTransport* transport_{nullptr};                    // Raft传输层（外部管理）
    ConsistentHashRing ring_;                              // 一致性哈希环
    std::unique_ptr<MetaStore> meta_;                      // 元数据存储
    std::map<ShardId, std::unique_ptr<ShardNode>> shards_; // 分片ID -> 分片节点
    mutable std::mutex mu_;                                // 保护并发访问
  };
}
