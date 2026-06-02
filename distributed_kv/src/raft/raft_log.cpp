#include "dkv/raft/raft_log.h"

#include <cstddef>

namespace dkv {

LogIndex RaftLog::LastIndex() const {
  std::lock_guard<std::mutex> lock(mu_);
  return entries_.empty() ? 0 : entries_.back().index;
}

Term RaftLog::LastTerm() const {
  std::lock_guard<std::mutex> lock(mu_);
  return entries_.empty() ? 0 : entries_.back().term;
}

LogEntry RaftLog::At(LogIndex index) const {
  std::lock_guard<std::mutex> lock(mu_);
  if (index == 0 || index > entries_.size()) {
    return {};
  }
  return entries_[static_cast<std::size_t>(index - 1)];
}

void RaftLog::Append(const std::vector<LogEntry>& entries) {
  std::lock_guard<std::mutex> lock(mu_);
  for (const auto& e : entries) {
    entries_.push_back(e);
  }
}

bool RaftLog::TruncateFrom(LogIndex index) {
  std::lock_guard<std::mutex> lock(mu_);
  if (index == 0) {
    entries_.clear();
    return true;
  }
  if (index > entries_.size()) {
    return false;
  }
  entries_.resize(static_cast<std::size_t>(index - 1));
  return true;
}

std::vector<LogEntry> RaftLog::Slice(LogIndex from, LogIndex to) const {
  return SliceLimit(from, to, SIZE_MAX);
}

std::vector<LogEntry> RaftLog::SliceLimit(LogIndex from, LogIndex to,
                                          std::size_t max_entries) const {
  std::lock_guard<std::mutex> lock(mu_);
  std::vector<LogEntry> out;
  if (from == 0) {
    from = 1;
  }
  for (LogIndex i = from; i <= to && i <= entries_.size(); ++i) {
    out.push_back(entries_[static_cast<std::size_t>(i - 1)]);
    if (out.size() >= max_entries) {
      break;
    }
  }
  return out;
}

std::size_t RaftLog::Size() const {
  std::lock_guard<std::mutex> lock(mu_);
  return entries_.size();
}

}  // namespace dkv
