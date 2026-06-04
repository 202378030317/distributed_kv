#include "dkv/lsm/iterator.h"

#include "dkv/lsm/sstable.h"

#include <map>

namespace dkv {

namespace {

class MemMergeSource : public MergeSource {
 public:
  explicit MemMergeSource(std::map<std::string, std::string> data,
                          std::map<std::string, bool> tombstones)
      : data_(std::move(data)), tombstones_(std::move(tombstones)) {
    it_ = data_.begin();
  }

  void SeekToFirst() override { it_ = data_.begin(); }
  bool Valid() const override { return it_ != data_.end(); }
  KeyValue Current() const override {
    KeyValue kv;
    kv.key = it_->first;
    kv.deleted = tombstones_.count(kv.key) > 0;
    kv.value = kv.deleted ? "" : it_->second;
    return kv;
  }
  void Next() override {
    if (it_ != data_.end()) {
      ++it_;
    }
  }

 private:
  std::map<std::string, std::string> data_;
  std::map<std::string, bool> tombstones_;
  std::map<std::string, std::string>::iterator it_;
};

class SstMergeSource : public MergeSource {
 public:
  explicit SstMergeSource(std::shared_ptr<SsTable> table) : table_(std::move(table)) {
    iter_ = table_->NewIterator();
  }

  void SeekToFirst() override {
    iter_ = table_->NewIterator();
    iter_->SeekToFirst();
  }
  bool Valid() const override { return iter_ && iter_->Valid(); }
  KeyValue Current() const override {
    KeyValue kv;
    kv.key = iter_->Key();
    kv.value = iter_->Value();
    kv.deleted = iter_->IsDeleted();
    return kv;
  }
  void Next() override {
    if (iter_) {
      iter_->Next();
    }
  }

 private:
  std::shared_ptr<SsTable> table_;
  std::unique_ptr<SsTable::Iterator> iter_;
};

MergeIterator::SourceFactory MakeMemTableSourceFactory(std::map<std::string, std::string> data,
                                                       std::map<std::string, bool> tombstones) {
  return [data = std::move(data), tombstones = std::move(tombstones)]() mutable {
    return std::make_unique<MemMergeSource>(std::move(data), std::move(tombstones));
  };
}

MergeIterator::SourceFactory MakeSstSourceFactory(std::shared_ptr<SsTable> table) {
  return [table = std::move(table)]() mutable {
    return std::make_unique<SstMergeSource>(std::move(table));
  };
}

}  // namespace

void MergeIterator::AddSource(SourceFactory factory) {
  factories_.push_back(std::move(factory));
}

void MergeIterator::PushIfValid(int source_index) {
  auto& src = sources_[static_cast<std::size_t>(source_index)];
  if (!src->Valid()) {
    return;
  }
  HeapEntry e;
  e.kv = src->Current();
  e.source_index = source_index;
  heap_.push(e);
}

void MergeIterator::SeekToFirst() {
  sources_.clear();
  while (!heap_.empty()) {
    heap_.pop();
  }
  for (auto& f : factories_) {
    sources_.push_back(f());
  }
  for (int i = 0; i < static_cast<int>(sources_.size()); ++i) {
    sources_[static_cast<std::size_t>(i)]->SeekToFirst();
    PushIfValid(i);
  }
  if (!heap_.empty()) {
    Next();
  }
}

bool MergeIterator::Valid() const {
  return valid_;
}

const KeyValue& MergeIterator::Current() const {
  return current_;
}

void MergeIterator::Next() {
  valid_ = false;
  if (heap_.empty()) {
    return;
  }

  std::string target_key = heap_.top().kv.key;
  KeyValue winner;
  bool have_winner = false;

  while (!heap_.empty() && heap_.top().kv.key == target_key) {
    auto e = heap_.top();
    heap_.pop();
    winner = e.kv;
    have_winner = true;
    auto& src = sources_[static_cast<std::size_t>(e.source_index)];
    src->Next();
    PushIfValid(e.source_index);
  }

  if (!have_winner) {
    return;
  }

  if (winner.deleted) {
    if (!heap_.empty()) {
      Next();
    }
    return;
  }

  current_ = winner;
  valid_ = true;
}

}  // namespace dkv
