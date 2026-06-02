#include "dkv/kv/cluster.h"
#include "dkv/rpc/rpc_server.h"

#include <chrono>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

dkv::PeerAddress ParsePeer(const std::string& spec) {
  // id:host:raft:rpc
  dkv::PeerAddress p;
  std::istringstream iss(spec);
  std::string part;
  std::vector<std::string> parts;
  while (std::getline(iss, part, ':')) {
    parts.push_back(part);
  }
  if (parts.size() >= 4) {
    p.node_id = std::stoull(parts[0]);
    p.host = parts[1];
    p.raft_port = static_cast<uint16_t>(std::stoul(parts[2]));
    p.rpc_port = static_cast<uint16_t>(std::stoul(parts[3]));
  }
  return p;
}

}  // namespace

int main(int argc, char** argv) {
  dkv::ClusterConfig cfg;
  cfg.node_id = 1;
  cfg.shard_count = 8;
  cfg.data_root = "./data";
  std::string peers_csv = "1:127.0.0.1:9101:9201,2:127.0.0.1:9102:9202,3:127.0.0.1:9103:9203";

  for (int i = 1; i < argc; ++i) {
    std::string arg = argv[i];
    if (arg == "--node-id" && i + 1 < argc) {
      cfg.node_id = std::stoull(argv[++i]);
    } else if (arg == "--data" && i + 1 < argc) {
      cfg.data_root = argv[++i];
    } else if (arg == "--peers" && i + 1 < argc) {
      peers_csv = argv[++i];
    } else if (arg == "--shards" && i + 1 < argc) {
      cfg.shard_count = static_cast<std::size_t>(std::stoul(argv[++i]));
    } else if (arg == "--etcd") {
      cfg.use_etcd = true;
      const char* ep = std::getenv("ETCD_ENDPOINT");
      if (ep) {
        cfg.etcd_endpoint = ep;
      }
    } else if (arg == "--cache" && i + 1 < argc) {
      cfg.cache_capacity = static_cast<std::size_t>(std::stoul(argv[++i]));
    }
  }

  std::istringstream pss(peers_csv);
  std::string item;
  while (std::getline(pss, item, ',')) {
    if (!item.empty()) {
      cfg.peers.push_back(ParsePeer(item));
    }
  }

  std::cout << "Starting dkv_server node=" << cfg.node_id << " shards=" << cfg.shard_count
            << " data=" << cfg.data_root << std::endl;

  dkv::RpcServer server(cfg);
  if (!server.Start()) {
    std::cerr << "Failed to start server" << std::endl;
    return 1;
  }

  while (true) {
    std::this_thread::sleep_for(std::chrono::seconds(1));
  }
  return 0;
}
