#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dkv {

struct KeyValue {
  std::string key;
  std::string value;
};

// Merge-iterator over sorted sources (memtable + SSTables).
class MergeIterator {
 public:
  void AddSource(const std::map<std::string, std::string>& data);
  void SeekToFirst();
  bool Valid() const;
  const KeyValue& Current() const;
  void Next();

 private:
  std::vector<KeyValue> merged_;
  std::size_t pos_{0};
};

}  // namespace dkv
