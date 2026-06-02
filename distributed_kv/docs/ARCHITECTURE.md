# Architecture

## Module map

| Module | Path | Role |
|--------|------|------|
| LRU Cache | `include/dkv/cache/` | Read-through cache on GET |
| LSM Tree | `include/dkv/lsm/` | WAL + memtable + leveled SSTables |
| Raft | `include/dkv/raft/` | Leader election, log replication, apply |
| Consistent Hash | `include/dkv/shard/` | Key -> shard_id routing |
| etcd Meta | `include/dkv/meta/` | Shard topology in etcd (or memory) |
| KV | `include/dkv/kv/` | ShardNode, Cluster coordinator |
| RPC | `include/dkv/rpc/` | TCP client API + Raft peer transport |

## Write path

```
Client PUT -> RpcServer -> Cluster::Put
  -> ConsistentHash::Locate(key) -> ShardNode
  -> RaftNode::Propose(encoded command) -> replicate
  -> Apply -> LsmEngine::Put + LruCache::Put
```

## Read path

```
Client GET -> ShardNode::Get
  -> LruCache::Get (hit return)
  -> LsmEngine::Get (memtable -> L0..Ln SSTables)
  -> populate LRU
```

## Metadata (etcd)

Keys under `/dkv/meta/shard/{id}` store leader hints and replica sets.
`Cluster::PublishMetadata()` updates on startup.
