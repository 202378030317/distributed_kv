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
    NodeId node_id{0};                                    // 本节点 ID
    std::vector<PeerAddress> peers;                       // 集群所有节点
    std::chrono::milliseconds election_timeout_min{150};  // 选举超时最小值 150ms
    std::chrono::milliseconds election_timeout_max{300};  // 选举超时最大值 300ms
    std::chrono::milliseconds heartbeat_interval{50};     // 心跳间隔 50ms
    std::size_t max_entries_per_append{128};              // 每次 AppendEntries 最大条目数
    std::size_t pipeline_window{4};                       // Pipeline 并发数
    bool enable_pre_vote{true};                           // 启用预投票
    bool enable_read_index{true};                         // 启用 ReadIndex 线性读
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
  // 启动Reft节点开始选举
    void Start();
  // 停止Reft节点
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
    RaftState state_{RaftState::kFollower};// 当前状态
  
    Term current_term_{0};// 当前任期
    NodeId voted_for_{0};// 当前任期投票给谁
    NodeId leader_id_{0};// 已知的 Leader ID
    RaftLog log_;// 日志条目
    LogIndex commit_index_{0};// 已提交的日志索引
    LogIndex last_applied_{0};// 最后应用到状态机的索引
    std::map<NodeId, LogIndex> next_index_;// 每个 follower 的下一条日志索引
    std::map<NodeId, LogIndex> match_index_;// 每个 follower 已复制的最高索引
  
    std::atomic<bool> running_{false};// 是否运行中
    std::thread worker_;// 工作线程
    std::chrono::steady_clock::time_point last_heartbeat_;// 最后心跳时间
    std::chrono::steady_clock::time_point election_deadline_;// 选举超时时间
  
    std::unique_ptr<RaftStorage> storage_;// 持久化存储
    std::string snapshot_state_dump_;// 快照数据
    std::size_t snapshot_threshold_{256};// 快照阈值（日志条数）
    RaftMetrics metrics_;
    LogIndex read_index_pending_{0};// 待处理的 ReadIndex
    std::map<NodeId, int> inflight_appends_;// 正在进行的 AppendEntries 数
  };
}
