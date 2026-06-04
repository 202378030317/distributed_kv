#include "dkv/cache/lru_cache.h"
#include "dkv/lsm/bloom_filter.h"
#include "dkv/lsm/sstable.h"
#include "dkv/lsm/wal.h"
#include "dkv/lsm/lsm_engine.h"
#include "dkv/shard/consistent_hash.h"
#include "dkv/storage/mvcc.h"

#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>

namespace fs = std::filesystem;

#define TEST(name)                                      \
  void name();                                          \
  struct name##_reg {                                   \
    name##_reg() {                                      \
      std::cout << "RUN " #name "\n";                   \
      name();                                           \
      std::cout << "OK  " #name "\n";                   \
    }                                                   \
  } name##_instance;                                    \
  void name()

TEST(test_lru) {
  dkv::LruCache cache(2);
  cache.Put("a", "1");
  cache.Put("b", "2");
  assert(cache.Get("a"));
  cache.Put("c", "3");
  assert(!cache.Get("b"));
}

TEST(test_sstable_index_lookup) {
  auto dir = fs::temp_directory_path() / "dkv_test_sst";
  fs::remove_all(dir);
  fs::create_directories(dir);
  std::map<std::string, std::string> data{{"a", "1"}, {"b", "2"}, {"c", "3"}};
  std::map<std::string, bool> tombs;
  auto path = (dir / "t.sst").string();
  assert(dkv::SsTable::Build(path, data, tombs));
  dkv::SsTable table;
  assert(table.Open(path));
  assert(table.Get("b") == "2");
  assert(!table.Get("z"));
}

TEST(test_wal_crc) {
  auto dir = fs::temp_directory_path() / "dkv_test_wal";
  fs::remove_all(dir);
  fs::create_directories(dir);
  dkv::Wal wal((dir / "w.log").string());
  assert(wal.Open());
  wal.Append(dkv::WalOp::kPut, "k", "v");
  int replayed = 0;
  wal.Replay([&](dkv::WalOp, const std::string& k, const std::string& v) {
    assert(k == "k" && v == "v");
    replayed++;
  });
  assert(replayed == 1);
}

TEST(test_bloom) {
  dkv::BloomFilter bloom(100);
  bloom.Add("user:42");
  assert(bloom.MayContain("user:42"));
  assert(!bloom.MayContain("missing"));
}

TEST(test_consistent_hash) {
  dkv::ConsistentHashRing ring(64);
  ring.SetShards({0, 1, 2, 3});
  auto s1 = ring.Locate("hello");
  auto s2 = ring.Locate("hello");
  assert(s1 == s2);
}

TEST(test_lsm_scan_checkpoint) {
  auto dir = fs::temp_directory_path() / "dkv_test_scan";
  fs::remove_all(dir);
  dkv::LsmConfig cfg;
  cfg.memtable_flush_threshold = 4;
  cfg.compaction = dkv::CompactionStrategy::kLeveled;
  dkv::LsmEngine engine(dir.string(), cfg);
  assert(engine.Open());
  for (int i = 0; i < 10; ++i) {
    engine.Put("user:" + std::to_string(i), "v");
  }
  auto rows = engine.Scan("user:0", "user:9", 100);
  assert(rows.size() >= 10);
  auto st = engine.Stats();
  assert(st.memtable_flushes >= 1 || st.sst_files_total >= 1);
}

TEST(test_lsm_mvcc) {
  auto dir = fs::temp_directory_path() / "dkv_test_store";
  fs::remove_all(dir);
  dkv::MvccStore store(dir.string());
  assert(store.Open());
  store.Put("k", "v1", 1);
  store.Put("k", "v2", 2);
  assert(store.Get("k") == "v2");
  dkv::LsmEngine& engine = store.Engine();
  engine.Put("bench", "ok");
  assert(engine.Get("bench") == "ok");
}

int main() {
  std::cout << "dkv_test passed\n";
  return 0;
}
