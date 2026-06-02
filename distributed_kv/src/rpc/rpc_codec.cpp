#include "dkv/rpc/rpc_codec.h"

#include <sstream>

namespace dkv {

std::string EncodeLine(const std::string& op, const Fields& fields) {
  std::ostringstream oss;
  oss << op;
  for (const auto& [k, v] : fields) {
    oss << "\t" << k << "=" << v;
  }
  oss << "\n";
  return oss.str();
}

bool DecodeLine(const std::string& line, std::string& op, Fields& fields) {
  if (line.empty()) {
    return false;
  }
  fields.clear();
  std::istringstream iss(line);
  iss >> op;
  std::string token;
  while (iss >> token) {
    auto eq = token.find('=');
    if (eq == std::string::npos) {
      continue;
    }
    fields[token.substr(0, eq)] = token.substr(eq + 1);
  }
  return !op.empty();
}

}  // namespace dkv
