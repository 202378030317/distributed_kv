#pragma once

#include <map>
#include <string>
#include <vector>

namespace dkv {

// Manifest records SSTable levels on disk (doc: 理解/实现 Manifest).
class Manifest {
 public:
  explicit Manifest(std::string path);

  bool Load();
  bool Save() const;

  void SetLevel(int level, std::vector<std::string> files);
  const std::map<int, std::vector<std::string>>& Levels() const { return levels_; }

 private:
  std::string path_;
  std::map<int, std::vector<std::string>> levels_;
};

}  // namespace dkv
