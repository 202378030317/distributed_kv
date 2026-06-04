#include "dkv/storage/mvcc.h"

#include <algorithm>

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
  auto& chain = version_chain_[key];
  chain.push_back({commit_ts, false});
  std::sort(chain.begin(), chain.end(),
            [](const VersionMeta& a, const VersionMeta& b) { return a.ts < b.ts; });
  latest_ts_[key] = commit_ts;
  engine_.Put(EncodeKey(key, commit_ts), value);
}

void MvccStore::Delete(const std::string& key, uint64_t commit_ts) {
  std::lock_guard<std::mutex> lock(mu_);
  auto& chain = version_chain_[key];
  chain.push_back({commit_ts, true});
  std::sort(chain.begin(), chain.end(),
            [](const VersionMeta& a, const VersionMeta& b) { return a.ts < b.ts; });
  latest_ts_[key] = commit_ts;
  engine_.Put(EncodeKey(key, commit_ts), "");
  engine_.Delete(EncodeKey(key, commit_ts));
}

std::optional<std::string> MvccStore::Get(const std::string& key, uint64_t read_ts) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = version_chain_.find(key);
  if (it == version_chain_.end()) {
    return std::nullopt;
  }

  uint64_t chosen = 0;
  bool deleted = false;
  for (const auto& v : it->second) {
    if (read_ts == 0 || v.ts <= read_ts) {
      chosen = v.ts;
      deleted = v.deleted;
    }
  }
  if (chosen == 0) {
    return std::nullopt;
  }
  if (deleted) {
    return std::nullopt;
  }
  return engine_.Get(EncodeKey(key, chosen));
}

std::vector<Version> MvccStore::ScanVersions(const std::string& key, std::size_t limit) const {
  std::lock_guard<std::mutex> lock(mu_);
  std::vector<Version> out;
  auto it = version_chain_.find(key);
  if (it == version_chain_.end()) {
    return out;
  }
  for (auto rit = it->second.rbegin(); rit != it->second.rend() && out.size() < limit; ++rit) {
    Version v;
    v.commit_ts = rit->ts;
    v.deleted = rit->deleted;
    if (!rit->deleted) {
      if (auto val = engine_.Get(EncodeKey(key, rit->ts))) {
        v.value = *val;
      }
    }
    out.push_back(v);
  }
  return out;
}

void MvccStore::CompactVersions(uint64_t keep_after_ts) {
  std::lock_guard<std::mutex> lock(mu_);
  for (auto& [key, chain] : version_chain_) {
    std::vector<VersionMeta> kept;
    for (const auto& v : chain) {
      if (v.ts >= keep_after_ts) {
        kept.push_back(v);
      } else {
        engine_.Delete(EncodeKey(key, v.ts));
      }
    }
    chain = std::move(kept);
    if (!chain.empty()) {
      latest_ts_[key] = chain.back().ts;
    } else {
      latest_ts_.erase(key);
    }
  }
}

}  // namespace dkv
