#include "dkv/lsm/wal.h"

#include <filesystem>
#include <functional>

namespace dkv {

namespace {

void WriteU32(std::ostream& os, uint32_t v) {
  os.write(reinterpret_cast<const char*>(&v), sizeof(v));
}

bool ReadU32(std::istream& is, uint32_t& v) {
  is.read(reinterpret_cast<char*>(&v), sizeof(v));
  return static_cast<bool>(is);
}

void WriteString(std::ostream& os, const std::string& s) {
  WriteU32(os, static_cast<uint32_t>(s.size()));
  os.write(s.data(), static_cast<std::streamsize>(s.size()));
}

bool ReadString(std::istream& is, std::string& s) {
  uint32_t len = 0;
  if (!ReadU32(is, len)) {
    return false;
  }
  s.resize(len);
  if (len == 0) {
    return true;
  }
  is.read(s.data(), len);
  return static_cast<bool>(is);
}

}  // namespace

Wal::Wal(std::string path) : path_(std::move(path)) {}

Wal::~Wal() {
  if (file_.is_open()) {
    file_.close();
  }
}

bool Wal::Open() {
  std::filesystem::create_directories(std::filesystem::path(path_).parent_path());
  file_.open(path_, std::ios::in | std::ios::out | std::ios::binary | std::ios::app);
  if (!file_) {
    file_.clear();
    file_.open(path_, std::ios::out | std::ios::binary | std::ios::trunc);
    file_.close();
    file_.open(path_, std::ios::in | std::ios::out | std::ios::binary | std::ios::app);
  }
  return static_cast<bool>(file_);
}

void Wal::Append(WalOp op, const std::string& key, const std::string& value) {
  std::lock_guard<std::mutex> lock(mu_);
  uint8_t opcode = static_cast<uint8_t>(op);
  file_.write(reinterpret_cast<const char*>(&opcode), 1);
  WriteString(file_, key);
  WriteString(file_, value);
  file_.flush();
}

void Wal::Replay(const std::function<void(WalOp, const std::string&, const std::string&)>& apply) {
  std::ifstream in(path_, std::ios::binary);
  if (!in) {
    return;
  }
  while (in.peek() != EOF) {
    uint8_t opcode = 0;
    in.read(reinterpret_cast<char*>(&opcode), 1);
    if (!in) {
      break;
    }
    std::string key, value;
    if (!ReadString(in, key) || !ReadString(in, value)) {
      break;
    }
    apply(static_cast<WalOp>(opcode), key, value);
  }
}

void Wal::Clear() {
  std::lock_guard<std::mutex> lock(mu_);
  if (file_.is_open()) {
    file_.close();
  }
  std::filesystem::remove(path_);
  Open();
}

}  // namespace dkv
