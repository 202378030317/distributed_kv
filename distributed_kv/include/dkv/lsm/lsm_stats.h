#pragma once

#include <cstddef>
#include <cstdint>

namespace dkv {
  struct LsmStats {
    uint64_t puts{0};
    uint64_t deletes{0};
    uint64_t gets{0};
  
    uint64_t get_hits{0};          // 读取命中次数（找到数据）
    uint64_t memtable_flushes{0};  // Memtable 刷盘次数
    uint64_t compactions{0};       // 合并操作次数
    uint64_t bloom_filtered{0};    // 布隆过滤器拦截次数
    uint64_t block_cache_hits{0};  // 块缓存命中次数
    uint64_t block_cache_misses{0};// 块缓存未命中次数
    std::size_t memtable_keys{0};  // Memtable 中的 key 数量
    std::size_t sst_files_total{0};// SSTable 文件总数
  };
}
