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
  // 创建应用回调：当 Raft 提交日志时，调用 ApplyCommand 应用到状态机，这是 Raft 和状态机的桥梁
  auto apply = [this](const std::string& encoded) { ApplyCommand(encoded); };
  // 创建raft节点
  raft_ = std::make_unique<RaftNode>(std::move(raft_cfg), apply, append_fn, vote_fn,
                                     data_dir_ + "/raft", std::move(pre_vote_fn),
                                     std::move(install_snapshot_fn));
}
// 启动分片：先打开LSM存储引擎，再启动 Raft
void ShardNode::Start() {
  store_.Open();
  raft_->Start();
}
// 停止分片：先停止 Raft（持久化日志），存储会在析构时自动关闭
void ShardNode::Stop() {
  raft_->Stop();
}

Status ShardNode::Put(const std::string& key, const std::string& value) {
  Command cmd;
  // 构造put命令
  cmd.type = CommandType::kPut;
  cmd.key = FullKey(key);// 键：添加分片前缀（如 "s1:user:1001"）
  cmd.value = value;
  LogIndex idx = 0;
  // 将命令编码为字符串，将条目提交到 Raft 日志，等待 Raft 复制到多数节点
  auto st = raft_->Propose(EncodeCommand(cmd), &idx);
  // Raft 提交成功之后WaitApplied：等待状态机应用该日志
  if (st.ok && !raft_->WaitApplied(idx, std::chrono::seconds(5))) {
    return Status::Error("apply timeout");
  }
  // 如果写入成功，从缓存中删除该键（强制下次读从 LSM 获取最新值）
  if (st.ok) {
    cache_.Erase(cmd.key);
  }
  return st;
}
// DELETE 操作的过程与 PUT 类似，只是命令类型为 kDelete，不设置 value 字段，成功后从缓存中删除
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
// 线性一致性读：
// 如果不是 Leader，读操作可能返回过期数据
// 如果是 Leader，执行 ReadIndex 协议，确认当前仍是 Leader
  if (raft_->IsLeader()) {
    raft_->ReadIndex(std::chrono::milliseconds(500));
  }
  // 缓存优先：先查缓存，如果命中，直接返回（微秒级），未命中则继续查磁盘
  auto fk = FullKey(key);
  if (auto cached = cache_.Get(fk)) {
    return cached;
  }
  // 查磁盘并回填缓存：从 MVCC 存储读取，如果找到，放入缓存供下次使用，返回结果（可能有值或空）
  auto v = store_.Get(fk);
  if (v) {
    cache_.Put(fk, *v);
  }
  return v;
}
// 遍历扫描操作：遍历 [start, end) 范围内的键，限制最多返回 limit 条记录，注意：这里没有使用缓存！直接从 LSM 扫描，键也需要添加分片前缀
std::vector<KeyValue> ShardNode::Scan(const std::string& start, const std::string& end,
                                      std::size_t limit) {
  return store_.Engine().Scan(FullKey(start), FullKey(end), limit);
}
// 应用 Raft 命令：这是 Raft 状态机的入口，当日志被提交时，Raft 调用此函数
void ShardNode::ApplyCommand(const std::string& encoded) {
  auto cmd = DecodeCommand(encoded);
  if (!cmd) {
    return;
  }
  // 生成时间戳：每次应用命令时递增作为 MVCC 版本号，用于冲突检测和快照读
  uint64_t ts = ++last_commit_ts_;
// 应用到状态机：
// PUT：写入 LSM + 更新缓存
// DELETE：从 LSM 删除 + 从缓存删除
  if (cmd->type == CommandType::kPut) {
    store_.Put(cmd->key, cmd->value, ts);
    cache_.Put(cmd->key, cmd->value);
  } else {
    store_.Delete(cmd->key, ts);
    cache_.Erase(cmd->key);
  }
}
// 构造完整键名，避免不同分片的键名冲突：
// 格式：s{shard_id}:{user_key}
std::string ShardNode::FullKey(const std::string& user_key) const {
  return "s" + std::to_string(shard_id_) + ":" + user_key;
}

}  // namespace dkv
