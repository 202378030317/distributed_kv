#pragma once

#include "dkv/meta/meta_store.h"

#include <string>

namespace dkv {
 // 这个类依赖 httplib.h 等第三方库，如果用户不想用 etcd，可以不编译这个类
 class EtcdMetaStore : public MetaStore {
  public:
   explicit EtcdMetaStore(std::string endpoint);
 
   bool Put(const std::string& key, const std::string& value) override;
   std::optional<std::string> Get(const std::string& key) override;
   bool Delete(const std::string& key) override;
   std::vector<std::string> ListPrefix(const std::string& prefix) override;
 
  private:
   std::string endpoint_;
   std::string PrefixKey(const std::string& key) const;
 };
}
