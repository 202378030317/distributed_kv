#pragma once

#include <fstream>
#include <functional>
#include <mutex>
#include <string>

namespace dkv {

enum class WalOp : uint8_t { kPut = 1, kDelete = 2 };

// Append-only write-ahead log for durability.
class Wal {
 public:
  explicit Wal(std::string path);
  ~Wal();

  bool Open();
  void Append(WalOp op, const std::string& key, const std::string& value = "");
  void Replay(const std::function<void(WalOp, const std::string&, const std::string&)>& apply);
  void Clear();

 private:
  std::string path_;
  std::mutex mu_;
  std::fstream file_;
};

}  // namespace dkv
