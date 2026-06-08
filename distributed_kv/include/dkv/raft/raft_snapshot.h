#pragma once

#include "dkv/raft/raft_storage.h"
#include "dkv/raft/raft_types.h"

namespace dkv {

class RaftSnapshotter {
 public:
// storage	持久化存储指针	用于保存/加载快照
// log_threshold	日志条数阈值	256（超过 256 条就考虑快照）
  RaftSnapshotter(RaftStorage* storage, std::size_t log_threshold = 256);
// 判断当前日志是否太长，需要做快照
  bool ShouldSnapshot(std::size_t log_size) const;
// 将状态机数据打包成快照负载,state_dump 是状态机的完整数据（如 LSM 树的 SST 文件内容）
// 返回打包后的快照数据（元数据 + 状态数据）
  std::string BuildSnapshotPayload(const std::string& state_dump) const;
// 接收 Leader 发来的快照，安装到本地，恢复状态机
  bool Install(const InstallSnapshotRequest& req, std::string& restored_state) const;

 private:
  RaftStorage* storage_;
  std::size_t threshold_;
};

}  // namespace dkv
