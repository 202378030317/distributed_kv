#include "dkv/kv/command.h"

#include <sstream>

namespace dkv {

std::string EncodeCommand(const Command& cmd) {
  // 创建字符串输出流：用于高效拼接字符串
  std::ostringstream oss;
  if (cmd.type == CommandType::kPut) {
    oss << "PUT\t" << cmd.key << "\t" << cmd.value;
  } else {
    oss << "DEL\t" << cmd.key;
  }
  // 返回编码后的字符串：将流转换为 std::string
  return oss.str();
}

std::optional<Command> DecodeCommand(const std::string& encoded) {
  // 创建空的 Command 对象：准备填充数据
  Command cmd;
  
  if (encoded.rfind("PUT\t", 0) == 0) {
    // 设置命令类型为put
    cmd.type = CommandType::kPut;
    // 解析找到第一个和第二个\t
    auto p1 = encoded.find('\t', 4);
    auto p2 = encoded.find('\t', p1 + 1);
    // 如果缺少分隔符，说明格式错误，返回空
    if (p1 == std::string::npos || p2 == std::string::npos) {
      return std::nullopt;
    }
    // 提取键和值
    cmd.key = encoded.substr(p1 + 1, p2 - p1 - 1);
    cmd.value = encoded.substr(p2 + 1);
    return cmd;
  }
  if (encoded.rfind("DEL\t", 0) == 0) {
    cmd.type = CommandType::kDelete;
    cmd.key = encoded.substr(4);
    return cmd;
  }
  return std::nullopt;
}

}  // namespace dkv
