#include "dkv/rpc/rpc_server.h"

#include "dkv/rpc/net_util.h"
#include "dkv/rpc/raft_transport.h"
#include "dkv/rpc/rpc_codec.h"

#include <memory>

namespace dkv {

namespace {

uint16_t PortForNode(const ClusterConfig& cfg, bool rpc) {
  for (const auto& p : cfg.peers) {
    if (p.node_id == cfg.node_id) {
      return rpc ? p.rpc_port : p.raft_port;
    }
  }
  return rpc ? 9200 : 9100;
}

}  // namespace

struct RpcServer::Impl {
  ClusterConfig config;
  std::unique_ptr<Cluster> cluster;
  std::unique_ptr<RaftTransport> transport;
};

RpcServer::RpcServer(ClusterConfig config) : impl_(std::make_unique<Impl>()) {
  impl_->config = std::move(config);
}

RpcServer::~RpcServer() { Stop(); }

bool RpcServer::Start() {
  net::Init();
  auto& cfg = impl_->config;

  struct Holder {
    Cluster* cluster{nullptr};
  };
  auto holder = std::make_shared<Holder>();

  impl_->transport = std::make_unique<RaftTransport>(
      cfg.node_id, cfg.peers, PortForNode(cfg, false),
      [holder](ShardId sid) -> RaftNode* {
        if (!holder->cluster) {
          return nullptr;
        }
        return &holder->cluster->Raft(sid);
      });

  impl_->cluster = std::make_unique<Cluster>(cfg, impl_->transport.get());
  holder->cluster = impl_->cluster.get();
  if (!impl_->cluster->Open()) {
    return false;
  }

  impl_->transport->Start();
  impl_->cluster->Start();

  running_ = true;
  auto rpc_port = PortForNode(cfg, true);
  client_listener_ = std::thread([this, rpc_port] {
    int server = net::ListenTcp(rpc_port);
    if (server < 0) {
      return;
    }
    while (running_) {
      int client = net::Accept(server);
      if (client < 0) {
        continue;
      }
      std::thread(&RpcServer::HandleClient, this, client).detach();
    }
    net::Close(server);
  });
  return true;
}

void RpcServer::Stop() {
  running_ = false;
  if (client_listener_.joinable()) {
    client_listener_.join();
  }
  if (impl_->cluster) {
    impl_->cluster->Stop();
  }
  if (impl_->transport) {
    impl_->transport->Stop();
  }
  net::Cleanup();
}

void RpcServer::HandleClient(int sock) {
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
  std::string response;
  if (op == "GET") {
    auto v = impl_->cluster->Get(fields["key"]);
    response = EncodeLine("OK", {{"value", v.value_or("")}});
  } else if (op == "PUT") {
    auto st = impl_->cluster->Put(fields["key"], fields["value"]);
    response = EncodeLine(st.ok ? "OK" : "ERR", {{"msg", st.message}});
  } else if (op == "DEL") {
    auto st = impl_->cluster->Delete(fields["key"]);
    response = EncodeLine(st.ok ? "OK" : "ERR", {{"msg", st.message}});
  } else if (op == "ROUTE") {
    auto sid = impl_->cluster->Route(fields["key"]);
    response = EncodeLine("OK", {{"shard", std::to_string(sid)}});
  } else {
    response = EncodeLine("ERR", {{"msg", "unknown_op"}});
  }
  net::SendAll(sock, response);
  net::Close(sock);
}

}  // namespace dkv
