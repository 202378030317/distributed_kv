#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dkv::codec {
  // 冗余校验函数，使用该函数对消息进行处理获得冗余信息加到信息里面统一发送用于校验
  uint32_t Crc32(const uint8_t* data, std::size_t len);
  uint32_t Crc32(const std::string& data);
  
  std::string Base64Encode(const std::string& in);
  std::optional<std::string> Base64Decode(const std::string& in);
  
  // JSON 字符串转义：将特殊字符转换为 JSON 安全的形式
  std::string JsonEscape(const std::string& s);
  
  // 从 etcd 响应中提取第一个 KV 的值
  std::optional<std::string> ParseEtcdKvValue(const std::string& json_body);
  // 从 etcd 响应中提取所有键
  std::vector<std::string> ParseEtcdKvKeys(const std::string& json_body);
}
