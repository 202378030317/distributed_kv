#include "dkv/lsm/memtable.h"

namespace dkv {

void MemTable::Put(const std::string& key, const std::string& value) {
  std::lock_guard<std::mutex> lock(mu_);
  tombstones_.erase(key);
  data_[key] = value;
}

void MemTable::Delete(const std::string& key) {
  std::lock_guard<std::mutex> lock(mu_);
  data_.erase(key);
  tombstones_[key] = true;
}

std::optional<std::string> MemTable::Get(const std::string& key) const {
  std::lock_guard<std::mutex> lock(mu_);
  if (tombstones_.count(key)) {
    return std::nullopt;
  }
  auto it = data_.find(key);
  if (it == data_.end()) {
    return std::nullopt;
  }
  return it->second;
}

std::size_t MemTable::Size() const {
  std::lock_guard<std::mutex> lock(mu_);
  return data_.size();
}

std::map<std::string, std::string> MemTable::Snapshot() const {
  std::lock_guard<std::mutex> lock(mu_);
  return data_;
}

std::map<std::string, bool> MemTable::Tombstones() const {
  std::lock_guard<std::mutex> lock(mu_);
  return tombstones_;
}

}  // namespace dkv
