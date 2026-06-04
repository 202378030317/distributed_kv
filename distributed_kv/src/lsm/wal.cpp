#include "dkv/lsm/wal.h"

#include "dkv/common/codec.h"

#include <filesystem>
#include <sstream>

namespace dkv {

namespace {

constexpr uint32_t kWalMagic = 0x57414C31;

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
  if (len > 0) {
    is.read(s.data(), len);
  }
  return static_cast<bool>(is);
}

std::string BuildPayload(uint8_t opcode, const std::string& key, const std::string& value) {
  std::ostringstream body;
  body.write(reinterpret_cast<const char*>(&opcode), 1);
  WriteString(body, key);
  WriteString(body, value);
  return body.str();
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
  if (file_) {
    file_.seekg(0, std::ios::end);
    bytes_written_ = static_cast<uint64_t>(file_.tellg());
  }
  return static_cast<bool>(file_);
}

void Wal::Append(WalOp op, const std::string& key, const std::string& value) {
  std::lock_guard<std::mutex> lock(mu_);
  uint8_t opcode = static_cast<uint8_t>(op);
  auto payload = BuildPayload(opcode, key, value);

  WriteU32(file_, kWalMagic);
  file_.write(reinterpret_cast<const char*>(&opcode), 1);
  WriteString(file_, key);
  WriteString(file_, value);
  WriteU32(file_, codec::Crc32(payload));
  file_.flush();
  bytes_written_ += 4 + payload.size() + 4;
}

bool Wal::ReadRecord(std::istream& in, WalOp& op, std::string& key, std::string& value) {
  uint32_t magic = 0;
  if (!ReadU32(in, magic) || magic != kWalMagic) {
    return false;
  }
  uint8_t opcode = 0;
  in.read(reinterpret_cast<char*>(&opcode), 1);
  if (!ReadString(in, key) || !ReadString(in, value)) {
    return false;
  }
  uint32_t expect_crc = codec::Crc32(BuildPayload(opcode, key, value));
  uint32_t crc = 0;
  if (!ReadU32(in, crc) || crc != expect_crc) {
    return false;
  }
  op = static_cast<WalOp>(opcode);
  return true;
}

void Wal::Replay(const std::function<void(WalOp, const std::string&, const std::string&)>& apply) {
  std::ifstream in(path_, std::ios::binary);
  if (!in) {
    return;
  }
  while (in.peek() != EOF) {
    WalOp op;
    std::string k, v;
    if (!ReadRecord(in, op, k, v)) {
      break;
    }
    apply(op, k, v);
  }
}

void Wal::Clear() {
  std::lock_guard<std::mutex> lock(mu_);
  if (file_.is_open()) {
    file_.close();
  }
  std::filesystem::remove(path_);
  bytes_written_ = 0;
  Open();
}

}  // namespace dkv
