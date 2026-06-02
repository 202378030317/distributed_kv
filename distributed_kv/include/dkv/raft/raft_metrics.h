#pragma once

#include "dkv/common/types.h"

#include <atomic>
#include <cstdint>

namespace dkv {

// Raft runtime metrics (debug / portfolio demo).
struct RaftMetrics {
  std::atomic<uint64_t> elections_started{0};
  std::atomic<uint64_t> elections_won{0};
  std::atomic<uint64_t> pre_votes_granted{0};
  std::atomic<uint64_t> append_entries_sent{0};
  std::atomic<uint64_t> append_entries_success{0};
  std::atomic<uint64_t> log_entries_committed{0};
  std::atomic<uint64_t> snapshots_installed{0};
  std::atomic<uint64_t> read_index_queries{0};
  std::atomic<uint64_t> pipeline_batches{0};
};

}  // namespace dkv
