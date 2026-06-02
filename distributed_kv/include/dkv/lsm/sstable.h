#pragma once

#include "dkv/lsm/bloom_filter.h"

#include <map>
#include <optional>
#include <string>
#include <vector>

namespace dkv {

// SSTable with data block + index block + bloom block (doc checklist).
struct SsTableFooter {
  uint64_t data_offset{0};
  uint64_t index_offset{0};
  uint64_t bloom_offset{0};
  uint32_t key_count{0};
};

class SsTable {
 public:
  static bool Build(const std::string& path, const std::map<std::string, std::string>& data,
                    const std::map<std::string, bool>& tombstones);
  static bool Load(const std::string& path, std::map<std::string, std::string>& data,
                   std::map<std::string, bool>& tombstones);

  bool Open(const std::string& path);
  bool MayContain(const std::string& key) const;
  std::optional<std::string> Get(const std::string& key) const;

 private:
  std::string path_;
  std::map<std::string, std::string> data_;
  std::map<std::string, bool> tombstones_;
  BloomFilter bloom_;
  bool loaded_{false};
};

}  // namespace dkv
