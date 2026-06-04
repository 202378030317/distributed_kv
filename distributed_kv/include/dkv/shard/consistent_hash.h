#pragma once

#include "dkv/common/types.h"

#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace dkv {

 // 一个带虚拟节点的一致性哈希环，用于分片路由
 class ConsistentHashRing {
  public:
   explicit ConsistentHashRing(std::size_t virtual_nodes_per_shard = 128);
 
   void SetShards(const std::vector<ShardId>& shard_ids);
   ShardId Locate(const std::string& key) const;
 
  private:
   static uint32_t Hash(const std::string& key);
 
   std::size_t virtual_nodes_;
   mutable std::mutex mu_;
   std::map<uint32_t, ShardId> ring_;
 };

}  // namespace dkv
