#pragma once

#include <optional>
#include <string>

namespace dkv {

enum class CommandType { kPut, kDelete };

struct Command {
  CommandType type{CommandType::kPut};
  std::string key;
  std::string value;
};

std::string EncodeCommand(const Command& cmd);
std::optional<Command> DecodeCommand(const std::string& encoded);

}  // namespace dkv
