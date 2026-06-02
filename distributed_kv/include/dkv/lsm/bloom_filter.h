#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace dkv {

// Bloom filter for SSTable negative lookups (doc: 必须实现).
class BloomFilter {
 public:
  BloomFilter(std::size_t expected_keys, double bits_per_key = 10.0);

  void Add(const std::string& key);
  bool MayContain(const std::string& key) const;

  std::vector<uint8_t> Serialize() const;
  static BloomFilter Deserialize(const std::vector<uint8_t>& data, std::size_t hash_count);

  std::size_t HashCount() const { return hash_count_; }

 private:
  std::vector<uint64_t> bits_;
  std::size_t hash_count_;
  uint64_t Hash(const std::string& key, std::size_t seed) const;
};

}  // namespace dkv
