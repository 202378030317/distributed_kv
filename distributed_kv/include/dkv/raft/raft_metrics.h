#pragma once

#include "dkv/common/types.h"

#include <atomic>
#include <cstdint>

namespace dkv { 
  // 定义了 Raft 算法的运行时监控指标，用于观察和调试 Raft 集群的运行状态
  struct RaftMetrics {
  // 节点主动发起选举的次数
    std::atomic<uint64_t> elections_started{0};
  // 节点赢得选举成为 Leader 的次数
    std::atomic<uint64_t> elections_won{0};
  // PreVote 阶段获得其他节点同意的次数
    std::atomic<uint64_t> pre_votes_granted{0};
  // Leader 发送 AppendEntries RPC 的总次数
    std::atomic<uint64_t> append_entries_sent{0};
  // Follower 成功响应的次数
    std::atomic<uint64_t> append_entries_success{0};
  // 累计提交的日志条数（不断累加，不会减少）
    std::atomic<uint64_t> log_entries_committed{0};
  // 节点安装快照的次数
    std::atomic<uint64_t> snapshots_installed{0};
  // 执行 ReadIndex 线性一致性读的次数
    std::atomic<uint64_t> read_index_queries{0};
  // 使用 Pipeline 优化发送日志的批次数
    std::atomic<uint64_t> pipeline_batches{0};
  };
}
