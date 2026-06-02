# DKV 分布式 KV 存储 — 作品集项目说明

> 对应学习文档：`KV存储.docx`（C++ / 分布式 KV / Raft / LSM / etcd）

## 1. 项目定位

**DKV（Distributed KV）** 是一套可编译、可演示、可写进简历的 C++17 分布式键值存储系统。  
在「教学骨架」基础上，已按你的文档 checklist **补齐必须实现项**，形成完整作品集产出。

| 维度 | 说明 |
|------|------|
| 语言 | C++17 |
| 构建 | CMake |
| 规模 | 3000+ 行核心 C++（含测试/压测） |
| 定位 | 面试作品集 + 源码阅读，非 TiKV 生产替代 |

## 2. 与《KV存储.docx》知识点对照表

| 文档章节 | 要求 | 本项目实现 | 代码位置 |
|----------|------|------------|----------|
| LSM MemTable | 必须 | ✅ | `lsm/memtable.*` |
| SSTable | 必须 | ✅ 数据块+索引块+Bloom块 | `lsm/sstable.*` |
| Bloom Filter | 必须 | ✅ | `lsm/bloom_filter.*` |
| WAL | 必须 | ✅ | `lsm/wal.*` |
| Manifest | 理解/实现 | ✅ | `lsm/manifest.*` |
| Size-tiered Compaction | 必须 | ✅ | `lsm/compaction.*` + `lsm_engine` |
| LRU Cache | 必须 | ✅ | `cache/lru_cache.*` |
| Raft 选举/复制 | 必须 | ✅ | `raft/raft_node.*` |
| Term / 心跳 | 必须 | ✅ AppendEntries 空包作心跳 | `raft_node.cpp` |
| RequestVote / AppendEntries | 必须 | ✅ | `raft_types.h` + transport |
| 日志持久化 | 必须 | ✅ | `raft/raft_storage.*` |
| 快照/日志压缩 | 必须 | ✅ | `raft_snapshot.*` + storage |
| Pre-Vote | 理解 | ✅ | `HandlePreVote` + `RAFT_PREVOTE` RPC |
| Pipeline 复制 | 理解 | ✅ | `pipeline_window` + `ReplicatePipeline` |
| ReadIndex 一致读 | 理解 | ✅ | `RaftNode::ReadIndex` |
| Raft 指标 | — | ✅ | `raft/raft_metrics.h` |
| conflict_index 快回退 | — | ✅ | `AppendEntriesResponse` |
| Leveled Compaction | 理解 | ✅ | `lsm/leveled_compaction.*` |
| Checkpoint | 实现 | ✅ | `lsm/checkpoint.*` |
| Block Cache | — | ✅ | `lsm/block_cache.*` |
| Scan / MergeIterator | — | ✅ | `lsm/iterator.*` + `LsmEngine::Scan` |
| LsmStats | — | ✅ | `lsm/lsm_stats.h` |
| 一致性哈希 | 必须理解 | ✅ 虚拟节点 | `shard/consistent_hash.*` |
| MVCC | 必须理解 | ✅ 多版本时间戳 | `storage/mvcc.*` |
| etcd 元数据 | 项目要求 | ✅ HTTP / 内存双后端 | `meta/*` |
| 连接复用 | 实现 | ✅ | `rpc/connection_pool.*` |
| gRPC/Protobuf | 文档要求会用 | 📋 见 `proto/README.md` 路线图 | 当前为可扩展 RPC 行协议 |

## 3. 系统架构（面试可画）

```
                    ┌─────────────┐
                    │ dkv_client  │
                    └──────┬──────┘
                           │ TCP RPC
                    ┌──────▼──────┐
                    │  RpcServer  │
                    └──────┬──────┘
                           │
         ┌─────────────────┼─────────────────┐
         ▼                 ▼                 ▼
  ConsistentHash      MetaStore(etcd)    ShardNode×N
         │                                    │
         │                         ┌──────────┴──────────┐
         │                         ▼                     ▼
         │                    RaftNode              LruCache
         │                  (持久化+快照)                │
         │                         │ apply              │ read
         │                         ▼                     ▼
         │                    MvccStore ─────────────► LsmEngine
         │                         │              WAL+MemTable+SST
         └─────────────────────────┴──────────────────────────
```

## 4. 核心亮点（简历 bullet）

- 自研 **Raft**（选举、日志复制、持久化、InstallSnapshot、commit 等待）
- 自研 **LSM**：WAL、MemTable、带 **Bloom** 的 SSTable、**Manifest**、**Size-tiered** Compaction
- **MVCC** 时间戳版本 + **LRU** 读缓存
- **一致性哈希** 分片 + **etcd** 元数据（可选）
- **连接池** 复用 Raft TCP
- 单元测试 `dkv_test` + 压测 `dkv_bench`

## 5. 如何运行

见根目录 `README.md` 与 `scripts/run_cluster.ps1`。

## 6. 与生产系统的差距（面试诚实回答）

- 未使用 RocksDB / 未接入完整 gRPC（见 proto 路线图）
- 未实现 Percolator 分布式事务、ReadIndex 线性一致读
- 分片未做跨节点自动迁移
- MVCC GC、Leveled Compaction 为简化版

**结论**：适合作为「我实现过完整分布式 KV 链路」的作品集；上线需继续迭代或贡献开源。
