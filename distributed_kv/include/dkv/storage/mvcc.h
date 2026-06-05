#pragma once

#include "dkv/lsm/lsm_engine.h"

#include <cstdint>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace dkv {
// 单个版本：代表一个 key 在某个时间戳的状态。
struct Version {
  uint64_t commit_ts{0};
  std::string value;
  bool deleted{false};
};

class MvccStore {
 public:
  explicit MvccStore(std::string data_dir);
// 打开存储：初始化 LSM 引擎，加载元数据。
  bool Open();
  void Put(const std::string& key, const std::string& value, uint64_t commit_ts);
  void Delete(const std::string& key, uint64_t commit_ts);
  std::optional<std::string> Get(const std::string& key, uint64_t read_ts = 0);
// 扫描版本历史：返回 key 的所有版本（最多 limit 个）。
  std::vector<Version> ScanVersions(const std::string& key, std::size_t limit = 8) const;
// 压缩版本：删除 commit_ts < keep_after_ts 的旧版本。
// 目的：防止版本无限增长，释放存储空间。
  void CompactVersions(uint64_t keep_after_ts);
// 获取底层 LSM 引擎：用于直接操作（如批量扫描）。
  LsmEngine& Engine() { return engine_; }
  const LsmEngine& Engine() const { return engine_; }

 private:
// 编码和解码函数
  static std::string EncodeKey(const std::string& user_key, uint64_t ts);
  static bool DecodeKey(const std::string& storage_key, std::string& user_key, uint64_t& ts);
// 版本元数据：用于 version_chain_ 内存缓存。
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
