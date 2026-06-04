#pragma once

#include <fstream>
#include <functional>
#include <mutex>
#include <string>

namespace dkv {

enum class WalOp : uint8_t { kPut = 1, kDelete = 2 };

// WAL record: [magic|op|klen|key|vlen|value|crc32]
class Wal {
 public:
  explicit Wal(std::string path);
  ~Wal();

  bool Open();
  void Append(WalOp op, const std::string& key, const std::string& value = "");
  void Replay(const std::function<void(WalOp, const std::string&, const std::string&)>& apply);
  void Clear();
  uint64_t BytesWritten() const { return bytes_written_; }

 private:
  bool ReadRecord(std::istream& in, WalOp& op, std::string& key, std::string& value);

  std::string path_;
  std::mutex mu_;
  std::fstream file_;
  uint64_t bytes_written_{0};
};

}  // namespace dkv
