#pragma once

#include "dkv/raft/raft_types.h"

#include <mutex>
#include <vector>

namespace dkv {

class RaftLog {
 public:
// 获取最后一条日志的索引（0 表示空日志）
  LogIndex LastIndex() const;
// 获取最后一条日志的任期
  Term LastTerm() const;
// 按索引访问日志
  LogEntry At(LogIndex index) const;
// 在日志末尾添加新条目
  void Append(const std::vector<LogEntry>& entries);
// 删除从 index 开始的所有日志（包括 index），用于日志一致性恢复
  bool TruncateFrom(LogIndex index);
// 获取日志：返回所有匹配的条目
  std::vector<LogEntry> Slice(LogIndex from, LogIndex to) const;
// 获取日志：返回匹配的最大条目数
  std::vector<LogEntry> SliceLimit(LogIndex from, LogIndex to, std::size_t max_entries) const;
  std::size_t Size() const;

 private:
  mutable std::mutex mu_;
  std::vector<LogEntry> entries_;// 日志存储，索引 0 是虚拟日志
};
}
