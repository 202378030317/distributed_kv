#pragma once

#include "dkv/lsm/lsm_engine.h"

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace dkv {

struct Version {
  uint64_t commit_ts{0};
  std::string value;
  bool deleted{false};
};

// MVCC layer: multi-version keys with commit timestamp (doc: 必须理解).
class MvccStore {
 public:
  explicit MvccStore(std::string data_dir);

  bool Open();
  void Put(const std::string& key, const std::string& value, uint64_t commit_ts);
  void Delete(const std::string& key, uint64_t commit_ts);
  std::optional<std::string> Get(const std::string& key, uint64_t read_ts = 0);
  std::vector<Version> ScanVersions(const std::string& key, std::size_t limit = 8) const;
  void CompactVersions(uint64_t keep_after_ts);

  LsmEngine& Engine() { return engine_; }
  const LsmEngine& Engine() const { return engine_; }

 private:
  static std::string EncodeKey(const std::string& user_key, uint64_t ts);
  static bool DecodeKey(const std::string& storage_key, std::string& user_key, uint64_t& ts);

  struct VersionMeta {
    uint64_t ts{0};
    bool deleted{false};
  };

  std::string data_dir_;
  LsmEngine engine_;
  std::map<std::string, uint64_t> latest_ts_;
  std::map<std::string, std::vector<VersionMeta>> version_chain_;
  mutable std::mutex mu_;
};

}  // namespace dkv
