#include "dkv/meta/etcd_client.h"

#include "dkv/common/codec.h"

#include <cstring>
#include <sstream>

#if DKV_HAS_ETCD
#include <httplib.h>
#endif

namespace dkv {

namespace {

constexpr const char* kMetaPrefix = "/dkv/meta/";

std::string RangeEndForPrefix(const std::string& prefix) {
  std::string end = prefix;
  if (!end.empty()) {
    end.back() = static_cast<char>(static_cast<unsigned char>(end.back()) + 1);
  }
  return end;
}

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
  body << "{\"key\":\"" << codec::Base64Encode(PrefixKey(key)) << "\",\"value\":\""
       << codec::Base64Encode(value) << "\"}";
  auto res = cli.Post("/v3/kv/put", body.str(), "application/json");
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
  body << "{\"key\":\"" << codec::Base64Encode(PrefixKey(key)) << "\"}";
  auto res = cli.Post("/v3/kv/range", body.str(), "application/json");
  if (!res || res->status < 200 || res->status >= 300) {
    return std::nullopt;
  }
  return codec::ParseEtcdKvValue(res->body);
#else
  (void)key;
  return std::nullopt;
#endif
}

bool EtcdMetaStore::Delete(const std::string& key) {
#if DKV_HAS_ETCD
  httplib::Client cli(endpoint_.c_str());
  std::ostringstream body;
  body << "{\"key\":\"" << codec::Base64Encode(PrefixKey(key)) << "\"}";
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
  auto p = PrefixKey(prefix);
  std::ostringstream body;
  body << "{\"key\":\"" << codec::Base64Encode(p) << "\",\"range_end\":\""
       << codec::Base64Encode(RangeEndForPrefix(p)) << "\"}";
  auto res = cli.Post("/v3/kv/range", body.str(), "application/json");
  if (!res || res->status < 200 || res->status >= 300) {
    return keys;
  }
  for (const auto& raw : codec::ParseEtcdKvKeys(res->body)) {
    if (raw.rfind(kMetaPrefix, 0) == 0) {
      keys.push_back(raw.substr(std::strlen(kMetaPrefix)));
    } else {
      keys.push_back(raw);
    }
  }
#else
  (void)prefix;
#endif
  return keys;
}

}  // namespace dkv
