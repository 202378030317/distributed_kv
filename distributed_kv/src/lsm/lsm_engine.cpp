#include "dkv/lsm/lsm_engine.h"

#include "dkv/lsm/leveled_compaction.h"
#include "dkv/lsm/manifest.h"

#include <algorithm>
#include <filesystem>
#include <sstream>

namespace dkv {

namespace fs = std::filesystem;

LsmEngine::LsmEngine(std::string data_dir, LsmConfig config)
    : data_dir_(std::move(data_dir)),
      config_(config),
      wal_(data_dir_ + "/wal.log"),
      block_cache_(config.block_cache_capacity),
      checkpoint_(data_dir_ + "/CHECKPOINT") {}

LsmEngine::~LsmEngine() = default;

bool LsmEngine::Open() {
  fs::create_directories(data_dir_);
  for (int i = 0; i < static_cast<int>(config_.max_levels); ++i) {
    fs::create_directories(LevelDir(i));
  }
  if (!wal_.Open()) {
    return false;
  }
  wal_.Replay([this](WalOp op, const std::string& key, const std::string& value) {
    if (op == WalOp::kPut) {
      memtable_.Put(key, value);
    } else {
      memtable_.Delete(key);
    }
  });

  Manifest manifest(data_dir_ + "/MANIFEST");
  manifest.Load();
  level_files_.clear();
  level_files_.resize(config_.max_levels);
  for (const auto& [level, files] : manifest.Levels()) {
    if (level >= 0 && level < static_cast<int>(level_files_.size())) {
      level_files_[level] = files;
    }
  }
  if (manifest.Levels().empty()) {
    LoadSstables();
  }

  CheckpointRecord cpr;
  if (checkpoint_.Load(cpr)) {
    sequence_.store(cpr.sequence);
  }

  opened_ = true;
  return true;
}

void LsmEngine::Put(const std::string& key, const std::string& value) {
  std::lock_guard<std::mutex> lock(mu_);
  stats_.puts++;
  sequence_.fetch_add(1);
  wal_.Append(WalOp::kPut, key, value);
  memtable_.Put(key, value);
  stats_.memtable_keys = memtable_.Size();
  MaybeFlush();
}

void LsmEngine::Delete(const std::string& key) {
  std::lock_guard<std::mutex> lock(mu_);
  stats_.deletes++;
  sequence_.fetch_add(1);
  wal_.Append(WalOp::kDelete, key);
  memtable_.Delete(key);
  stats_.memtable_keys = memtable_.Size();
  MaybeFlush();
}

std::optional<std::string> LsmEngine::Get(const std::string& key) {
  std::lock_guard<std::mutex> lock(mu_);
  stats_.gets++;
  if (auto v = memtable_.Get(key)) {
    stats_.get_hits++;
    return v;
  }
  for (int level = 0; level < static_cast<int>(level_files_.size()); ++level) {
    for (auto it = level_files_[level].rbegin(); it != level_files_[level].rend(); ++it) {
      auto table = OpenSstCached(*it);
      if (!table) {
        continue;
      }
      if (!table->MayContain(key)) {
        stats_.bloom_filtered++;
        continue;
      }
      if (auto v = table->Get(key)) {
        stats_.get_hits++;
        return v;
      }
    }
  }
  return std::nullopt;
}

std::vector<KeyValue> LsmEngine::Scan(const std::string& start_key, const std::string& end_key,
                                      std::size_t limit) {
  std::lock_guard<std::mutex> lock(mu_);
  MergeIterator iter;
  iter.AddSource(memtable_.Snapshot());
  for (int level = 0; level < static_cast<int>(level_files_.size()); ++level) {
    for (const auto& path : level_files_[level]) {
      std::map<std::string, std::string> data;
      std::map<std::string, bool> tombs;
      SsTable::Load(path, data, tombs);
      std::map<std::string, std::string> filtered;
      for (const auto& [k, v] : data) {
        if (k >= start_key && k <= end_key) {
          filtered[k] = v;
        }
      }
      iter.AddSource(filtered);
    }
  }
  iter.SeekToFirst();

  std::vector<KeyValue> out;
  while (iter.Valid() && out.size() < limit) {
    const auto& cur = iter.Current();
    if (cur.key >= start_key && cur.key <= end_key) {
      out.push_back(cur);
    }
    iter.Next();
  }
  return out;
}

void LsmEngine::Compact() {
  std::lock_guard<std::mutex> lock(mu_);
  RunCompaction();
}

LsmStats LsmEngine::Stats() const {
  std::lock_guard<std::mutex> lock(mu_);
  LsmStats s = stats_;
  s.memtable_keys = memtable_.Size();
  s.sst_files_total = 0;
  for (const auto& lvl : level_files_) {
    s.sst_files_total += lvl.size();
  }
  s.block_cache_hits = block_cache_.Hits();
  s.block_cache_misses = block_cache_.Misses();
  return s;
}

void LsmEngine::ResetStats() {
  std::lock_guard<std::mutex> lock(mu_);
  stats_ = {};
}

std::shared_ptr<SsTable> LsmEngine::OpenSstCached(const std::string& path) {
  if (auto cached = block_cache_.GetTable(path)) {
    return cached;
  }
  auto table = std::make_shared<SsTable>();
  if (!table->Open(path)) {
    return nullptr;
  }
  block_cache_.PutTable(path, table);
  return table;
}

void LsmEngine::MaybeFlush() {
  if (memtable_.Size() < config_.memtable_flush_threshold) {
    return;
  }
  auto snap = memtable_.Snapshot();
  std::map<std::string, bool> tombs;
  auto path = NextSstPath(0);
  SsTable::Build(path, snap, tombs);
  if (level_files_.empty()) {
    level_files_.resize(config_.max_levels);
  }
  level_files_[0].push_back(path);
  stats_.memtable_flushes++;
  wal_.Clear();
  memtable_ = MemTable{};
  stats_.memtable_keys = 0;
  SaveCheckpoint();
  RunCompaction();
}

void LsmEngine::RunCompaction() {
  if (level_files_.empty()) {
    level_files_.resize(config_.max_levels);
  }

  auto run_policy = [&](auto& policy) {
    for (int level = 0; level < static_cast<int>(level_files_.size()); ++level) {
      std::vector<SstMeta> metas;
      for (const auto& path : level_files_[level]) {
        metas.push_back({path, level, 0});
      }
      if (!policy.ShouldCompact(level, metas)) {
        continue;
      }
      auto inputs = policy.PickInputs(level, metas);
      std::map<std::string, std::string> merged;
      std::map<std::string, bool> tombs;
      for (const auto& path : inputs) {
        std::map<std::string, std::string> data;
        std::map<std::string, bool> t;
        SsTable::Load(path, data, t);
        for (const auto& [k, v] : data) {
          if (!t.count(k)) {
            merged[k] = v;
          }
        }
        for (const auto& [k, _] : t) {
          merged.erase(k);
          tombs[k] = true;
        }
        block_cache_.Invalidate(path);
        fs::remove(path);
      }
      level_files_[level].erase(
          std::remove_if(level_files_[level].begin(), level_files_[level].end(),
                         [&](const std::string& p) {
                           return std::find(inputs.begin(), inputs.end(), p) != inputs.end();
                         }),
          level_files_[level].end());
      if (!inputs.empty()) {
        int target = std::min(level + 1, static_cast<int>(level_files_.size()) - 1);
        auto out = NextSstPath(target);
        SsTable::Build(out, merged, tombs);
        level_files_[target].push_back(out);
        stats_.compactions++;
      }
    }
  };

  if (config_.compaction == CompactionStrategy::kLeveled) {
    LeveledCompaction policy;
    run_policy(policy);
  } else {
    SizeTieredCompaction policy;
    run_policy(policy);
  }

  Manifest manifest(data_dir_ + "/MANIFEST");
  for (int level = 0; level < static_cast<int>(level_files_.size()); ++level) {
    manifest.SetLevel(level, level_files_[level]);
  }
  manifest.Save();
}

void LsmEngine::SaveCheckpoint() {
  CheckpointRecord rec;
  rec.sequence = sequence_.load();
  rec.manifest_path = data_dir_ + "/MANIFEST";
  checkpoint_.Save(rec);
}

void LsmEngine::LoadSstables() {
  level_files_.clear();
  level_files_.resize(config_.max_levels);
  for (int level = 0; level < static_cast<int>(config_.max_levels); ++level) {
    for (const auto& entry : fs::directory_iterator(LevelDir(level))) {
      if (entry.path().extension() == ".sst") {
        level_files_[level].push_back(entry.path().string());
      }
    }
    std::sort(level_files_[level].begin(), level_files_[level].end());
  }
}

std::string LsmEngine::LevelDir(int level) const {
  return data_dir_ + "/L" + std::to_string(level);
}

std::string LsmEngine::NextSstPath(int level) {
  auto seq = sst_seq_.fetch_add(1);
  std::ostringstream oss;
  oss << LevelDir(level) << "/" << seq << ".sst";
  return oss.str();
}

}  // namespace dkv
