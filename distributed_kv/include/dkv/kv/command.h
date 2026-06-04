#pragma once

#include <optional>
#include <string>

namespace dkv {
// 定义 Raft 日志命令类型:写入和删除key，这些命令会被写入 Raft 日志，在所有副本节点间复制
enum class CommandType { kPut, kDelete };
// 定义一个命令的数据结构
struct Command {
  CommandType type{CommandType::kPut};// 默认为put
  std::string key;// 要操作的目标键
  std::string value;// 键对应的值
};
// 序列化和反序列化：命令<-->字节流
std::string EncodeCommand(const Command& cmd);
std::optional<Command> DecodeCommand(const std::string& encoded);

}  // namespace dkv
