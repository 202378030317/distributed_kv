#pragma once

#include <cstdint>
#include <string>

namespace dkv {
  struct CheckpointRecord {
    uint64_t sequence{0};
    uint64_t wal_bytes{0};
    std::string manifest_path;
  };
  class Checkpoint {
   public:
// 指定检查点文件位置
    explicit Checkpoint(std::string path);
// 读取最后一个检查点
    bool Load(CheckpointRecord& out) const;
// 保存当前检查点
    bool Save(const CheckpointRecord& record) const;
  
   private:
    std::string path_;
  };
}  
