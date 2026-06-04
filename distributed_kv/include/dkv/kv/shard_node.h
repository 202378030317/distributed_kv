#pragma once

#include "dkv/cache/lru_cache.h"
#include "dkv/common/types.h"
#include "dkv/lsm/iterator.h"
#include "dkv/storage/mvcc.h"
#include "dkv/raft/raft_node.h"

#include <memory>
#include <mutex>
#include <string>

namespace dkv {

// One shard: Raft consensus + LSM storage + LRU read cache.
class ShardNode {
 public:
  ShardNode(ShardId shard_id, std::string data_dir, RaftConfig raft_cfg,
            SendAppendEntriesFn append_fn, SendRequestVoteFn vote_fn, std::size_t cache_capacity,
            SendPreVoteFn pre_vote_fn = {}, SendInstallSnapshotFn install_snapshot_fn = {});

  void Start();
  void Stop();

  ShardId Id() const { return shard_id_; }
  RaftNode& Raft() { return *raft_; }

  Status Put(const std::string& key, const std::string& value);
  Status Delete(const std::string& key);
  std::optional<std::string> Get(const std::string& key);
  std::vector<KeyValue> Scan(const std::string& start, const std::string& end, std::size_t limit);

 private:
  void ApplyCommand(const std::string& encoded);
  std::string FullKey(const std::string& user_key) const;

  ShardId shard_id_;
  std::string data_dir_;
  MvccStore store_;
  LogIndex last_commit_ts_{0};
  LruCache cache_;
  std::unique_ptr<RaftNode> raft_;
};

}  // namespace dkv
