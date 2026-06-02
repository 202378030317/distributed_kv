#pragma once

#include "dkv/lsm/compaction.h"

#include <cstddef>
#include <vector>

namespace dkv {

// Leveled compaction (doc: 理解 Leveled -> 可选策略，读放大更小).
class LeveledCompaction {
 public:
  explicit LeveledCompaction(std::size_t level_base_files = 2);

  bool ShouldCompact(int level, const std::vector<SstMeta>& files) const;
  std::vector<std::string> PickInputs(int level, const std::vector<SstMeta>& files) const;

 private:
  std::size_t base_files_;
};

}  // namespace dkv
