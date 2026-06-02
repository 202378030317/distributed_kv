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
bool RecvLine(int sock, std::string& line);
void Close(int sock);

}  // namespace dkv::net
