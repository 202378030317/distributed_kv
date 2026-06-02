#include "dkv/raft/raft_storage.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace dkv {

RaftStorage::RaftStorage(std::string path_prefix) : path_prefix_(std::move(path_prefix)) {}

bool RaftStorage::Open() {
  std::filesystem::create_directories(path_prefix_);
  return true;
}

std::string RaftStorage::StatePath() const { return path_prefix_ + "/raft_state.txt"; }
std::string RaftStorage::LogPath() const { return path_prefix_ + "/raft_log.txt"; }
std::string RaftStorage::SnapshotMetaPath() const { return path_prefix_ + "/snapshot.meta"; }
std::string RaftStorage::SnapshotDataPath() const { return path_prefix_ + "/snapshot.dat"; }

PersistedState RaftStorage::LoadState() const {
  PersistedState st;
  std::ifstream in(StatePath());
  if (!in) {
    return st;
  }
  in >> st.current_term >> st.voted_for;
  return st;
}

void RaftStorage::SaveState(Term term, NodeId voted_for) {
  std::ofstream out(StatePath(), std::ios::trunc);
  out << term << " " << voted_for << "\n";
}

void RaftStorage::AppendEntries(const std::vector<LogEntry>& entries) {
  std::ofstream out(LogPath(), std::ios::app);
  for (const auto& e : entries) {
    out << e.index << "|" << e.term << "|" << e.command << "\n";
  }
}

std::vector<LogEntry> RaftStorage::LoadLog() const {
  std::vector<LogEntry> entries;
  std::ifstream in(LogPath());
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty()) {
      continue;
    }
    LogEntry e;
    auto p1 = line.find('|');
    auto p2 = line.find('|', p1 + 1);
    if (p1 == std::string::npos || p2 == std::string::npos) {
      continue;
    }
    e.index = std::stoull(line.substr(0, p1));
    e.term = std::stoull(line.substr(p1 + 1, p2 - p1 - 1));
    e.command = line.substr(p2 + 1);
    entries.push_back(e);
  }
  return entries;
}

void RaftStorage::TruncateLogFrom(LogIndex index) {
  auto entries = LoadLog();
  std::ofstream out(LogPath(), std::ios::trunc);
  for (const auto& e : entries) {
    if (e.index < index) {
      out << e.index << "|" << e.term << "|" << e.command << "\n";
    }
  }
}

void RaftStorage::SaveSnapshot(LogIndex last_index, Term last_term, const std::string& data) {
  std::ofstream meta(SnapshotMetaPath(), std::ios::trunc);
  meta << last_index << " " << last_term << "\n";
  std::ofstream dat(SnapshotDataPath(), std::ios::trunc | std::ios::binary);
  dat.write(data.data(), static_cast<std::streamsize>(data.size()));
  TruncateLogFrom(last_index);
}

std::optional<std::pair<LogIndex, Term>> RaftStorage::LatestSnapshotMeta() const {
  std::ifstream meta(SnapshotMetaPath());
  if (!meta) {
    return std::nullopt;
  }
  LogIndex idx = 0;
  Term term = 0;
  meta >> idx >> term;
  return std::make_pair(idx, term);
}

std::string RaftStorage::LoadSnapshotData() const {
  std::ifstream dat(SnapshotDataPath(), std::ios::binary);
  if (!dat) {
    return {};
  }
  return {std::istreambuf_iterator<char>(dat), std::istreambuf_iterator<char>()};
}

}  // namespace dkv
