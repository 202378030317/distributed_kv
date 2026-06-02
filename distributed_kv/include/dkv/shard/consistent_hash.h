#pragma once

#include "dkv/common/types.h"

#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace dkv {

// Consistent hash ring with virtual nodes for shard routing.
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
