#include "dkv/kv/command.h"

#include <sstream>

namespace dkv {

std::string EncodeCommand(const Command& cmd) {
  std::ostringstream oss;
  if (cmd.type == CommandType::kPut) {
    oss << "PUT\t" << cmd.key << "\t" << cmd.value;
  } else {
    oss << "DEL\t" << cmd.key;
  }
  return oss.str();
}

std::optional<Command> DecodeCommand(const std::string& encoded) {
  Command cmd;
  if (encoded.rfind("PUT\t", 0) == 0) {
    cmd.type = CommandType::kPut;
    auto p1 = encoded.find('\t', 4);
    auto p2 = encoded.find('\t', p1 + 1);
    if (p1 == std::string::npos || p2 == std::string::npos) {
      return std::nullopt;
    }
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
