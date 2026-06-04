#include "dkv/rpc/raft_transport.h"

#include "dkv/raft/raft_node.h"
#include "dkv/rpc/connection_pool.h"
#include "dkv/rpc/net_util.h"
#include "dkv/rpc/rpc_codec.h"

#include <sstream>

namespace dkv {

namespace {

std::string SerializeAppend(ShardId shard, const AppendEntriesRequest& req) {
  Fields f;
  f["shard"] = std::to_string(shard);
  f["term"] = std::to_string(req.term);
  f["leader"] = std::to_string(req.leader_id);
  f["prev_idx"] = std::to_string(req.prev_log_index);
  f["prev_term"] = std::to_string(req.prev_log_term);
  f["commit"] = std::to_string(req.leader_commit);
  std::ostringstream entries;
  for (const auto& e : req.entries) {
    entries << e.index << ":" << e.term << ":" << e.command << ";";
  }
  f["entries"] = entries.str();
  return EncodeLine("RAFT_APPEND", f);
}

std::string SerializePreVote(ShardId shard, const PreVoteRequest& req) {
  Fields f;
  f["shard"] = std::to_string(shard);
  f["term"] = std::to_string(req.term);
  f["candidate"] = std::to_string(req.candidate_id);
  f["last_idx"] = std::to_string(req.last_log_index);
  f["last_term"] = std::to_string(req.last_log_term);
  return EncodeLine("RAFT_PREVOTE", f);
}

PreVoteRequest ParsePreVote(const Fields& f) {
  PreVoteRequest req;
  req.term = std::stoull(f.at("term"));
  req.candidate_id = std::stoull(f.at("candidate"));
  req.last_log_index = std::stoull(f.at("last_idx"));
  req.last_log_term = std::stoull(f.at("last_term"));
  return req;
}

std::string SerializeVote(ShardId shard, const RequestVoteRequest& req) {
  Fields f;
  f["shard"] = std::to_string(shard);
  f["term"] = std::to_string(req.term);
  f["candidate"] = std::to_string(req.candidate_id);
  f["last_idx"] = std::to_string(req.last_log_index);
  f["last_term"] = std::to_string(req.last_log_term);
  return EncodeLine("RAFT_VOTE", f);
}

AppendEntriesRequest ParseAppend(const Fields& f) {
  AppendEntriesRequest req;
  req.term = std::stoull(f.at("term"));
  req.leader_id = std::stoull(f.at("leader"));
  req.prev_log_index = std::stoull(f.at("prev_idx"));
  req.prev_log_term = std::stoull(f.at("prev_term"));
  req.leader_commit = std::stoull(f.at("commit"));
  std::istringstream iss(f.at("entries"));
  std::string item;
  while (std::getline(iss, item, ';')) {
    if (item.empty()) {
      continue;
    }
    auto p1 = item.find(':');
    auto p2 = item.find(':', p1 + 1);
    if (p1 == std::string::npos || p2 == std::string::npos) {
      continue;
    }
    LogEntry e;
    e.index = std::stoull(item.substr(0, p1));
    e.term = std::stoull(item.substr(p1 + 1, p2 - p1 - 1));
    e.command = item.substr(p2 + 1);
    req.entries.push_back(e);
  }
  return req;
}

std::string SerializeInstallSnapshotHeader(ShardId shard, const InstallSnapshotRequest& req) {
  Fields f;
  f["shard"] = std::to_string(shard);
  f["term"] = std::to_string(req.term);
  f["leader"] = std::to_string(req.leader_id);
  f["last_idx"] = std::to_string(req.last_included_index);
  f["last_term"] = std::to_string(req.last_included_term);
  return EncodeLine("RAFT_INSTALL_SNAPSHOT", f);
}

InstallSnapshotRequest ParseInstallSnapshotHeader(const Fields& f) {
  InstallSnapshotRequest req;
  req.term = std::stoull(f.at("term"));
  req.leader_id = std::stoull(f.at("leader"));
  req.last_included_index = std::stoull(f.at("last_idx"));
  req.last_included_term = std::stoull(f.at("last_term"));
  return req;
}

RequestVoteRequest ParseVote(const Fields& f) {
  RequestVoteRequest req;
  req.term = std::stoull(f.at("term"));
  req.candidate_id = std::stoull(f.at("candidate"));
  req.last_log_index = std::stoull(f.at("last_idx"));
  req.last_log_term = std::stoull(f.at("last_term"));
  return req;
}

}  // namespace

RaftTransport::RaftTransport(NodeId node_id, std::vector<PeerAddress> peers, uint16_t listen_port,
                             RaftHandler handler)
    : node_id_(node_id),
      peers_(std::move(peers)),
      listen_port_(listen_port),
      handler_(std::move(handler)) {}

RaftTransport::~RaftTransport() { Stop(); }

void RaftTransport::Start() {
  net::Init();
  if (running_.exchange(true)) {
    return;
  }
  listener_ = std::thread([this] { ListenLoop(); });
}

void RaftTransport::Stop() {
  if (!running_.exchange(false)) {
    return;
  }
  if (listener_.joinable()) {
    listener_.join();
  }
  net::Cleanup();
}

AppendEntriesResponse RaftTransport::SendAppendEntries(const PeerAddress& peer, ShardId shard,
                                                       const AppendEntriesRequest& req) {
  if (peer.node_id == node_id_) {
    AppendEntriesResponse resp;
    if (auto* node = handler_(shard)) {
      resp = node->HandleAppendEntries(req);
    }
    return resp;
  }
  auto line = CallPeer(peer, shard, SerializeAppend(shard, req));
  Fields fields;
  std::string op;
  AppendEntriesResponse resp;
  if (!DecodeLine(line, op, fields)) {
    return resp;
  }
  resp.term = std::stoull(fields["term"]);
  resp.success = fields["success"] == "1";
  resp.match_index = std::stoull(fields.count("match") ? fields.at("match") : "0");
  if (fields.count("conflict")) {
    resp.conflict_index = std::stoull(fields.at("conflict"));
  }
  if (fields.count("conflict_term")) {
    resp.conflict_term = std::stoull(fields.at("conflict_term"));
  }
  return resp;
}

PreVoteResponse RaftTransport::SendPreVote(const PeerAddress& peer, ShardId shard,
                                           const PreVoteRequest& req) {
  if (peer.node_id == node_id_) {
    PreVoteResponse resp;
    if (auto* node = handler_(shard)) {
      resp = node->HandlePreVote(req);
    }
    return resp;
  }
  auto line = CallPeer(peer, shard, SerializePreVote(shard, req));
  Fields fields;
  std::string op;
  PreVoteResponse resp;
  if (!DecodeLine(line, op, fields)) {
    return resp;
  }
  resp.term = std::stoull(fields["term"]);
  resp.pre_vote_granted = fields["pre"] == "1";
  return resp;
}

RequestVoteResponse RaftTransport::SendRequestVote(const PeerAddress& peer, ShardId shard,
                                                   const RequestVoteRequest& req) {
  if (peer.node_id == node_id_) {
    RequestVoteResponse resp;
    if (auto* node = handler_(shard)) {
      resp = node->HandleRequestVote(req);
    }
    return resp;
  }
  auto line = CallPeer(peer, shard, SerializeVote(shard, req));
  Fields fields;
  std::string op;
  RequestVoteResponse resp;
  if (!DecodeLine(line, op, fields)) {
    return resp;
  }
  resp.term = std::stoull(fields["term"]);
  resp.vote_granted = fields["vote"] == "1";
  return resp;
}

void RaftTransport::ListenLoop() {
  int server = net::ListenTcp(listen_port_);
  if (server < 0) {
    return;
  }
  while (running_) {
    int client = net::Accept(server);
    if (client < 0) {
      continue;
    }
    std::thread(&RaftTransport::HandleConnection, this, client).detach();
  }
  net::Close(server);
}

void RaftTransport::HandleConnection(int sock) {
  std::string line;
  if (!net::RecvLine(sock, line)) {
    net::Close(sock);
    return;
  }
  std::string op;
  Fields fields;
  if (!DecodeLine(line, op, fields)) {
    net::Close(sock);
    return;
  }
  ShardId shard = static_cast<ShardId>(std::stoul(fields.at("shard")));
  auto* node = handler_(shard);
  std::string response;
  if (!node) {
    response = EncodeLine("ERR", {{"msg", "no_shard"}});
  } else if (op == "RAFT_APPEND") {
    auto resp = node->HandleAppendEntries(ParseAppend(fields));
    response = EncodeLine("RAFT_APPEND_RESP",
                          {{"term", std::to_string(resp.term)},
                           {"success", resp.success ? "1" : "0"},
                           {"match", std::to_string(resp.match_index)},
                           {"conflict", std::to_string(resp.conflict_index)},
                           {"conflict_term", std::to_string(resp.conflict_term)}});
  } else if (op == "RAFT_PREVOTE") {
    auto resp = node->HandlePreVote(ParsePreVote(fields));
    response = EncodeLine("RAFT_PREVOTE_RESP",
                          {{"term", std::to_string(resp.term)},
                           {"pre", resp.pre_vote_granted ? "1" : "0"}});
  } else if (op == "RAFT_VOTE") {
    auto resp = node->HandleRequestVote(ParseVote(fields));
    response = EncodeLine("RAFT_VOTE_RESP",
                          {{"term", std::to_string(resp.term)},
                           {"vote", resp.vote_granted ? "1" : "0"}});
  } else if (op == "RAFT_INSTALL_SNAPSHOT" && node) {
    auto req = ParseInstallSnapshotHeader(fields);
    uint64_t blob_len = 0;
    if (!net::RecvU64(sock, blob_len) || blob_len > 64 * 1024 * 1024) {
      net::Close(sock);
      return;
    }
    req.data.resize(static_cast<std::size_t>(blob_len));
    if (blob_len > 0 && !net::RecvBytes(sock, req.data.data(), static_cast<std::size_t>(blob_len))) {
      net::Close(sock);
      return;
    }
    auto resp = node->HandleInstallSnapshot(req);
    response = EncodeLine("RAFT_INSTALL_SNAPSHOT_RESP",
                          {{"term", std::to_string(resp.term)},
                           {"accepted", resp.accepted ? "1" : "0"}});
  } else {
    response = EncodeLine("ERR", {{"msg", "unknown"}});
  }
  net::SendAll(sock, response);
  net::Close(sock);
}

std::string RaftTransport::CallPeerWithBlob(const PeerAddress& peer, const std::string& header_line,
                                           const std::string& blob) {
  int sock = pool_.Acquire(peer.host, peer.raft_port);
  if (sock < 0) {
    return {};
  }
  bool ok = net::SendAll(sock, header_line);
  uint64_t len = blob.size();
  if (ok) {
    ok = net::SendU64(sock, len);
  }
  if (ok && len > 0) {
    ok = net::SendBytes(sock, blob.data(), blob.size());
  }
  std::string line;
  if (ok) {
    ok = net::RecvLine(sock, line);
  }
  pool_.Release(peer.host, peer.raft_port, sock, ok);
  return ok ? line : std::string{};
}

std::string RaftTransport::CallPeer(const PeerAddress& peer, ShardId shard, const std::string& payload) {
  (void)shard;
  return CallPeerWithBlob(peer, payload, {});
}

InstallSnapshotResponse RaftTransport::SendInstallSnapshot(const PeerAddress& peer, ShardId shard,
                                                           const InstallSnapshotRequest& req) {
  if (peer.node_id == node_id_) {
    InstallSnapshotResponse resp;
    if (auto* node = handler_(shard)) {
      resp = node->HandleInstallSnapshot(req);
    }
    return resp;
  }
  auto header = SerializeInstallSnapshotHeader(shard, req);
  auto line = CallPeerWithBlob(peer, header, req.data);
  Fields fields;
  std::string op;
  InstallSnapshotResponse resp;
  if (!DecodeLine(line, op, fields)) {
    return resp;
  }
  resp.term = std::stoull(fields.at("term"));
  resp.accepted = fields.at("accepted") == "1";
  return resp;
}

SendAppendEntriesFn MakeAppendSender(RaftTransport* transport, ShardId shard) {
  return [transport, shard](const PeerAddress& peer, const AppendEntriesRequest& req) {
    return transport->SendAppendEntries(peer, shard, req);
  };
}

SendRequestVoteFn MakeVoteSender(RaftTransport* transport, ShardId shard) {
  return [transport, shard](const PeerAddress& peer, const RequestVoteRequest& req) {
    return transport->SendRequestVote(peer, shard, req);
  };
}

SendPreVoteFn MakePreVoteSender(RaftTransport* transport, ShardId shard) {
  return [transport, shard](const PeerAddress& peer, const PreVoteRequest& req) {
    return transport->SendPreVote(peer, shard, req);
  };
}

SendInstallSnapshotFn MakeInstallSnapshotSender(RaftTransport* transport, ShardId shard) {
  return [transport, shard](const PeerAddress& peer, const InstallSnapshotRequest& req) {
    return transport->SendInstallSnapshot(peer, shard, req);
  };
}

}  // namespace dkv
