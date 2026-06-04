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
  // 找出所有以指定前缀开头的键
  std::vector<std::string> InMemoryMetaStore::ListPrefix(const std::string& prefix) {
    std::lock_guard<std::mutex> lock(mu_);
    std::vector<std::string> keys;
    // 遍历所有的键，检查是否以 prefix 开头
    for (const auto& [k, _] : data_) {
      if (k.rfind(prefix, 0) == 0) {
        keys.push_back(k);
      }
    }
    return keys;
  }
  // 根据参数创建不同类型的 MetaStore
  std::unique_ptr<MetaStore> CreateMetaStore(bool use_etcd, const std::string& etcd_endpoint) {
    // 如果开启 etcd 且用户要求使用 etcd：创建 EtcdMetaStore
  #if defined(DKV_HAS_ETCD) && DKV_HAS_ETCD
    if (use_etcd) {
      return std::make_unique<EtcdMetaStore>(etcd_endpoint);
    }
  #else
    (void)use_etcd;
    (void)etcd_endpoint;
    // 默认返回内存存储：如果不使用 etcd（或 etcd 不可用），返回内存版本
  #endif
    return std::make_unique<InMemoryMetaStore>();
  }
} 
