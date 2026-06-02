#pragma once

#include <optional>
#include <string>
#include <unordered_map>

namespace dkv {

using Fields = std::unordered_map<std::string, std::string>;

std::string EncodeLine(const std::string& op, const Fields& fields);
bool DecodeLine(const std::string& line, std::string& op, Fields& fields);

}  // namespace dkv
