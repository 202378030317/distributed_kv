#include "dkv/meta/meta_store.h"

#include "dkv/meta/etcd_client.h"

#include <map>
#include <mutex>

namespace dkv {

bool InMemoryMetaStore::Put(const std::string& key, const std::string& value) {
  std::lock_guard<std::mutex> lock(mu_);
  data_[key] = value;
  return true;
}

std::optional<std::string> InMemoryMetaStore::Get(const std::string& key) {
  std::lock_guard<std::mutex> lock(mu_);
  auto it = data_.find(key);
  if (it == data_.end()) {
    return std::nullopt;
  }
  return it->second;
}

bool InMemoryMetaStore::Delete(const std::string& key) {
  std::lock_guard<std::mutex> lock(mu_);
  return data_.erase(key) > 0;
}

std::vector<std::string> InMemoryMetaStore::ListPrefix(const std::string& prefix) {
  std::lock_guard<std::mutex> lock(mu_);
  std::vector<std::string> keys;
  for (const auto& [k, _] : data_) {
    if (k.rfind(prefix, 0) == 0) {
      keys.push_back(k);
    }
  }
  return keys;
}

std::unique_ptr<MetaStore> CreateMetaStore(bool use_etcd, const std::string& etcd_endpoint) {
#if defined(DKV_HAS_ETCD) && DKV_HAS_ETCD
  if (use_etcd) {
    return std::make_unique<EtcdMetaStore>(etcd_endpoint);
  }
#else
  (void)use_etcd;
  (void)etcd_endpoint;
#endif
  return std::make_unique<InMemoryMetaStore>();
}

}  // namespace dkv
