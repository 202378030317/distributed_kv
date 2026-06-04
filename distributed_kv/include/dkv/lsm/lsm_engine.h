#pragma once

#include "dkv/lsm/block_cache.h"
#include "dkv/lsm/checkpoint.h"
#include "dkv/lsm/compaction.h"
#include "dkv/lsm/iterator.h"
#include "dkv/lsm/lsm_stats.h"
#include "dkv/lsm/memtable.h"
#include "dkv/lsm/sstable.h"
#include "dkv/lsm/wal.h"

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace dkv {

enum class CompactionStrategy { kSizeTiered, kLeveled };

struct LsmConfig {
  std::size_t memtable_flush_threshold = 64;
  std::size_t max_levels = 4;
  CompactionStrategy compaction = CompactionStrategy::kSizeTiered;
  std::size_t block_cache_capacity = 64;
  std::size_t scan_limit_per_source = 4096;
};

// LSM-tree: WAL + memtable + SSTables + bloom + manifest + checkpoint + block cache.
class LsmEngine {
 public:
  LsmEngine(std::string data_dir, LsmConfig config = {});
  ~LsmEngine();

  bool Open();
  void Put(const std::string& key, const std::string& value);
  void Delete(const std::string& key);
  std::optional<std::string> Get(const std::string& key);

  // Range scan [start_key, end_key] inclusive by string order.
  std::vector<KeyValue> Scan(const std::string& start_key, const std::string& end_key,
                             std::size_t limit = 1000);

  void Compact();
  LsmStats Stats() const;
  void ResetStats();

 private:
  std::shared_ptr<SsTable> OpenSstCached(const std::string& path);
  void MaybeFlush();
  void RunCompaction();
  void CompactInputFiles(const std::vector<std::string>& inputs, int target_level);
  void LoadSstables();
  void SaveCheckpoint();
  std::string LevelDir(int level) const;
  std::string NextSstPath(int level);

  std::string data_dir_;
  LsmConfig config_;
  Wal wal_;
  MemTable memtable_;
  BlockCache block_cache_;
  Checkpoint checkpoint_;
  mutable std::mutex mu_;
  std::vector<std::vector<std::string>> level_files_;
  std::atomic<uint64_t> sst_seq_{0};
  std::atomic<uint64_t> sequence_{0};
  mutable LsmStats stats_;
  bool opened_{false};
};

}  // namespace dkv
