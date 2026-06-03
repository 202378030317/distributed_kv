#pragma once

#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace dkv {
 // 用于读路径的线程安全 LRU 缓存，说明设计目标是提升读取性能。
 class LruCache {
  public:
   // LruCache cache(1024); 创建最多存储1024个条目的缓存
   explicit LruCache(std::size_t capacity);
 
   std::optional<std::string> Get(const std::string& key);
   void Put(const std::string& key, const std::string& value);
   void Erase(const std::string& key);
   void Clear();
 
   std::size_t Size() const;
   std::size_t Capacity() const;
 
  private:
   // 起别名简化代码
   using ListIt = std::list<std::string>::iterator;
   // mutable：允许在 const 成员函数中加锁（如 Size()、Capacity()，这样就可以保证对所有变量加锁了
   mutable std::mutex mu_;
   std::size_t capacity_;
   // 双向链表成员：维护键的访问顺序
   // 链表头部：最近使用的键
   // 链表尾部：最久未使用的键（淘汰时删除尾部）
   std::list<std::string> order_;
   std::unordered_map<std::string, std::pair<std::string, ListIt>> map_;
 };
}  // namespace dkv
