#include "dkv/kv/shard_node.h"

#include "dkv/kv/command.h"

#include <chrono>

namespace dkv {

ShardNode::ShardNode(ShardId shard_id, std::string data_dir, RaftConfig raft_cfg,
                     SendAppendEntriesFn append_fn, SendRequestVoteFn vote_fn,
                     std::size_t cache_capacity, SendPreVoteFn pre_vote_fn,
                     SendInstallSnapshotFn install_snapshot_fn)
    : shard_id_(shard_id),
      data_dir_(std::move(data_dir)),
      store_(data_dir_ + "/lsm"),
      cache_(cache_capacity) {
  auto apply = [this](const std::string& encoded) { ApplyCommand(encoded); };
  raft_ = std::make_unique<RaftNode>(std::move(raft_cfg), apply, append_fn, vote_fn,
                                     data_dir_ + "/raft", std::move(pre_vote_fn),
                                     std::move(install_snapshot_fn));
}

void ShardNode::Start() {
  store_.Open();
  raft_->Start();
}

void ShardNode::Stop() {
  raft_->Stop();
}

Status ShardNode::Put(const std::string& key, const std::string& value) {
  Command cmd;
  cmd.type = CommandType::kPut;
  cmd.key = FullKey(key);
  cmd.value = value;
  LogIndex idx = 0;
  auto st = raft_->Propose(EncodeCommand(cmd), &idx);
  if (st.ok && !raft_->WaitApplied(idx, std::chrono::seconds(5))) {
    return Status::Error("apply timeout");
  }
  if (st.ok) {
    cache_.Erase(cmd.key);
  }
  return st;
}

Status ShardNode::Delete(const std::string& key) {
  Command cmd;
  cmd.type = CommandType::kDelete;
  cmd.key = FullKey(key);
  LogIndex idx = 0;
  auto st = raft_->Propose(EncodeCommand(cmd), &idx);
  if (st.ok && !raft_->WaitApplied(idx, std::chrono::seconds(5))) {
    return Status::Error("apply timeout");
  }
  if (st.ok) {
    cache_.Erase(cmd.key);
  }
  return st;
}

std::optional<std::string> ShardNode::Get(const std::string& key) {
  if (raft_->IsLeader()) {
    raft_->ReadIndex(std::chrono::milliseconds(500));
  }
  auto fk = FullKey(key);
  if (auto cached = cache_.Get(fk)) {
    return cached;
  }
  auto v = store_.Get(fk);
  if (v) {
    cache_.Put(fk, *v);
  }
  return v;
}

std::vector<KeyValue> ShardNode::Scan(const std::string& start, const std::string& end,
                                      std::size_t limit) {
  return store_.Engine().Scan(FullKey(start), FullKey(end), limit);
}

void ShardNode::ApplyCommand(const std::string& encoded) {
  auto cmd = DecodeCommand(encoded);
  if (!cmd) {
    return;
  }
  uint64_t ts = ++last_commit_ts_;
  if (cmd->type == CommandType::kPut) {
    store_.Put(cmd->key, cmd->value, ts);
    cache_.Put(cmd->key, cmd->value);
  } else {
    store_.Delete(cmd->key, ts);
    cache_.Erase(cmd->key);
  }
}

std::string ShardNode::FullKey(const std::string& user_key) const {
  return "s" + std::to_string(shard_id_) + ":" + user_key;
}

}  // namespace dkv
