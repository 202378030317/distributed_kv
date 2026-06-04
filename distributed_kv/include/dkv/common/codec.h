#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dkv::codec {

uint32_t Crc32(const uint8_t* data, std::size_t len);
uint32_t Crc32(const std::string& data);

std::string Base64Encode(const std::string& in);
std::optional<std::string> Base64Decode(const std::string& in);

// Escape key for JSON string literal.
std::string JsonEscape(const std::string& s);

// Extract first base64 "value" field from etcd range JSON response.
std::optional<std::string> ParseEtcdKvValue(const std::string& json_body);

std::vector<std::string> ParseEtcdKvKeys(const std::string& json_body);

}  // namespace dkv::codec
