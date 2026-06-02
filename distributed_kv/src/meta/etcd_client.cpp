#include "dkv/meta/etcd_client.h"

#include <sstream>

#if DKV_HAS_ETCD
#include <httplib.h>
#endif

namespace dkv {

namespace {

constexpr const char* kMetaPrefix = "/dkv/meta/";

}  // namespace

EtcdMetaStore::EtcdMetaStore(std::string endpoint) : endpoint_(std::move(endpoint)) {}

std::string EtcdMetaStore::PrefixKey(const std::string& key) const {
  if (key.rfind(kMetaPrefix, 0) == 0) {
    return key;
  }
  return std::string(kMetaPrefix) + key;
}

bool EtcdMetaStore::Put(const std::string& key, const std::string& value) {
#if DKV_HAS_ETCD
  httplib::Client cli(endpoint_.c_str());
  std::ostringstream body;
  body << "{\"key\":\"" << PrefixKey(key) << "\",\"value\":\"" << value << "\"}";
  auto res = cli.Put("/v3/kv/put", body.str(), "application/json");
  return res && res->status >= 200 && res->status < 300;
#else
  (void)key;
  (void)value;
  return false;
#endif
}

std::optional<std::string> EtcdMetaStore::Get(const std::string& key) {
#if DKV_HAS_ETCD
  httplib::Client cli(endpoint_.c_str());
  std::ostringstream body;
  body << "{\"key\":\"" << PrefixKey(key) << "\"}";
  auto res = cli.Post("/v3/kv/range", body.str(), "application/json");
  if (!res || res->status < 200 || res->status >= 300) {
    return std::nullopt;
  }
  // Demo parser: production should decode base64 value from JSON.
  auto pos = res->body.find("\"value\"");
  if (pos == std::string::npos) {
    return std::nullopt;
  }
  return res->body.substr(pos);
#else
  (void)key;
  return std::nullopt;
#endif
}

bool EtcdMetaStore::Delete(const std::string& key) {
#if DKV_HAS_ETCD
  httplib::Client cli(endpoint_.c_str());
  std::ostringstream body;
  body << "{\"key\":\"" << PrefixKey(key) << "\"}";
  auto res = cli.Post("/v3/kv/deleterange", body.str(), "application/json");
  return res && res->status >= 200 && res->status < 300;
#else
  (void)key;
  return false;
#endif
}

std::vector<std::string> EtcdMetaStore::ListPrefix(const std::string& prefix) {
  std::vector<std::string> keys;
#if DKV_HAS_ETCD
  httplib::Client cli(endpoint_.c_str());
  std::ostringstream body;
  body << "{\"key\":\"" << PrefixKey(prefix) << "\",\"range_end\":\"" << PrefixKey(prefix)
       << "z\"}";
  auto res = cli.Post("/v3/kv/range", body.str(), "application/json");
  if (res && res->status >= 200 && res->status < 300) {
    keys.push_back(prefix);
  }
#else
  (void)prefix;
#endif
  return keys;
}

}  // namespace dkv
