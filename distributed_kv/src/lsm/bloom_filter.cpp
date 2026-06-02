#include "dkv/lsm/bloom_filter.h"

#include <cmath>
#include <cstring>

namespace dkv {

BloomFilter::BloomFilter(std::size_t expected_keys, double bits_per_key) {
  std::size_t bit_count =
      static_cast<std::size_t>(std::max(64.0, expected_keys * bits_per_key));
  bits_.resize((bit_count + 63) / 64, 0);
  hash_count_ = static_cast<std::size_t>(std::max(2.0, bits_per_key * 0.7));
}

void BloomFilter::Add(const std::string& key) {
  for (std::size_t i = 0; i < hash_count_; ++i) {
    uint64_t h = Hash(key, i);
    bits_[h / 64] |= (uint64_t{1} << (h % 64));
  }
}

bool BloomFilter::MayContain(const std::string& key) const {
  for (std::size_t i = 0; i < hash_count_; ++i) {
    uint64_t h = Hash(key, i);
    if ((bits_[h / 64] & (uint64_t{1} << (h % 64))) == 0) {
      return false;
    }
  }
  return true;
}

std::vector<uint8_t> BloomFilter::Serialize() const {
  std::vector<uint8_t> out;
  out.resize(8 + bits_.size() * 8 + 8);
  std::size_t offset = 0;
  auto write_u64 = [&](uint64_t v) {
    std::memcpy(out.data() + offset, &v, 8);
    offset += 8;
  };
  write_u64(hash_count_);
  write_u64(bits_.size());
  for (uint64_t w : bits_) {
    write_u64(w);
  }
  return out;
}

BloomFilter BloomFilter::Deserialize(const std::vector<uint8_t>& data, std::size_t hash_count) {
  BloomFilter bf(1);
  if (data.size() < 16) {
    return bf;
  }
  std::size_t offset = 0;
  auto read_u64 = [&]() {
    uint64_t v = 0;
    std::memcpy(&v, data.data() + offset, 8);
    offset += 8;
    return v;
  };
  bf.hash_count_ = static_cast<std::size_t>(read_u64());
  std::size_t words = static_cast<std::size_t>(read_u64());
  bf.bits_.resize(words);
  for (std::size_t i = 0; i < words; ++i) {
    bf.bits_[i] = read_u64();
  }
  (void)hash_count;
  return bf;
}

uint64_t BloomFilter::Hash(const std::string& key, std::size_t seed) const {
  uint64_t h = 14695981039346656037ULL ^ (seed * 0x9E3779B97F4A7C15ULL);
  for (unsigned char c : key) {
    h ^= c;
    h *= 1099511628211ULL;
  }
  return h % (bits_.size() * 64);
}

}  // namespace dkv
