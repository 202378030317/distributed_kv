#include "dkv/raft/raft_node.h"

#include <algorithm>
#include <random>

namespace dkv {

RaftNode::RaftNode(RaftConfig config, ApplyCallback apply_cb, SendAppendEntriesFn append_fn,
                   SendRequestVoteFn vote_fn, std::string storage_dir, SendPreVoteFn pre_vote_fn,
                   SendInstallSnapshotFn install_snapshot_fn)
    : config_(std::move(config)),
      apply_cb_(std::move(apply_cb)),
      append_fn_(std::move(append_fn)),
      vote_fn_(std::move(vote_fn)),
      pre_vote_fn_(std::move(pre_vote_fn)),
      install_snapshot_fn_(std::move(install_snapshot_fn)) {
  if (!storage_dir.empty()) {
    storage_ = std::make_unique<RaftStorage>(std::move(storage_dir));
  }
}

RaftNode::~RaftNode() { Stop(); }

void RaftNode::Start() {
  if (running_.exchange(true)) {
    return;
  }
  if (storage_) {
    storage_->Open();
    auto st = storage_->LoadState();
    current_term_ = st.current_term;
    voted_for_ = st.voted_for;
    auto persisted = storage_->LoadLog();
    if (!persisted.empty()) {
      log_.Append(persisted);
      commit_index_ = log_.LastIndex();
    }
    if (auto meta = storage_->LatestSnapshotMeta()) {
      last_applied_ = meta->first;
      commit_index_ = std::max(commit_index_, meta->first);
      snapshot_state_dump_ = storage_->LoadSnapshotData();
    }
  }
  ResetElectionTimer();
  worker_ = std::thread([this] { MainLoop(); });
}

void RaftNode::Stop() {
  if (!running_.exchange(false)) {
    return;
  }
  if (worker_.joinable()) {
    worker_.join();
  }
}

bool RaftNode::IsLeader() const {
  std::lock_guard<std::mutex> lock(mu_);
  return state_ == RaftState::kLeader;
}

RaftState RaftNode::State() const {
  std::lock_guard<std::mutex> lock(mu_);
  return state_;
}

NodeId RaftNode::LeaderId() const {
  std::lock_guard<std::mutex> lock(mu_);
  return leader_id_;
}

Term RaftNode::CurrentTerm() const {
  std::lock_guard<std::mutex> lock(mu_);
  return current_term_;
}

Status RaftNode::Propose(const std::string& command, LogIndex* out_index) {
  std::lock_guard<std::mutex> lock(mu_);
  if (state_ != RaftState::kLeader) {
    return Status::Error("not leader");
  }
  LogEntry e;
  e.term = current_term_;
  e.index = log_.LastIndex() + 1;
  e.command = command;
  log_.Append({e});
  if (storage_) {
    storage_->AppendEntries({e});
    if (log_.Size() >= snapshot_threshold_) {
      storage_->SaveSnapshot(e.index, e.term, snapshot_state_dump_);
      log_.TruncateFrom(e.index + 1);
    }
  }
  if (out_index) {
    *out_index = e.index;
  }
  return Status::OK();
}

bool RaftNode::WaitApplied(LogIndex index, std::chrono::milliseconds timeout) {
  auto deadline = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < deadline) {
    {
      std::lock_guard<std::mutex> lock(mu_);
      if (last_applied_ >= index) {
        return true;
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    ApplyCommitted();
  }
  return false;
}

bool RaftNode::ReadIndex(std::chrono::milliseconds timeout) {
  if (!config_.enable_read_index) {
    return IsLeader();
  }
  LogIndex committed = 0;
  Term term = 0;
  {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ != RaftState::kLeader) {
      return false;
    }
    committed = commit_index_;
    term = current_term_;
    read_index_pending_ = committed;
    metrics_.read_index_queries.fetch_add(1, std::memory_order_relaxed);
  }

  for (const auto& peer : config_.peers) {
    SendHeartbeat(peer, term, committed);
  }

  auto deadline = std::chrono::steady_clock::now() + timeout;
  while (std::chrono::steady_clock::now() < deadline) {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ != RaftState::kLeader || current_term_ != term) {
      return false;
    }
    if (last_applied_ >= read_index_pending_) {
      return true;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  return false;
}

AppendEntriesResponse RaftNode::HandleAppendEntries(const AppendEntriesRequest& req) {
  std::lock_guard<std::mutex> lock(mu_);
  AppendEntriesResponse resp;
  resp.term = current_term_;

  if (req.term < current_term_) {
    resp.conflict_index = log_.LastIndex();
    return resp;
  }

  if (req.term > current_term_ || state_ != RaftState::kFollower) {
    BecomeFollower(req.term);
  }
  leader_id_ = req.leader_id;
  ResetElectionTimer();

  if (req.prev_log_index > log_.LastIndex()) {
    resp.conflict_index = log_.LastIndex();
    resp.conflict_term = log_.LastTerm();
    return resp;
  }
  if (req.prev_log_index > 0) {
    auto prev = log_.At(req.prev_log_index);
    if (prev.term != req.prev_log_term) {
      resp.conflict_index = req.prev_log_index;
      resp.conflict_term = prev.term;
      return resp;
    }
  }

  if (!req.entries.empty()) {
    log_.TruncateFrom(req.prev_log_index + 1);
    log_.Append(req.entries);
    if (storage_) {
      storage_->AppendEntries(req.entries);
    }
  }

  if (req.leader_commit > commit_index_) {
    commit_index_ = std::min(req.leader_commit, log_.LastIndex());
  }

  resp.success = true;
  resp.match_index = log_.LastIndex();
  return resp;
}

RequestVoteResponse RaftNode::HandleRequestVote(const RequestVoteRequest& req) {
  std::lock_guard<std::mutex> lock(mu_);
  RequestVoteResponse resp;
  resp.term = current_term_;

  if (req.term < current_term_) {
    return resp;
  }
  if (req.term > current_term_) {
    BecomeFollower(req.term);
  }

  bool up_to_date = req.last_log_term > log_.LastTerm() ||
                    (req.last_log_term == log_.LastTerm() && req.last_log_index >= log_.LastIndex());

  if ((voted_for_ == 0 || voted_for_ == req.candidate_id) && up_to_date) {
    voted_for_ = req.candidate_id;
    resp.vote_granted = true;
    ResetElectionTimer();
    if (storage_) {
      storage_->SaveState(current_term_, voted_for_);
    }
  }
  return resp;
}

PreVoteResponse RaftNode::HandlePreVote(const PreVoteRequest& req) {
  std::lock_guard<std::mutex> lock(mu_);
  PreVoteResponse resp;
  resp.term = current_term_;

  if (req.term <= current_term_) {
    return resp;
  }

  bool up_to_date = req.last_log_term > log_.LastTerm() ||
                    (req.last_log_term == log_.LastTerm() && req.last_log_index >= log_.LastIndex());

  if (leader_id_ == 0 && up_to_date) {
    resp.pre_vote_granted = true;
    metrics_.pre_votes_granted.fetch_add(1, std::memory_order_relaxed);
    ResetElectionTimer();
  }
  return resp;
}

InstallSnapshotResponse RaftNode::HandleInstallSnapshot(const InstallSnapshotRequest& req) {
  std::lock_guard<std::mutex> lock(mu_);
  InstallSnapshotResponse resp;
  resp.term = current_term_;
  if (req.term < current_term_) {
    return resp;
  }
  if (req.term > current_term_) {
    BecomeFollower(req.term);
  }
  if (storage_) {
    storage_->SaveSnapshot(req.last_included_index, req.last_included_term, req.data);
    log_.TruncateFrom(req.last_included_index);
    commit_index_ = req.last_included_index;
    last_applied_ = req.last_included_index;
    snapshot_state_dump_ = req.data;
    resp.accepted = true;
    metrics_.snapshots_installed.fetch_add(1, std::memory_order_relaxed);
  }
  return resp;
}

void RaftNode::MainLoop() {
  while (running_) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    std::unique_lock<std::mutex> lock(mu_);
    auto now = std::chrono::steady_clock::now();

    if (state_ == RaftState::kLeader) {
      if (now - last_heartbeat_ >= config_.heartbeat_interval) {
        last_heartbeat_ = now;
        lock.unlock();
        ReplicateToFollowers();
        ApplyCommitted();
        continue;
      }
    } else if (now >= election_deadline_) {
      lock.unlock();
      BecomeCandidate();
      continue;
    }
    lock.unlock();
    ApplyCommitted();
  }
}

void RaftNode::BecomeFollower(Term term) {
  state_ = RaftState::kFollower;
  current_term_ = term;
  voted_for_ = 0;
  leader_id_ = 0;
  if (storage_) {
    storage_->SaveState(current_term_, voted_for_);
  }
  ResetElectionTimer();
}

bool RaftNode::RunPreVote(Term term, LogIndex last_idx, Term last_term) {
  if (!pre_vote_fn_) {
    return true;
  }
  int grants = 1;
  PreVoteRequest req;
  req.term = term;
  req.candidate_id = config_.node_id;
  req.last_log_index = last_idx;
  req.last_log_term = last_term;

  for (const auto& peer : config_.peers) {
    if (peer.node_id == config_.node_id) {
      continue;
    }
    auto resp = pre_vote_fn_(peer, req);
    if (resp.pre_vote_granted) {
      grants++;
    }
  }
  return grants > static_cast<int>(config_.peers.size()) / 2;
}

void RaftNode::BecomeCandidate() {
  metrics_.elections_started.fetch_add(1, std::memory_order_relaxed);

  Term term = 0;
  LogIndex last_idx = 0;
  Term last_term = 0;
  std::vector<PeerAddress> peers;
  {
    std::lock_guard<std::mutex> lock(mu_);
    last_idx = log_.LastIndex();
    last_term = log_.LastTerm();
    peers = config_.peers;
    term = current_term_ + 1;
  }

  if (config_.enable_pre_vote && !RunPreVote(term, last_idx, last_term)) {
    ResetElectionTimer();
    return;
  }

  {
    std::lock_guard<std::mutex> lock(mu_);
    state_ = RaftState::kCandidate;
    current_term_ = term;
    voted_for_ = config_.node_id;
    leader_id_ = 0;
    if (storage_) {
      storage_->SaveState(current_term_, voted_for_);
    }
  }

  int votes = 1;
  RequestVoteRequest req;
  req.term = term;
  req.candidate_id = config_.node_id;
  req.last_log_index = last_idx;
  req.last_log_term = last_term;

  for (const auto& peer : peers) {
    if (peer.node_id == config_.node_id) {
      continue;
    }
    auto resp = vote_fn_(peer, req);
    std::lock_guard<std::mutex> lock2(mu_);
    if (resp.term > current_term_) {
      BecomeFollower(resp.term);
      return;
    }
    if (resp.vote_granted) {
      votes++;
    }
  }

  std::lock_guard<std::mutex> lock3(mu_);
  if (state_ == RaftState::kCandidate && votes > static_cast<int>(peers.size()) / 2) {
    BecomeLeader();
    metrics_.elections_won.fetch_add(1, std::memory_order_relaxed);
  } else {
    ResetElectionTimer();
  }
}

void RaftNode::BecomeLeader() {
  state_ = RaftState::kLeader;
  leader_id_ = config_.node_id;
  next_index_.clear();
  match_index_.clear();
  inflight_appends_.clear();
  for (const auto& p : config_.peers) {
    next_index_[p.node_id] = log_.LastIndex() + 1;
    match_index_[p.node_id] = 0;
    inflight_appends_[p.node_id] = 0;
  }
  last_heartbeat_ = std::chrono::steady_clock::time_point{};
}

void RaftNode::ResetElectionTimer() {
  election_deadline_ =
      std::chrono::steady_clock::now() + std::chrono::milliseconds(ElectionTimeoutMs());
}

int RaftNode::ElectionTimeoutMs() const {
  static thread_local std::mt19937 rng{std::random_device{}()};
  std::uniform_int_distribution<int> dist(config_.election_timeout_min.count(),
                                          config_.election_timeout_max.count());
  return dist(rng);
}

void RaftNode::SendHeartbeat(const PeerAddress& peer, Term term, LogIndex leader_commit) {
  AppendEntriesRequest req;
  {
    std::lock_guard<std::mutex> lock(mu_);
    LogIndex next = next_index_[peer.node_id];
    LogIndex prev = next > 0 ? next - 1 : 0;
    req.term = term;
    req.leader_id = config_.node_id;
    req.prev_log_index = prev;
    req.prev_log_term = prev == 0 ? 0 : log_.At(prev).term;
    req.leader_commit = leader_commit;
  }
  metrics_.append_entries_sent.fetch_add(1, std::memory_order_relaxed);
  append_fn_(peer, req);
}

void RaftNode::ReplicatePipeline(const PeerAddress& peer, Term term, LogIndex leader_commit) {
  for (std::size_t w = 0; w < config_.pipeline_window; ++w) {
    AppendEntriesRequest req;
    bool has_entries = false;
    {
      std::lock_guard<std::mutex> lock(mu_);
      if (state_ != RaftState::kLeader) {
        return;
      }
      LogIndex next = next_index_[peer.node_id];
      LogIndex last = log_.LastIndex();
      if (next > last) {
        break;
      }
      LogIndex prev = next > 0 ? next - 1 : 0;
      req.term = term;
      req.leader_id = config_.node_id;
      req.prev_log_index = prev;
      req.prev_log_term = prev == 0 ? 0 : log_.At(prev).term;
      req.entries = log_.SliceLimit(next, last, config_.max_entries_per_append);
      req.leader_commit = leader_commit;
      has_entries = !req.entries.empty();
      if (!has_entries && w > 0) {
        break;
      }
    }

    metrics_.append_entries_sent.fetch_add(1, std::memory_order_relaxed);
    metrics_.pipeline_batches.fetch_add(1, std::memory_order_relaxed);
    auto resp = append_fn_(peer, req);

    std::lock_guard<std::mutex> lock(mu_);
    if (resp.term > current_term_) {
      BecomeFollower(resp.term);
      return;
    }
    if (resp.success) {
      metrics_.append_entries_success.fetch_add(1, std::memory_order_relaxed);
      next_index_[peer.node_id] = resp.match_index + 1;
      match_index_[peer.node_id] = resp.match_index;
    } else {
      LogIndex next = resp.conflict_index;
      if (next == 0 && next_index_[peer.node_id] > 1) {
        next = next_index_[peer.node_id] - 1;
      }
      if (resp.conflict_term > 0) {
        while (next > 0) {
          auto e = log_.At(next);
          if (e.term == resp.conflict_term) {
            break;
          }
          --next;
        }
      }
      next_index_[peer.node_id] = next + 1;
      MaybeInstallSnapshotToPeer(peer);
      break;
    }
  }
  AdvanceCommitIndex();
}

void RaftNode::ReplicateToFollowers() {
  std::vector<PeerAddress> peers;
  Term term = 0;
  LogIndex leader_commit = 0;
  {
    std::lock_guard<std::mutex> lock(mu_);
    if (state_ != RaftState::kLeader) {
      return;
    }
    peers = config_.peers;
    term = current_term_;
    leader_commit = commit_index_;
  }

  for (const auto& peer : peers) {
    if (peer.node_id == config_.node_id) {
      continue;
    }
    ReplicatePipeline(peer, term, leader_commit);
  }
}

void RaftNode::AdvanceCommitIndex() {
  std::lock_guard<std::mutex> lock(mu_);
  LogIndex N = log_.LastIndex();
  while (N > commit_index_) {
    int replicas = 1;
    for (const auto& p : config_.peers) {
      if (p.node_id == config_.node_id) {
        continue;
      }
      if (match_index_[p.node_id] >= N) {
        replicas++;
      }
    }
    if (replicas > static_cast<int>(config_.peers.size()) / 2 && log_.At(N).term == current_term_) {
      commit_index_ = N;
      metrics_.log_entries_committed.fetch_add(1, std::memory_order_relaxed);
    } else {
      break;
    }
    --N;
  }
}

void RaftNode::MaybeInstallSnapshotToPeer(const PeerAddress& peer) {
  if (!storage_ || !install_snapshot_fn_) {
    return;
  }
  auto meta = storage_->LatestSnapshotMeta();
  if (!meta) {
    return;
  }
  LogIndex snap_idx = meta->first;
  if (next_index_[peer.node_id] > snap_idx + 1) {
    return;
  }

  InstallSnapshotRequest req;
  req.term = current_term_;
  req.leader_id = config_.node_id;
  req.last_included_index = snap_idx;
  req.last_included_term = meta->second;
  req.data = storage_->LoadSnapshotData();
  if (req.data.empty()) {
    return;
  }

  auto resp = install_snapshot_fn_(peer, req);
  if (resp.term > current_term_) {
    BecomeFollower(resp.term);
    return;
  }
  if (resp.accepted) {
    next_index_[peer.node_id] = snap_idx + 1;
    match_index_[peer.node_id] = snap_idx;
    metrics_.snapshots_installed.fetch_add(1, std::memory_order_relaxed);
  }
}

void RaftNode::ApplyCommitted() {
  std::vector<std::string> commands;
  {
    std::lock_guard<std::mutex> lock(mu_);
    while (last_applied_ < commit_index_) {
      last_applied_++;
      auto entry = log_.At(last_applied_);
      if (!entry.command.empty()) {
        commands.push_back(entry.command);
      }
      snapshot_state_dump_ += entry.command;
      snapshot_state_dump_.push_back('\n');
    }
  }
  for (const auto& cmd : commands) {
    if (apply_cb_) {
      apply_cb_(cmd);
    }
  }
}

}  // namespace dkv
