#pragma once

#include <cstdint>
#include <string>

namespace dkv {

// Checkpoint records durable LSM generation (doc: Checkpoint 实现).
struct CheckpointRecord {
  uint64_t sequence{0};
  uint64_t wal_bytes{0};
  std::string manifest_path;
};

class Checkpoint {
 public:
  explicit Checkpoint(std::string path);

  bool Load(CheckpointRecord& out) const;
  bool Save(const CheckpointRecord& record) const;

 private:
  std::string path_;
};

}  // namespace dkv
