#include "dkv/lsm/sstable.h"

#include <algorithm>
#include <cstring>

namespace dkv {

namespace {

constexpr char kMagic[4] = {'D', 'K', 'V', '2'};

#pragma pack(push, 1)
struct RecordOnDisk {
  uint32_t klen{0};
  // followed by key, vlen, value, tomb byte
};
#pragma pack(pop)

bool WriteFooter(std::ostream& out, const SsTableFooter& footer) {
  out.write(reinterpret_cast<const char*>(&footer), sizeof(footer));
  out.write(kMagic, 4);
  return static_cast<bool>(out);
}

bool ReadFooter(std::istream& in, SsTableFooter& footer) {
  in.seekg(-static_cast<std::streamoff>(sizeof(footer) + 4), std::ios::end);
  char magic[4];
  in.read(magic, 4);
  if (std::strncmp(magic, kMagic, 4) != 0) {
    return false;
  }
  in.seekg(-static_cast<std::streamoff>(sizeof(footer) + 4), std::ios::end);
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
  footer.format_version = 2;
  footer.key_count = static_cast<uint32_t>(data.size());
  footer.data_offset = static_cast<uint64_t>(out.tellp());

  std::vector<IndexEntry> index;
  index.reserve(data.size());

  for (const auto& [k, v] : data) {
    IndexEntry ie;
    ie.key = k;
    ie.record_offset = static_cast<uint64_t>(out.tellp());
    index.push_back(ie);

    uint32_t klen = static_cast<uint32_t>(k.size());
    uint32_t vlen = static_cast<uint32_t>(v.size());
    uint8_t tomb = tombstones.count(k) ? 1 : 0;
    out.write(reinterpret_cast<const char*>(&klen), 4);
    out.write(k.data(), static_cast<std::streamsize>(klen));
    out.write(reinterpret_cast<const char*>(&vlen), 4);
    out.write(v.data(), static_cast<std::streamsize>(vlen));
    out.write(reinterpret_cast<const char*>(&tomb), 1);
  }

  footer.index_offset = static_cast<uint64_t>(out.tellp());
  for (const auto& ie : index) {
    uint32_t klen = static_cast<uint32_t>(ie.key.size());
    out.write(reinterpret_cast<const char*>(&klen), 4);
    out.write(ie.key.data(), static_cast<std::streamsize>(klen));
    out.write(reinterpret_cast<const char*>(&ie.record_offset), 8);
  }

  footer.bloom_offset = static_cast<uint64_t>(out.tellp());
  auto bloom_bytes = bloom.Serialize();
  uint32_t blen = static_cast<uint32_t>(bloom_bytes.size());
  out.write(reinterpret_cast<const char*>(&blen), 4);
  out.write(reinterpret_cast<const char*>(bloom_bytes.data()), blen);

  return WriteFooter(out, footer);
}

bool SsTable::Open(const std::string& path) {
  path_ = path;
  index_.clear();
  file_.close();
  file_.open(path_, std::ios::binary);
  if (!file_) {
    return false;
  }
  if (!ReadFooter(file_, footer_)) {
    return false;
  }

  file_.seekg(static_cast<std::streamoff>(footer_.index_offset));
  for (uint32_t i = 0; i < footer_.key_count; ++i) {
    uint32_t klen = 0;
    file_.read(reinterpret_cast<char*>(&klen), 4);
    IndexEntry ie;
    ie.key.resize(klen);
    file_.read(ie.key.data(), klen);
    file_.read(reinterpret_cast<char*>(&ie.record_offset), 8);
    index_.push_back(std::move(ie));
  }

  file_.seekg(static_cast<std::streamoff>(footer_.bloom_offset));
  uint32_t blen = 0;
  file_.read(reinterpret_cast<char*>(&blen), 4);
  std::vector<uint8_t> bloom_bytes(blen);
  file_.read(reinterpret_cast<char*>(bloom_bytes.data()), blen);
  bloom_ = BloomFilter::Deserialize(bloom_bytes, 0);

  opened_ = true;
  return true;
}

int SsTable::LowerBoundIndex(const std::string& key) const {
  int lo = 0;
  int hi = static_cast<int>(index_.size());
  while (lo < hi) {
    int mid = lo + (hi - lo) / 2;
    if (index_[static_cast<std::size_t>(mid)].key < key) {
      lo = mid + 1;
    } else {
      hi = mid;
    }
  }
  return lo;
}

std::optional<std::string> SsTable::ReadRecordAt(uint64_t offset, std::string& key_out,
                                                 bool& tomb) const {
  auto& mutable_file = const_cast<std::ifstream&>(file_);
  mutable_file.seekg(static_cast<std::streamoff>(offset));
  uint32_t klen = 0, vlen = 0;
  mutable_file.read(reinterpret_cast<char*>(&klen), 4);
  if (!mutable_file) {
    return std::nullopt;
  }
  key_out.resize(klen);
  mutable_file.read(key_out.data(), klen);
  mutable_file.read(reinterpret_cast<char*>(&vlen), 4);
  std::string value(vlen, '\0');
  mutable_file.read(value.data(), vlen);
  uint8_t t = 0;
  mutable_file.read(reinterpret_cast<char*>(&t), 1);
  tomb = t != 0;
  if (tomb) {
    return std::nullopt;
  }
  return value;
}

bool SsTable::MayContain(const std::string& key) const {
  if (!opened_) {
    return true;
  }
  return bloom_.MayContain(key);
}

std::optional<std::string> SsTable::Get(const std::string& key) const {
  if (!opened_) {
    return std::nullopt;
  }
  if (!bloom_.MayContain(key)) {
    return std::nullopt;
  }
  int pos = LowerBoundIndex(key);
  if (pos >= static_cast<int>(index_.size())) {
    return std::nullopt;
  }
  const auto& ie = index_[static_cast<std::size_t>(pos)];
  if (ie.key != key) {
    return std::nullopt;
  }
  bool tomb = false;
  std::string k;
  return ReadRecordAt(ie.record_offset, k, tomb);
}

std::unique_ptr<SsTable::Iterator> SsTable::NewIterator() const {
  return std::make_unique<Iterator>(this);
}

SsTable::Iterator::Iterator(const SsTable* table) : table_(table) {}

void SsTable::Iterator::SeekToFirst() {
  index_pos_ = 0;
  valid_ = false;
  if (table_ && !table_->index_.empty()) {
    LoadCurrent();
  }
}

bool SsTable::Iterator::Valid() const {
  return valid_;
}

const std::string& SsTable::Iterator::Key() const {
  return key_;
}

const std::string& SsTable::Iterator::Value() const {
  return value_;
}

bool SsTable::Iterator::IsDeleted() const {
  return deleted_;
}

void SsTable::Iterator::Next() {
  if (!table_) {
    return;
  }
  ++index_pos_;
  valid_ = false;
  if (index_pos_ < table_->index_.size()) {
    LoadCurrent();
  }
}

bool SsTable::Iterator::LoadCurrent() {
  const auto& ie = table_->index_[index_pos_];
  key_ = ie.key;
  bool tomb = false;
  std::string k;
  auto v = table_->ReadRecordAt(ie.record_offset, k, tomb);
  deleted_ = tomb;
  if (tomb) {
    value_.clear();
    valid_ = true;
    return true;
  }
  if (!v) {
    valid_ = false;
    return false;
  }
  value_ = *v;
  valid_ = true;
  return true;
}

}  // namespace dkv
