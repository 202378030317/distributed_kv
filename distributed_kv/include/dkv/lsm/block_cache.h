#pragma once

#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace dkv {
 class SsTable;
 class BlockCache {
  public:
 // 创建缓存，最多缓存 64 个 SSTable 文件句柄
   explicit BlockCache(std::size_t capacity = 64);
 
   std::shared_ptr<SsTable> GetTable(const std::string& path);
   void PutTable(const std::string& path, std::shared_ptr<SsTable> table);
   void Invalidate(const std::string& path);
   void Clear();
 // 用于统计缓存命中率
   std::size_t Hits() const { return hits_; }
   std::size_t Misses() const { return misses_; }
 
  private:
   using ListIt = std::list<std::string>::iterator;
 
   mutable std::mutex mu_;
 // 缓存容量：最多能缓存多少个 SSTable 文件句柄
   std::size_t capacity_;
 // 双向链表：维护文件路径的访问顺序:O(1) 时间移动节点到头部，O(1) 时间删除尾部节点（淘汰）
   std::list<std::string> order_;
 // 快速查找缓存项
   std::unordered_map<std::string, std::pair<std::shared_ptr<SsTable>, ListIt>> map_;
 // 记录缓存命中次数和未命中次数
 // 命中（hits）：GetTable 时，文件在缓存中
 // 未命中（misses）：GetTable 时，文件不在缓存中
   std::size_t hits_{0};
   std::size_t misses_{0};
 };
}  // namespace dkv
