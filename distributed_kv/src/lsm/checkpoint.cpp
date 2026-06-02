#include "dkv/lsm/checkpoint.h"

#include <filesystem>
#include <fstream>

namespace dkv {

Checkpoint::Checkpoint(std::string path) : path_(std::move(path)) {}

bool Checkpoint::Load(CheckpointRecord& out) const {
  std::ifstream in(path_);
  if (!in) {
    return false;
  }
  in >> out.sequence >> out.wal_bytes;
  in >> out.manifest_path;
  return static_cast<bool>(in);
}

bool Checkpoint::Save(const CheckpointRecord& record) const {
  std::filesystem::create_directories(std::filesystem::path(path_).parent_path());
  std::ofstream out(path_, std::ios::trunc);
  if (!out) {
    return false;
  }
  out << record.sequence << " " << record.wal_bytes << "\n" << record.manifest_path << "\n";
  return true;
}

}  // namespace dkv
