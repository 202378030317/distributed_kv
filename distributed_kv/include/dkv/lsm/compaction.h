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
  class SizeTieredCompaction {
   public:
  // level0_trigger = 4：Level 0 文件数达到 4 个时触发合并
    explicit SizeTieredCompaction(std::size_t level0_trigger = 4);
  // 判断指定层级的文件是否需要合并
  // level	要检查的层级（0, 1, 2...）
  // files	该层级的所有 SSTable 文件
    bool ShouldCompact(int level, const std::vector<SstMeta>& files) const;
  // 选择参与合并的文件
    std::vector<std::string> PickInputs(int level, const std::vector<SstMeta>& files) const;
  
   private:
    std::size_t level0_trigger_;
  };
}
