#include "dkv/lsm/leveled_compaction.h"

namespace dkv {

LeveledCompaction::LeveledCompaction(std::size_t level_base_files)
    : base_files_(level_base_files == 0 ? 2 : level_base_files) {}

bool LeveledCompaction::ShouldCompact(int level, const std::vector<SstMeta>& files) const {
  if (level == 0) {
    return files.size() >= base_files_;
  }
  std::size_t limit = base_files_ * static_cast<std::size_t>(level + 1);
  return files.size() > limit;
}

std::vector<std::string> LeveledCompaction::PickInputs(int level,
                                                       const std::vector<SstMeta>& files) const {
  std::vector<std::string> picked;
  if (files.empty()) {
    return picked;
  }
  if (level == 0) {
    picked.push_back(files.front().path);
    return picked;
  }
  picked.push_back(files.front().path);
  return picked;
}

}  // namespace dkv
