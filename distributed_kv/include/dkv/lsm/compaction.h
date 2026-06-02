#pragma once

#include <map>
#include <string>
#include <vector>

namespace dkv {

struct SstMeta {
  std::string path;
  int level{0};
  std::size_t key_count{0};
};

// Size-tiered compaction policy (doc: 必须实现).
class SizeTieredCompaction {
 public:
  explicit SizeTieredCompaction(std::size_t level0_trigger = 4);

  bool ShouldCompact(int level, const std::vector<SstMeta>& files) const;
  std::vector<std::string> PickInputs(int level, const std::vector<SstMeta>& files) const;

 private:
  std::size_t level0_trigger_;
};

}  // namespace dkv
