#pragma once

#include "dkv/raft/raft_types.h"

#include <mutex>
#include <vector>

namespace dkv {

class RaftLog {
 public:
  LogIndex LastIndex() const;
  Term LastTerm() const;
  LogEntry At(LogIndex index) const;
  void Append(const std::vector<LogEntry>& entries);
  bool TruncateFrom(LogIndex index);
  std::vector<LogEntry> Slice(LogIndex from, LogIndex to) const;
  std::vector<LogEntry> SliceLimit(LogIndex from, LogIndex to, std::size_t max_entries) const;
  std::size_t Size() const;

 private:
  mutable std::mutex mu_;
  std::vector<LogEntry> entries_;
};

}  // namespace dkv
