#include "dkv/meta/etcd_client.h"

#include "dkv/common/codec.h"

#include <cstring>
#include <sstream>

#if DKV_HAS_ETCD
#include <httplib.h>// httplib 是轻量级 C++ HTTP 库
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
  // 从位置 0 开始查找前缀，如果 key 已经有前缀，直接返回（避免重复添加），否则返回 "/dkv/meta/" + key
  if (key.rfind(kMetaPrefix, 0) == 0) {
    return key;
  }
  return std::string(kMetaPrefix) + key;
}
// Put : 存储键值对
bool EtcdMetaStore::Put(const std::string& key, const std::string& value) {
// 条件编译开始：只有支持 etcd 时才编译以下代码
#if DKV_HAS_ETCD
  // 创建 HTTP 客户端：连接到 etcd 端点
  httplib::Client cli(endpoint_.c_str());
  // 构造 JSON 请求体（这里没有涉及到转义，如果 value 包含引号会出错）
  std::ostringstream body;
  body << "{\"key\":\"" << codec::Base64Encode(PrefixKey(key)) << "\",\"value\":\""
       << codec::Base64Encode(value) << "\"}";
  auto res = cli.Post("/v3/kv/put", body.str(), "application/json");
  // 发送 PUT 请求：路径：/v3/kv/put（etcd v3 API）
  // 内容类型：application/json，之后检查响应信息内容和状态码
  return res && res->status >= 200 && res->status < 300;
// 没有 etcd 支持：(void) 避免未使用参数警告，直接返回 false
  #else
  (void)key;
  (void)value;
  return false;
#endif
}
// 读取键值对
std::optional<std::string> EtcdMetaStore::Get(const std::string& key) {
#if DKV_HAS_ETCD
  httplib::Client cli(endpoint_.c_str());
  std::ostringstream body;
  body << "{\"key\":\"" << codec::Base64Encode(PrefixKey(key)) << "\"}";
  // 发送范围查询请求
  auto res = cli.Post("/v3/kv/range", body.str(), "application/json");
  // 检查响应：失败则返回空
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
// 列出指定前缀的所有键：返回匹配的键列表
std::vector<std::string> EtcdMetaStore::ListPrefix(const std::string& prefix) {
  std::vector<std::string> keys;
#if DKV_HAS_ETCD
  httplib::Client cli(endpoint_.c_str());
  auto p = PrefixKey(prefix);
  std::ostringstream body;
// 构造范围查询：key：起始键 + range_end：结束键
// 查询所有从 prefix 到 prefix + "z" 的键
  body << "{\"key\":\"" << codec::Base64Encode(p) << "\",\"range_end\":\""
       << codec::Base64Encode(RangeEndForPrefix(p)) << "\"}";
// 如果成功，将前缀加入返回列表
// 这里只是返回传入的 prefix，而不是实际的键列表！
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
// 有 etcd 支持时返回 [prefix]，否则返回空列表。
#else
  (void)prefix;
#endif
  return keys;
}

}  // namespace dkv
