# DKV — 分布式 KV 存储
C++17 分布式键值系统：  
Raft 共识 + LSM 存储 + 一致性哈希 + etcd 元数据 + LRU 读缓存 + MVCC。

详细答辩说明、文档知识点对照、简历写法见：  
[docs/PROJECT_PORTFOLIO.md](docs/PROJECT_PORTFOLIO.md)

## 模块一览

| 模块 | 目录 |
|------|------|
| LRU 读缓存 | `include/dkv/cache/` |
| LSM（WAL/MemTable/SST/Bloom/Manifest/Compaction） | `include/dkv/lsm/` |
| MVCC | `include/dkv/storage/` |
| Raft（持久化、快照） | `include/dkv/raft/` |
| 一致性哈希 | `include/dkv/shard/` |
| etcd 元数据 | `include/dkv/meta/` |
| KV 集群 | `include/dkv/kv/` |
| RPC + 连接池 | `include/dkv/rpc/` |

## 构建

```powershell
cd distributed_kv
cmake -B build -G "MinGW Makefiles" -DDKV_USE_ETCD=OFF
cmake --build build
ctest --test-dir build   # 若启用测试
```

产物：

- `dkv_server` — 节点服务
- `dkv_client` — 命令行客户端
- `dkv_test` — 单元测试
- `dkv_bench` — LSM 压测

## 一键三节点

```powershell
.\scripts\run_cluster.ps1
.\build\dkv_client.exe --port 9201 put hello world
.\build\dkv_client.exe --port 9201 get hello
```

## 架构解析

- 架构图 + 文档对照：`docs/PROJECT_PORTFOLIO.md`
- 模块说明：`docs/ARCHITECTURE.md`
- gRPC 演进计划：`proto/README.md`

kv_client.cpp
与 DKV 服务器进行 RPC 通信的客户端工具
主要功能
发送操作请求：支持 PUT、GET、DEL、ROUTE 四种操作
命令行交互：提供友好的命令行接口
协议编解码：使用 EncodeLine/DecodeLine 进行通信
工作流程:
用户命令 → 参数解析 → 编码请求 → 网络发送 → 接收响应 → 解码响应 → 显示结果

kv_server.cpp
启动一个 DKV 集群节点，提供键值存储服务
主要功能
集群管理：维护多个节点的集群配置
数据分片：支持数据分片存储
RPC 服务：监听并处理客户端请求
Raft 共识：通过 Raft 协议保证一致性
服务发现：可选 etcd 支持
工作流程:
启动配置 → 解析参数 → 构建集群 → 启动 RPC 服务 → 持续运行
