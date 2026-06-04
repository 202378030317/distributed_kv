#include "dkv/cache/lru_cache.h"

namespace dkv {
  LruCache::LruCache(std::size_t capacity) : capacity_(capacity == 0 ? 1 : capacity) {}
  // 获取键对应的值：返回 optional，可能有值或为空。
  std::optional<std::string> LruCache::Get(const std::string& key) {
    std::lock_guard<std::mutex> lock(mu_);
    
    auto it = map_.find(key);
    if (it == map_.end()) {
      // 未找到：返回空 optional（表示缓存未命中）。
      return std::nullopt;
    }
    // 删除旧位置：从链表中删除该键的旧迭代器位置，然后将键插入链表头部（标记为最近使用）
    order_.erase(it->second.second);
    order_.push_front(key);
    // 更新迭代器：保存新的链表位置，以便后续快速删除。
    it->second.second = order_.begin();
    return it->second.first;
  }
  // 插入或更新键值对
  void LruCache::Put(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mu_);
    // 先找一下key存在不存在
    auto it = map_.find(key);
    // 如果键已存在：从链表中删除旧位置 + 从哈希表中删除旧条目
    if (it != map_.end()) {
      order_.erase(it->second.second);
      map_.erase(it);
    }
    // 淘汰循环：当缓存已满时，淘汰最久未使用的条目。
    while (map_.size() >= capacity_ && !order_.empty()) {
      // 淘汰尾部元素：获取链表尾部的键（最久未使用）然后从哈希表中删除该键 + 从链表中弹出尾部
      const auto& evict_key = order_.back();
      map_.erase(evict_key);
      order_.pop_back();
    }
    // 新键或更新后的键放在链表头部并插入哈希表里面
    order_.push_front(key);
    map_[key] = {value, order_.begin()};
  }
  // 删除指定键
  void LruCache::Erase(const std::string& key) {
    std::lock_guard<std::mutex> lock(mu_);
    auto it = map_.find(key);
    if (it == map_.end()) {
      return;// 没找到就直接返回
    }
    // 删除条目：从链表中删除对应位置 + 从哈希表中删除条目
    order_.erase(it->second.second);
    map_.erase(it);
  }
  // 清空所有缓存：清空哈希表 + 清空链表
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
