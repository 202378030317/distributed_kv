# Raft & LSM 增强说明

## Raft 新增能力

| 能力 | 说明 | 入口 |
|------|------|------|
| **Pre-Vote** | 正式选举前先试探，避免分区节点抬高 Term | `BecomeCandidate` → `RunPreVote` |
| **Pipeline** | Leader 对同一 Follower 连续发多批 Append（窗口 `pipeline_window`） | `ReplicatePipeline` |
| **ReadIndex** | Leader 读前确认 `commit_index` 并已 apply | `ReadIndex` / `ShardNode::Get` |
| **conflict_index** | 日志不匹配时快速回退 `next_index` | `AppendEntriesResponse` |
| **批量复制** | 单次 RPC 最多 `max_entries_per_append` 条 | `RaftLog::SliceLimit` |
| **指标** | 选举次数、复制成功、快照安装等 | `RaftMetrics` |

### 配置项（`RaftConfig`）

```cpp
max_entries_per_append = 128;
pipeline_window = 4;
enable_pre_vote = true;
enable_read_index = true;
```

## LSM 新增能力

| 能力 | 说明 | 入口 |
|------|------|------|
| **Leveled Compaction** | 可选策略，降低读放大 | `CompactionStrategy::kLeveled` |
| **Checkpoint** | flush 后记录 sequence + manifest | `CHECKPOINT` 文件 |
| **Block Cache** | 缓存已打开 SST，减少重复读盘 | `BlockCache` |
| **Scan** | 范围扫描（memtable + 各层 SST） | `LsmEngine::Scan` |
| **LsmStats** | put/get/flush/compaction/bloom 过滤统计 | `Stats()` |

### 配置项（`LsmConfig`）

```cpp
compaction = CompactionStrategy::kSizeTiered; // 或 kLeveled
block_cache_capacity = 64;
memtable_flush_threshold = 64;
```

## 读路径（增强后）

```
GET → [Leader] ReadIndex 确认线性一致
    → LRU Cache
    → MVCC / LsmEngine
    → MemTable
    → 各层 SST（BlockCache → Bloom → 数据块）
```

## 写路径（增强后）

```
PUT → Raft Propose → Pipeline 复制 → commit
    → Apply → MVCC(ts) → LSM Put → WAL
    → 达阈值 flush → Checkpoint → Compaction（Size-tiered 或 Leveled）
```
