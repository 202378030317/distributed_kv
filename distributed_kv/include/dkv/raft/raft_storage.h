#pragma once

#include "dkv/raft/raft_types.h"

#include <optional>
#include <string>

namespace dkv {

struct PersistedState {
  Term current_term{0};
  NodeId voted_for{0};
};

// Durable Raft state + log (doc: 日志压缩/快照 基础).
class RaftStorage {
 public:
  explicit RaftStorage(std::string path_prefix);

  bool Open();
  PersistedState LoadState() const;
  void SaveState(Term term, NodeId voted_for);

  void AppendEntries(const std::vector<LogEntry>& entries);
  std::vector<LogEntry> LoadLog() const;
  void TruncateLogFrom(LogIndex index);
  void SaveSnapshot(LogIndex last_index, Term last_term, const std::string& data);
  std::optional<std::pair<LogIndex, Term>> LatestSnapshotMeta() const;
  std::string LoadSnapshotData() const;

 private:
  std::string path_prefix_;
  std::string StatePath() const;
  std::string LogPath() const;
  std::string SnapshotMetaPath() const;
  std::string SnapshotDataPath() const;
};

}  // namespace dkv
