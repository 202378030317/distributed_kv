#include "dkv/cache/lru_cache.h"

namespace dkv {

LruCache::LruCache(std::size_t capacity) : capacity_(capacity == 0 ? 1 : capacity) {}

std::optional<std::string> LruCache::Get(const std::string& key) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = map_.find(key);
  if (it == map_.end()) {
    return std::nullopt;
  }
  order_.erase(it->second.second);
  order_.push_front(key);
  it->second.second = order_.begin();
  return it->second.first;
}

void LruCache::Put(const std::string& key, const std::string& value) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = map_.find(key);
  if (it != map_.end()) {
    order_.erase(it->second.second);
    map_.erase(it);
  }
  while (map_.size() >= capacity_ && !order_.empty()) {
    const auto& evict_key = order_.back();
    map_.erase(evict_key);
    order_.pop_back();
  }
  order_.push_front(key);
  map_[key] = {value, order_.begin()};
}

void LruCache::Erase(const std::string& key) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = map_.find(key);
  if (it == map_.end()) {
    return;
  }
  order_.erase(it->second.second);
  map_.erase(it);
}

void LruCache::Clear() {
  std::lock_guard<std::mutex> lock(mu_);
  map_.clear();
  order_.clear();
}

std::size_t LruCache::Size() const {
  std::lock_guard<std::mutex> lock(mu_);
  return map_.size();
}

std::size_t LruCache::Capacity() const {
  return capacity_;
}

}  // namespace dkv
