#include "dkv/storage/mvcc.h"

namespace dkv {

MvccStore::MvccStore(std::string data_dir) : data_dir_(std::move(data_dir)), engine_(data_dir_) {}

bool MvccStore::Open() { return engine_.Open(); }

std::string MvccStore::EncodeKey(const std::string& user_key, uint64_t ts) {
  std::string out = user_key;
  out.push_back('#');
  for (int i = 7; i >= 0; --i) {
    out.push_back(static_cast<char>((ts >> (i * 8)) & 0xFF));
  }
  return out;
}

bool MvccStore::DecodeKey(const std::string& storage_key, std::string& user_key, uint64_t& ts) {
  auto pos = storage_key.rfind('#');
  if (pos == std::string::npos || pos + 9 > storage_key.size()) {
    return false;
  }
  user_key = storage_key.substr(0, pos);
  ts = 0;
  for (int i = 0; i < 8; ++i) {
    ts = (ts << 8) | static_cast<unsigned char>(storage_key[pos + 1 + i]);
  }
  return true;
}

void MvccStore::Put(const std::string& key, const std::string& value, uint64_t commit_ts) {
  std::lock_guard<std::mutex> lock(mu_);
  latest_ts_[key] = commit_ts;
  engine_.Put(EncodeKey(key, commit_ts), value);
}

void MvccStore::Delete(const std::string& key, uint64_t commit_ts) {
  std::lock_guard<std::mutex> lock(mu_);
  latest_ts_[key] = commit_ts;
  engine_.Delete(EncodeKey(key, commit_ts));
}

std::optional<std::string> MvccStore::Get(const std::string& key, uint64_t read_ts) {
  std::lock_guard<std::mutex> lock(mu_);
  uint64_t ts = read_ts;
  if (ts == 0) {
    auto it = latest_ts_.find(key);
    if (it == latest_ts_.end()) {
      return std::nullopt;
    }
    ts = it->second;
  }
  return engine_.Get(EncodeKey(key, ts));
}

std::vector<Version> MvccStore::ScanVersions(const std::string& key, std::size_t limit) const {
  std::lock_guard<std::mutex> lock(mu_);
  std::vector<Version> out;
  auto it = latest_ts_.find(key);
  if (it == latest_ts_.end()) {
    return out;
  }
  Version v;
  v.commit_ts = it->second;
  if (auto val = engine_.Get(EncodeKey(key, v.commit_ts))) {
    v.value = *val;
    out.push_back(v);
  }
  (void)limit;
  return out;
}

void MvccStore::CompactVersions(uint64_t keep_after_ts) {
  std::lock_guard<std::mutex> lock(mu_);
  for (auto it = latest_ts_.begin(); it != latest_ts_.end();) {
    if (it->second < keep_after_ts) {
      engine_.Delete(EncodeKey(it->first, it->second));
      it = latest_ts_.erase(it);
    } else {
      ++it;
    }
  }
}

}  // namespace dkv
