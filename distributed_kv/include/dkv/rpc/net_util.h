#pragma once

#include <cstdint>
#include <string>

namespace dkv::net {

bool Init();
void Cleanup();
int ListenTcp(uint16_t port);
int Accept(int server_sock);
int Connect(const std::string& host, uint16_t port);
bool SendAll(int sock, const std::string& data);
bool SendBytes(int sock, const void* data, std::size_t len);
bool RecvBytes(int sock, void* data, std::size_t len);
bool SendU64(int sock, uint64_t value);
bool RecvU64(int sock, uint64_t& value);
bool RecvLine(int sock, std::string& line);
void Close(int sock);

}  // namespace dkv::net
