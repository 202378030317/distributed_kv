#pragma once

#include "dkv/common/types.h"

#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace dkv {

class MetaStore {
 public:
  virtual ~MetaStore() = default;

  virtual bool Put(const std::string& key, const std::string& value) = 0;
  virtual std::optional<std::string> Get(const std::string& key) = 0;
  virtual bool Delete(const std::string& key) = 0;
  virtual std::vector<std::string> ListPrefix(const std::string& prefix) = 0;
};

class InMemoryMetaStore : public MetaStore {
 public:
  bool Put(const std::string& key, const std::string& value) override;
  std::optional<std::string> Get(const std::string& key) override;
  bool Delete(const std::string& key) override;
  std::vector<std::string> ListPrefix(const std::string& prefix) override;

 private:
  std::mutex mu_;
  std::map<std::string, std::string> data_;
};

std::unique_ptr<MetaStore> CreateMetaStore(bool use_etcd, const std::string& etcd_endpoint);

}  // namespace dkv
