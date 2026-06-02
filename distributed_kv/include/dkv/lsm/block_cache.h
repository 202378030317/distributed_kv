#pragma once

#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace dkv {

class SsTable;

// Cache opened SSTable handles by file path (doc: 读放大优化).
class BlockCache {
 public:
  explicit BlockCache(std::size_t capacity = 64);

  std::shared_ptr<SsTable> GetTable(const std::string& path);
  void PutTable(const std::string& path, std::shared_ptr<SsTable> table);
  void Invalidate(const std::string& path);
  void Clear();

  std::size_t Hits() const { return hits_; }
  std::size_t Misses() const { return misses_; }

 private:
  using ListIt = std::list<std::string>::iterator;

  mutable std::mutex mu_;
  std::size_t capacity_;
  std::list<std::string> order_;
  std::unordered_map<std::string, std::pair<std::shared_ptr<SsTable>, ListIt>> map_;
  std::size_t hits_{0};
  std::size_t misses_{0};
};

}  // namespace dkv
