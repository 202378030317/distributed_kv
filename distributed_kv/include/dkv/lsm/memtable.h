#pragma once

#include <map>
#include <mutex>
#include <optional>
#include <string>

namespace dkv {

// In-memory sorted table (active memtable).
class MemTable {
 public:
  void Put(const std::string& key, const std::string& value);
  void Delete(const std::string& key);
  std::optional<std::string> Get(const std::string& key) const;
  std::size_t Size() const;
  std::map<std::string, std::string> Snapshot() const;
  std::map<std::string, bool> Tombstones() const;

 private:
  mutable std::mutex mu_;
  std::map<std::string, std::string> data_;
  std::map<std::string, bool> tombstones_;
};

}  // namespace dkv
