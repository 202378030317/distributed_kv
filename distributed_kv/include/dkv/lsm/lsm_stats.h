#pragma once

#include <cstddef>
#include <cstdint>

namespace dkv {

struct LsmStats {
  uint64_t puts{0};
  uint64_t deletes{0};
  uint64_t gets{0};
  uint64_t get_hits{0};
  uint64_t memtable_flushes{0};
  uint64_t compactions{0};
  uint64_t bloom_filtered{0};
  uint64_t block_cache_hits{0};
  uint64_t block_cache_misses{0};
  std::size_t memtable_keys{0};
  std::size_t sst_files_total{0};
};

}  // namespace dkv
