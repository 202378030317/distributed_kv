#pragma once

#include <functional>
#include <map>
#include <memory>
#include <queue>
#include <string>
#include <vector>

namespace dkv {

class SsTable;

struct KeyValue {
  std::string key;
  std::string value;
  bool deleted{false};
};

struct MergeSource {
  virtual ~MergeSource() = default;
  virtual void SeekToFirst() = 0;
  virtual bool Valid() const = 0;
  virtual KeyValue Current() const = 0;
  virtual void Next() = 0;
};

class MergeIterator {
 public:
  using SourceFactory = std::function<std::unique_ptr<MergeSource>()>;

  void AddSource(SourceFactory factory);
  void SeekToFirst();
  bool Valid() const;
  const KeyValue& Current() const;
  void Next();

 private:
  struct HeapEntry {
    KeyValue kv;
    int source_index{0};
    bool operator>(const HeapEntry& o) const { return kv.key > o.kv.key; }
  };

  void PushIfValid(int source_index);

  std::vector<SourceFactory> factories_;
  std::vector<std::unique_ptr<MergeSource>> sources_;
  std::priority_queue<HeapEntry, std::vector<HeapEntry>, std::greater<HeapEntry>> heap_;
  KeyValue current_;
  bool valid_{false};
};

MergeIterator::SourceFactory MakeMemTableSourceFactory(std::map<std::string, std::string> data,
                                                       std::map<std::string, bool> tombstones = {});
MergeIterator::SourceFactory MakeSstSourceFactory(std::shared_ptr<SsTable> table);

}  // namespace dkv
