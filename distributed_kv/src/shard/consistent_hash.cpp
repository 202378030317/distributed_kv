#include "dkv/shard/consistent_hash.h"

#include <functional>

namespace dkv {

ConsistentHashRing::ConsistentHashRing(std::size_t virtual_nodes_per_shard)
    : virtual_nodes_(virtual_nodes_per_shard == 0 ? 1 : virtual_nodes_per_shard) {}

void ConsistentHashRing::SetShards(const std::vector<ShardId>& shard_ids) {
  std::lock_guard<std::mutex> lock(mu_);
  ring_.clear();
  for (ShardId sid : shard_ids) {
    for (std::size_t v = 0; v < virtual_nodes_; ++v) {
      std::string vnode = std::to_string(sid) + "#" + std::to_string(v);
      ring_[Hash(vnode)] = sid;
    }
  }
}

ShardId ConsistentHashRing::Locate(const std::string& key) const {
  std::lock_guard<std::mutex> lock(mu_);
  if (ring_.empty()) {
    return 0;
  }
  uint32_t h = Hash(key);
  auto it = ring_.lower_bound(h);
  if (it == ring_.end()) {
    it = ring_.begin();
  }
  return it->second;
}

uint32_t ConsistentHashRing::Hash(const std::string& key) {
  return static_cast<uint32_t>(std::hash<std::string>{}(key));
}

}  // namespace dkv
