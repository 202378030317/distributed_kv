# RPC / Protobuf 路线图

学习文档要求掌握 **gRPC + Protobuf**。当前主链路使用 **TCP 行协议**（`rpc_codec`），便于 Windows 本机零依赖编译。

## 下一步（作品集 v2）

1. 定义 `kv.proto`：`Put/Get/Delete/RaftAppend/RaftVote`
2. `protoc` 生成 C++ stub
3. CMake `find_package(gRPC)` 替换 `RaftTransport::CallPeer`
4. 保留行协议端口作为 debug 模式

## 当前消息语义（与 proto 一一对应）

| 行协议 OP | 含义 |
|-----------|------|
| PUT | 写 KV |
| GET | 读 KV |
| DEL | 删 KV |
| ROUTE | 查询 shard |
| RAFT_APPEND | Raft 复制 |
| RAFT_VOTE | Raft 投票 |
