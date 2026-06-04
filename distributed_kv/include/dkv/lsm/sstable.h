#pragma once

#include "dkv/lsm/bloom_filter.h"

#include <cstdint>
#include <fstream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace dkv {

struct SsTableFooter {
  uint64_t data_offset{0};
  uint64_t index_offset{0};
  uint64_t bloom_offset{0};
  uint32_t key_count{0};
  uint32_t format_version{2};
};

struct IndexEntry {
  std::string key;
  uint64_t record_offset{0};
};

// Full SSTable: on-disk data block + sorted index (binary search) + bloom; no full-table RAM load.
class SsTable {
 public:
  static bool Build(const std::string& path, const std::map<std::string, std::string>& data,
                    const std::map<std::string, bool>& tombstones);

  bool Open(const std::string& path);
  bool MayContain(const std::string& key) const;
  std::optional<std::string> Get(const std::string& key) const;

  const std::vector<IndexEntry>& Index() const { return index_; }
  std::size_t KeyCount() const { return index_.size(); }

  class Iterator {
   public:
    explicit Iterator(const SsTable* table);
    void SeekToFirst();
    bool Valid() const;
    const std::string& Key() const;
    const std::string& Value() const;
    bool IsDeleted() const;
    void Next();

   private:
    bool LoadCurrent();

    const SsTable* table_{nullptr};
    std::size_t index_pos_{0};
    std::string key_;
    std::string value_;
    bool deleted_{false};
    bool valid_{false};
  };

  std::unique_ptr<Iterator> NewIterator() const;

 private:
  std::optional<std::string> ReadRecordAt(uint64_t offset, std::string& key_out, bool& tomb) const;
  int LowerBoundIndex(const std::string& key) const;

  std::string path_;
  SsTableFooter footer_{};
  std::vector<IndexEntry> index_;
  BloomFilter bloom_;
  mutable std::ifstream file_;
  bool opened_{false};
};

}  // namespace dkv
