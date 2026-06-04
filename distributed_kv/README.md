# DKV — 分布式 KV 存储（作品集完整版）

基于你的 **《KV存储.docx》** 大纲实现的 C++17 分布式键值系统：  
**Raft 共识 + LSM 存储 + 一致性哈希 + etcd 元数据 + LRU 读缓存 + MVCC**。

详细答辩说明、文档知识点对照、简历写法见：  
**[docs/PROJECT_PORTFOLIO.md](docs/PROJECT_PORTFOLIO.md)**

**完整实现说明（非简化版）**：  
**[docs/FULL_IMPLEMENTATION.md](docs/FULL_IMPLEMENTATION.md)**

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

## 答辩材料

- 架构图 + 文档对照：`docs/PROJECT_PORTFOLIO.md`
- 模块说明：`docs/ARCHITECTURE.md`
- gRPC 演进计划：`proto/README.md`
