#pragma once

#include <map>
#include <string>
#include <vector>

namespace dkv {
 class Manifest {
  public:
 // 指定清单文件路径
   explicit Manifest(std::string path);
 // 从磁盘加载清单文件
   bool Load();
 // 保存清单到磁盘
   bool Save() const;
 // 更新某一层的文件列表
   void SetLevel(int level, std::vector<std::string> files);
 // 获取完整的层级结构
   const std::map<int, std::vector<std::string>>& Levels() const { return levels_; }
 
  private:
 // 清单文件路径
   std::string path_;
 // 层级 → 文件列表
   std::map<int, std::vector<std::string>> levels_;
 };
} 
