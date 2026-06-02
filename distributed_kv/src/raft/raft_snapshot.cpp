#include "dkv/raft/raft_snapshot.h"

namespace dkv {

RaftSnapshotter::RaftSnapshotter(RaftStorage* storage, std::size_t log_threshold)
    : storage_(storage), threshold_(log_threshold) {}

bool RaftSnapshotter::ShouldSnapshot(std::size_t log_size) const {
  return log_size >= threshold_;
}

std::string RaftSnapshotter::BuildSnapshotPayload(const std::string& state_dump) const {
  return state_dump;
}

bool RaftSnapshotter::Install(const InstallSnapshotRequest& req, std::string& restored_state) const {
  storage_->SaveSnapshot(req.last_included_index, req.last_included_term, req.data);
  restored_state = req.data;
  return true;
}

}  // namespace dkv
