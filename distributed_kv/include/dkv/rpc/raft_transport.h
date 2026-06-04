#pragma once

#include "dkv/common/types.h"
#include "dkv/raft/raft_snapshot.h"
#include "dkv/raft/raft_types.h"

#include <atomic>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace dkv {

class RaftNode;

// TCP transport for Raft RPC between peers.
class RaftTransport {
 public:
  using RaftHandler = std::function<RaftNode*(ShardId)>;

  RaftTransport(NodeId node_id, std::vector<PeerAddress> peers, uint16_t listen_port,
                RaftHandler handler);
  ~RaftTransport();

  void Start();
  void Stop();

  AppendEntriesResponse SendAppendEntries(const PeerAddress& peer, ShardId shard,
                                          const AppendEntriesRequest& req);
  RequestVoteResponse SendRequestVote(const PeerAddress& peer, ShardId shard,
                                      const RequestVoteRequest& req);
  PreVoteResponse SendPreVote(const PeerAddress& peer, ShardId shard, const PreVoteRequest& req);
  InstallSnapshotResponse SendInstallSnapshot(const PeerAddress& peer, ShardId shard,
                                            const InstallSnapshotRequest& req);

 private:
  void ListenLoop();
  void HandleConnection(int sock);
  std::string CallPeer(const PeerAddress& peer, ShardId shard, const std::string& payload);
  std::string CallPeerWithBlob(const PeerAddress& peer, const std::string& header_line,
                               const std::string& blob);

  NodeId node_id_;
  std::vector<PeerAddress> peers_;
  uint16_t listen_port_;
  RaftHandler handler_;

  std::atomic<bool> running_{false};
  std::thread listener_;
  ConnectionPool pool_;
};

SendAppendEntriesFn MakeAppendSender(RaftTransport* transport, ShardId shard);
SendRequestVoteFn MakeVoteSender(RaftTransport* transport, ShardId shard);
SendPreVoteFn MakePreVoteSender(RaftTransport* transport, ShardId shard);
SendInstallSnapshotFn MakeInstallSnapshotSender(RaftTransport* transport, ShardId shard);

}  // namespace dkv
