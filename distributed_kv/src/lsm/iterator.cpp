#include "dkv/lsm/iterator.h"

namespace dkv {

void MergeIterator::AddSource(const std::map<std::string, std::string>& data) {
  for (const auto& [k, v] : data) {
    merged_.push_back({k, v});
  }
}

void MergeIterator::SeekToFirst() {
  std::map<std::string, std::string> dedup;
  for (const auto& kv : merged_) {
    dedup[kv.key] = kv.value;
  }
  merged_.clear();
  for (const auto& [k, v] : dedup) {
    merged_.push_back({k, v});
  }
  pos_ = 0;
}

bool MergeIterator::Valid() const {
  return pos_ < merged_.size();
}

const KeyValue& MergeIterator::Current() const {
  return merged_[pos_];
}

void MergeIterator::Next() {
  if (Valid()) {
    ++pos_;
  }
}

}  // namespace dkv
