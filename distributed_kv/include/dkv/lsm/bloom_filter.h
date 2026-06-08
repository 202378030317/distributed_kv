#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dkv {

class BloomFilter {
 public:
// expected_keys	预期存储的 key 数量	10000
// bits_per_key	每个 key 占用的比特数	10（默认）
  BloomFilter(std::size_t expected_keys, double bits_per_key = 10.0);
// 将一个 key 加入布隆过滤器
  void Add(const std::string& key);
// 判断 key 是否可能在集合中
// true  : 可能存在（需要去磁盘确认）
// false : 一定不存在（可以跳过这个文件）
  bool MayContain(const std::string& key) const;
// 序列化和反序列化: 把布隆过滤器保存到磁盘，或从磁盘加载
// 因为 SSTable 文件需要包含布隆过滤器，读取时需要恢复布隆过滤器
  std::vector<uint8_t> Serialize() const;
  static BloomFilter Deserialize(const std::vector<uint8_t>& data, std::size_t hash_count);
// 返回 hash 函数的数量
  std::size_t HashCount() const { return hash_count_; }

 private:
  std::vector<uint64_t> bits_;// 位数组
  std::size_t hash_count_;// 哈希函数的个数
  uint64_t Hash(const std::string& key, std::size_t seed) const;
};

}  // namespace dkv
