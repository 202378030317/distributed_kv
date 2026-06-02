#include "dkv/lsm/compaction.h"

namespace dkv {

SizeTieredCompaction::SizeTieredCompaction(std::size_t level0_trigger)
    : level0_trigger_(level0_trigger == 0 ? 4 : level0_trigger) {}

bool SizeTieredCompaction::ShouldCompact(int level, const std::vector<SstMeta>& files) const {
  if (level == 0) {
    return files.size() >= level0_trigger_;
  }
  return files.size() >= 2;
}

std::vector<std::string> SizeTieredCompaction::PickInputs(int level,
                                                         const std::vector<SstMeta>& files) const {
  std::vector<std::string> picked;
  if (files.empty()) {
    return picked;
  }
  if (level == 0) {
    for (const auto& f : files) {
      picked.push_back(f.path);
    }
    return picked;
  }
  picked.push_back(files.front().path);
  if (files.size() > 1) {
    picked.push_back(files[1].path);
  }
  return picked;
}

}  // namespace dkv
