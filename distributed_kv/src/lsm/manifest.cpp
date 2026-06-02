#include "dkv/lsm/manifest.h"

#include <filesystem>
#include <fstream>
#include <sstream>

namespace dkv {

Manifest::Manifest(std::string path) : path_(std::move(path)) {}

bool Manifest::Load() {
  levels_.clear();
  std::ifstream in(path_);
  if (!in) {
    return true;
  }
  std::string line;
  while (std::getline(in, line)) {
    if (line.empty()) {
      continue;
    }
    auto sep = line.find(':');
    if (sep == std::string::npos) {
      continue;
    }
    int level = std::stoi(line.substr(0, sep));
    std::vector<std::string> files;
    std::istringstream iss(line.substr(sep + 1));
    std::string file;
    while (std::getline(iss, file, ',')) {
      if (!file.empty()) {
        files.push_back(file);
      }
    }
    levels_[level] = files;
  }
  return true;
}

bool Manifest::Save() const {
  std::filesystem::create_directories(std::filesystem::path(path_).parent_path());
  std::ofstream out(path_, std::ios::trunc);
  if (!out) {
    return false;
  }
  for (const auto& [level, files] : levels_) {
    out << level << ":";
    for (std::size_t i = 0; i < files.size(); ++i) {
      if (i > 0) {
        out << ",";
      }
      out << files[i];
    }
    out << "\n";
  }
  return true;
}

void Manifest::SetLevel(int level, std::vector<std::string> files) {
  levels_[level] = std::move(files);
}

}  // namespace dkv
