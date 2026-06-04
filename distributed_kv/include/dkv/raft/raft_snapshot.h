#pragma once

#include "dkv/raft/raft_storage.h"
#include "dkv/raft/raft_types.h"

namespace dkv {

// Snapshot helper: compact log when it grows too large (doc: 必须实现).
class RaftSnapshotter {
 public:
  RaftSnapshotter(RaftStorage* storage, std::size_t log_threshold = 256);

  bool ShouldSnapshot(std::size_t log_size) const;
  std::string BuildSnapshotPayload(const std::string& state_dump) const;
  bool Install(const InstallSnapshotRequest& req, std::string& restored_state) const;

 private:
  RaftStorage* storage_;
  std::size_t threshold_;
};

}  // namespace dkv
