#pragma once

#include <fstream>
#include <functional>
#include <mutex>
#include <string>

namespace dkv {
// walop枚举: 写入和删除操作
enum class WalOp : uint8_t { kPut = 1, kDelete = 2 };

class Wal {
 public:
  explicit Wal(std::string path);
  ~Wal();
// 创建或打开 WAL 文件：如果文件已存在，打开并定位到末尾（追加写入） / 如果文件不存在，创建新文件
  bool Open();
// 将一条操作记录追加到 WAL 文件末尾
  void Append(WalOp op, const std::string& key, const std::string& value = "");
// 读取整个 WAL 文件，对每条记录调用回调函数
  void Replay(const std::function<void(WalOp, const std::string&, const std::string&)>& apply);
// 关闭当前 WAL 文件，删除文件，创建新的空 WAL 文件:bytes_written_ = 0
  void Clear();
// 获取写入字节数
  uint64_t BytesWritten() const { return bytes_written_; }

 private:
  bool ReadRecord(std::istream& in, WalOp& op, std::string& key, std::string& value);

  std::string path_;
  std::mutex mu_;
  std::fstream file_;
  uint64_t bytes_written_{0};
};

}  // namespace dkv
