#pragma once

#include "dkv/common/types.h"

#include <functional>
#include <string>
#include <vector>

namespace dkv {

enum class RaftState { kFollower, kCandidate, kLeader };

struct LogEntry {
  Term term{0};
  LogIndex index{0};
  std::string command;
};

struct AppendEntriesRequest {
  Term term{0};
  NodeId leader_id{0};
  LogIndex prev_log_index{0};
  Term prev_log_term{0};
  std::vector<LogEntry> entries;
  LogIndex leader_commit{0};
};

struct AppendEntriesResponse {
  Term term{0};
  bool success{false};
  LogIndex match_index{0};
  LogIndex conflict_index{0};
  Term conflict_term{0};  // Raft: decrement nextIndex until term matches
};

struct PreVoteRequest {
  Term term{0};
  NodeId candidate_id{0};
  LogIndex last_log_index{0};
  Term last_log_term{0};
};

struct PreVoteResponse {
  Term term{0};
  bool pre_vote_granted{false};
};

struct ReadIndexRequest {
  Term term{0};
  NodeId leader_id{0};
};

struct ReadIndexResponse {
  Term term{0};
  bool ok{false};
  LogIndex read_index{0};
};

struct RequestVoteRequest {
  Term term{0};
  NodeId candidate_id{0};
  LogIndex last_log_index{0};
  Term last_log_term{0};
};

struct RequestVoteResponse {
  Term term{0};
  bool vote_granted{false};
};

struct InstallSnapshotRequest {
  Term term{0};
  NodeId leader_id{0};
  LogIndex last_included_index{0};
  Term last_included_term{0};
  std::string data;
};

struct InstallSnapshotResponse {
  Term term{0};
  bool accepted{false};
};

using ApplyCallback = std::function<void(const std::string& command)>;

using SendInstallSnapshotFn =
    std::function<InstallSnapshotResponse(const PeerAddress&, const InstallSnapshotRequest&)>;

}  // namespace dkv
