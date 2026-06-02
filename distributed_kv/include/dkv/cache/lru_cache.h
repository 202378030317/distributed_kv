#pragma once

#include <cstddef>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>

namespace dkv {

// Thread-safe LRU cache for read path.
class LruCache {
 public:
  explicit LruCache(std::size_t capacity);

  std::optional<std::string> Get(const std::string& key);
  void Put(const std::string& key, const std::string& value);
  void Erase(const std::string& key);
  void Clear();

  std::size_t Size() const;
  std::size_t Capacity() const;

 private:
  using ListIt = std::list<std::string>::iterator;

  mutable std::mutex mu_;
  std::size_t capacity_;
  std::list<std::string> order_;
  std::unordered_map<std::string, std::pair<std::string, ListIt>> map_;
};

}  // namespace dkv
