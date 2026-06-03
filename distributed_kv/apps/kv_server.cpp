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
// 解析节点地址(类似 "1:127.0.0.1:9101:9201" 的字符串)
dkv::PeerAddress ParsePeer(const std::string& spec) {
  // 解析字符串的格式为：节点ID:主机地址:Raft端口:RPC端口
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
  dkv::ClusterConfig cfg;        // 创建一个集群配置对象
  cfg.node_id = 1;               // 节点id默认为1
  cfg.shard_count = 8;           // 默认分片数为8
  cfg.data_root = "./data";      // 默认数据存储目录
  // 设置默认配置：3个节点的集群
  std::string peers_csv = "
  1:127.0.0.1:9101:9201,
  2:127.0.0.1:9102:9202,
  3:127.0.0.1:9103:9203";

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
      cfg.use_etcd = true;          // 启用etcd协调
      const char* ep = std::getenv("ETCD_ENDPOINT");// 从环境变量读取etcd
      if (ep) {
        cfg.etcd_endpoint = ep;
      }
    } else if (arg == "--cache" && i + 1 < argc) {
      cfg.cache_capacity = static_cast<std::size_t>(std::stoul(argv[++i]));// 缓存容量
    }
  }
// 将 "1:127.0.0.1:9101:9201,2:127.0.0.1:9102:9202,3:127.0.0.1:9103:9203" 分割,逐个解析并添加到 cfg.peers 向量
  std::istringstream pss(peers_csv);
  std::string item;
  while (std::getline(pss, item, ',')) {
    if (!item.empty()) {
      cfg.peers.push_back(ParsePeer(item));
    }
  }
// 打印启动信息
  std::cout << "Starting dkv_server node=" << cfg.node_id << " shards=" << cfg.shard_count
            << " data=" << cfg.data_root << std::endl;

  dkv::RpcServer server(cfg);// 使用配置创建 RPC 服务器实例
  if (!server.Start()) {// 使用start启动
    std::cerr << "Failed to start server" << std::endl;
    return 1;
  }
// 无限循环，每秒醒来一次，防止 main 函数退出导致服务器关闭
  while (true) {
    std::this_thread::sleep_for(std::chrono::seconds(1));
  }
  return 0;
}
