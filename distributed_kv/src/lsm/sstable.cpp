#include "dkv/lsm/sstable.h"

#include <cstring>
#include <fstream>

namespace dkv {

namespace {

constexpr char kMagic[4] = {'D', 'K', 'V', '1'};

void WriteFooter(std::ostream& out, const SsTableFooter& footer) {
  out.write(kMagic, 4);
  out.write(reinterpret_cast<const char*>(&footer), sizeof(footer));
}

bool ReadFooter(std::istream& in, SsTableFooter& footer) {
  in.seekg(-static_cast<std::streamoff>(sizeof(footer) + 4), std::ios::end);
  char magic[4];
  in.read(magic, 4);
  if (std::strncmp(magic, kMagic, 4) != 0) {
    return false;
  }
  in.read(reinterpret_cast<char*>(&footer), sizeof(footer));
  return static_cast<bool>(in);
}

}  // namespace

bool SsTable::Build(const std::string& path, const std::map<std::string, std::string>& data,
                    const std::map<std::string, bool>& tombstones) {
  std::ofstream out(path, std::ios::binary | std::ios::trunc);
  if (!out) {
    return false;
  }

  BloomFilter bloom(std::max<std::size_t>(1, data.size()));
  for (const auto& [k, _] : data) {
    if (!tombstones.count(k)) {
      bloom.Add(k);
    }
  }

  SsTableFooter footer{};
  footer.key_count = static_cast<uint32_t>(data.size());
  footer.data_offset = static_cast<uint64_t>(out.tellp());

  for (const auto& [k, v] : data) {
    uint32_t klen = static_cast<uint32_t>(k.size());
    uint32_t vlen = static_cast<uint32_t>(v.size());
    uint8_t tomb = tombstones.count(k) ? 1 : 0;
    out.write(reinterpret_cast<const char*>(&klen), 4);
    out.write(k.data(), klen);
    out.write(reinterpret_cast<const char*>(&vlen), 4);
    out.write(v.data(), vlen);
    out.write(reinterpret_cast<const char*>(&tomb), 1);
  }

  footer.index_offset = static_cast<uint64_t>(out.tellp());
  for (const auto& [k, _] : data) {
    uint64_t offset = footer.data_offset;
    (void)offset;
    uint32_t klen = static_cast<uint32_t>(k.size());
    out.write(reinterpret_cast<const char*>(&klen), 4);
    out.write(k.data(), klen);
  }

  footer.bloom_offset = static_cast<uint64_t>(out.tellp());
  auto bloom_bytes = bloom.Serialize();
  uint32_t blen = static_cast<uint32_t>(bloom_bytes.size());
  out.write(reinterpret_cast<const char*>(&blen), 4);
  out.write(reinterpret_cast<const char*>(bloom_bytes.data()), blen);

  WriteFooter(out, footer);
  return true;
}

bool SsTable::Load(const std::string& path, std::map<std::string, std::string>& data,
                   std::map<std::string, bool>& tombstones) {
  SsTable table;
  if (!table.Open(path)) {
    return false;
  }
  data = table.data_;
  tombstones = table.tombstones_;
  return true;
}

bool SsTable::Open(const std::string& path) {
  path_ = path;
  data_.clear();
  tombstones_.clear();

  std::ifstream in(path, std::ios::binary);
  if (!in) {
    return false;
  }

  SsTableFooter footer{};
  if (!ReadFooter(in, footer)) {
    return false;
  }

  in.seekg(static_cast<std::streamoff>(footer.data_offset));
  for (uint32_t i = 0; i < footer.key_count; ++i) {
    uint32_t klen = 0, vlen = 0;
    in.read(reinterpret_cast<char*>(&klen), 4);
    std::string k(klen, '\0');
    in.read(k.data(), klen);
    in.read(reinterpret_cast<char*>(&vlen), 4);
    std::string v(vlen, '\0');
    in.read(v.data(), vlen);
    uint8_t tomb = 0;
    in.read(reinterpret_cast<char*>(&tomb), 1);
    if (tomb) {
      tombstones_[k] = true;
    } else {
      data_[k] = v;
    }
  }

  in.seekg(static_cast<std::streamoff>(footer.bloom_offset));
  uint32_t blen = 0;
  in.read(reinterpret_cast<char*>(&blen), 4);
  std::vector<uint8_t> bloom_bytes(blen);
  in.read(reinterpret_cast<char*>(bloom_bytes.data()), blen);
  bloom_ = BloomFilter::Deserialize(bloom_bytes, 0);

  loaded_ = true;
  return true;
}

bool SsTable::MayContain(const std::string& key) const {
  if (!loaded_) {
    return true;
  }
  return bloom_.MayContain(key);
}

std::optional<std::string> SsTable::Get(const std::string& key) const {
  if (!loaded_) {
    return std::nullopt;
  }
  if (!bloom_.MayContain(key)) {
    return std::nullopt;
  }
  if (tombstones_.count(key)) {
    return std::nullopt;
  }
  auto it = data_.find(key);
  if (it == data_.end()) {
    return std::nullopt;
  }
  return it->second;
}

}  // namespace dkv
