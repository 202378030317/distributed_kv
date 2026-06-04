#pragma once

#include "dkv/raft/raft_log.h"
#include "dkv/raft/raft_metrics.h"
#include "dkv/raft/raft_snapshot.h"
#include "dkv/raft/raft_storage.h"
#include "dkv/raft/raft_types.h"

#include <atomic>
#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

namespace dkv {

struct RaftConfig {
  NodeId node_id{0};
  std::vector<PeerAddress> peers;
  std::chrono::milliseconds election_timeout_min{150};
  std::chrono::milliseconds election_timeout_max{300};
  std::chrono::milliseconds heartbeat_interval{50};
  std::size_t max_entries_per_append{128};
  std::size_t pipeline_window{4};
  bool enable_pre_vote{true};
  bool enable_read_index{true};
};

using SendAppendEntriesFn =
    std::function<AppendEntriesResponse(const PeerAddress&, const AppendEntriesRequest&)>;
using SendRequestVoteFn =
    std::function<RequestVoteResponse(const PeerAddress&, const RequestVoteRequest&)>;
using SendPreVoteFn =
    std::function<PreVoteResponse(const PeerAddress&, const PreVoteRequest&)>;

class RaftNode {
 public:
  RaftNode(RaftConfig config, ApplyCallback apply_cb, SendAppendEntriesFn append_fn,
           SendRequestVoteFn vote_fn, std::string storage_dir = {},
           SendPreVoteFn pre_vote_fn = {}, SendInstallSnapshotFn install_snapshot_fn = {});
  ~RaftNode();

  void Start();
  void Stop();

  bool IsLeader() const;
  NodeId LeaderId() const;
  Term CurrentTerm() const;

  // Client proposals (only leader accepts).
  Status Propose(const std::string& command, LogIndex* out_index = nullptr);
  bool WaitApplied(LogIndex index, std::chrono::milliseconds timeout);

  // Linearizable read (ReadIndex): leader confirms commit index then waits apply.
  bool ReadIndex(std::chrono::milliseconds timeout);

  const RaftMetrics& Metrics() const { return metrics_; }
  RaftState State() const;

  AppendEntriesResponse HandleAppendEntries(const AppendEntriesRequest& req);
  RequestVoteResponse HandleRequestVote(const RequestVoteRequest& req);
  PreVoteResponse HandlePreVote(const PreVoteRequest& req);
  InstallSnapshotResponse HandleInstallSnapshot(const InstallSnapshotRequest& req);

 private:
  void MainLoop();
  void BecomeFollower(Term term);
  void BecomeCandidate();
  void BecomeLeader();
  void ResetElectionTimer();
  int ElectionTimeoutMs() const;
  void ReplicateToFollowers();
  void ReplicatePipeline(const PeerAddress& peer, Term term, LogIndex leader_commit);
  void SendHeartbeat(const PeerAddress& peer, Term term, LogIndex leader_commit);
  bool RunPreVote(Term term, LogIndex last_idx, Term last_term);
  void AdvanceCommitIndex();
  void ApplyCommitted();
  void MaybeInstallSnapshotToPeer(const PeerAddress& peer);

  RaftConfig config_;
  ApplyCallback apply_cb_;
  SendAppendEntriesFn append_fn_;
  SendRequestVoteFn vote_fn_;
  SendPreVoteFn pre_vote_fn_;
  SendInstallSnapshotFn install_snapshot_fn_;

  mutable std::mutex mu_;
  RaftState state_{RaftState::kFollower};
  Term current_term_{0};
  NodeId voted_for_{0};
  NodeId leader_id_{0};
  RaftLog log_;
  LogIndex commit_index_{0};
  LogIndex last_applied_{0};
  std::map<NodeId, LogIndex> next_index_;
  std::map<NodeId, LogIndex> match_index_;

  std::atomic<bool> running_{false};
  std::thread worker_;
  std::chrono::steady_clock::time_point last_heartbeat_;
  std::chrono::steady_clock::time_point election_deadline_;

  std::unique_ptr<RaftStorage> storage_;
  std::string snapshot_state_dump_;
  std::size_t snapshot_threshold_{256};
  RaftMetrics metrics_;
  LogIndex read_index_pending_{0};
  std::map<NodeId, int> inflight_appends_;
};

}  // namespace dkv
