#include "dkv/lsm/block_cache.h"
#include "dkv/lsm/sstable.h"

namespace dkv {

BlockCache::BlockCache(std::size_t capacity) : capacity_(capacity == 0 ? 1 : capacity) {}

std::shared_ptr<SsTable> BlockCache::GetTable(const std::string& path) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = map_.find(path);
  if (it == map_.end()) {
    ++misses_;
    return nullptr;
  }
  ++hits_;
  order_.erase(it->second.second);
  order_.push_front(path);
  it->second.second = order_.begin();
  return it->second.first;
}

void BlockCache::PutTable(const std::string& path, std::shared_ptr<SsTable> table) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = map_.find(path);
  if (it != map_.end()) {
    order_.erase(it->second.second);
    map_.erase(it);
  }
  while (map_.size() >= capacity_ && !order_.empty()) {
    map_.erase(order_.back());
    order_.pop_back();
  }
  order_.push_front(path);
  map_[path] = {std::move(table), order_.begin()};
}

void BlockCache::Invalidate(const std::string& path) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = map_.find(path);
  if (it == map_.end()) {
    return;
  }
  order_.erase(it->second.second);
  map_.erase(it);
}

void BlockCache::Clear() {
  std::lock_guard<std::mutex> lock(mu_);
  map_.clear();
  order_.clear();
}

}  // namespace dkv
