# 完整实现说明（非简化版）

本项目已移除「演示级简化」路径，下列模块均为**完整逻辑实现**：

## LSM Tree

| 组件 | 完整行为 |
|------|----------|
| **WAL** | 记录格式：`magic + op + key + value + CRC32`，Replay 校验 CRC |
| **SSTable v2** | 数据块 + **索引块（key + offset）** + Bloom；`Get` 用**二分查找**，不整表加载到内存 |
| **SST Iterator** | 按索引顺序遍历，支持 tombstone |
| **BlockCache** | 缓存 `shared_ptr<SsTable>`（仅索引+Bloom+文件句柄在内存） |
| **MergeIterator** | **K 路归并堆**，多 SST + MemTable 合并，tombstone 语义正确 |
| **Compaction** | 通过 MergeIterator 合并输入 SST，非 `Load` 全量进内存 |
| **Checkpoint** | 记录 sequence + manifest 路径 |
| **Scan** | 走 MergeIterator 全层合并 |

## Raft

| 组件 | 完整行为 |
|------|----------|
| **Pre-Vote** | 正式选举前独立轮次 |
| **Pipeline** | `pipeline_window` 连续 Append |
| **ReadIndex** | Leader 读前确认 commit 并已 apply |
| **conflict_index + conflict_term** | 按 Raft 论文回退 `nextIndex` |
| **持久化** | `RaftStorage` 状态 + 日志 + 快照文件 |
| **快照** | 阈值触发截断 + `InstallSnapshot` 处理 |
| **InstallSnapshot RPC** | `RAFT_INSTALL_SNAPSHOT` 行头 + **二进制 blob**（`u64 len` + data）跨节点传输 |

## MVCC

- 每 key 维护 **version_chain**（多时间戳 + 删除标记）
- `Get(read_ts)` 选择 `<= read_ts` 的最新可见版本
- `ScanVersions` 返回完整版本链
- `CompactVersions` 删除过期版本的 LSM 键

## etcd

- v3 API：**key/value Base64 编码**
- Range 响应：**Base64 解码** + JSON 解析
- `ListPrefix` 使用正确的 `range_end`

## 仍未引入（避免误称「完整生产」）

- RocksDB 级 Block 压缩、TableCache、并发 Compaction 线程池
- gRPC/Protobuf（见 `proto/README.md`）
- 跨节点自动 shard 迁移

以上属于**架构扩展**，不是当前模块的「简化偷懒」。
