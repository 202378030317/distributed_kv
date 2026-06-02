#include "dkv/rpc/net_util.h"
#include "dkv/rpc/rpc_codec.h"

#include <iostream>
#include <string>

namespace {

bool ClientCall(const std::string& host, uint16_t port, const std::string& request, std::string& response) {
  dkv::net::Init();
  int sock = dkv::net::Connect(host, port);
  if (sock < 0) {
    return false;
  }
  dkv::net::SendAll(sock, request);
  bool ok = dkv::net::RecvLine(sock, response);
  dkv::net::Close(sock);
  dkv::net::Cleanup();
  return ok;
}

}  // namespace

int main(int argc, char** argv) {
  std::string host = "127.0.0.1";
  uint16_t port = 9201;
  if (argc < 3) {
    std::cerr << "Usage: dkv_client [--host H] [--port P] put <key> <value>\n"
              << "       dkv_client [--host H] [--port P] get <key>\n"
              << "       dkv_client [--host H] [--port P] del <key>\n"
              << "       dkv_client [--host H] [--port P] route <key>\n";
    return 1;
  }

  int argi = 1;
  while (argi < argc && std::string(argv[argi]).rfind("--", 0) == 0) {
    std::string flag = argv[argi++];
    if (flag == "--host" && argi < argc) {
      host = argv[argi++];
    } else if (flag == "--port" && argi < argc) {
      port = static_cast<uint16_t>(std::stoul(argv[argi++]));
    }
  }

  if (argi >= argc) {
    std::cerr << "Missing command\n";
    return 1;
  }

  std::string cmd = argv[argi++];
  dkv::Fields fields;
  std::string op;
  std::string line;

  if (cmd == "put") {
    if (argi + 1 >= argc) {
      std::cerr << "put requires key value\n";
      return 1;
    }
    fields["key"] = argv[argi++];
    fields["value"] = argv[argi++];
    line = dkv::EncodeLine("PUT", fields);
  } else if (cmd == "get") {
    fields["key"] = argv[argi++];
    line = dkv::EncodeLine("GET", fields);
  } else if (cmd == "del") {
    fields["key"] = argv[argi++];
    line = dkv::EncodeLine("DEL", fields);
  } else if (cmd == "route") {
    fields["key"] = argv[argi++];
    line = dkv::EncodeLine("ROUTE", fields);
  } else {
    std::cerr << "Unknown command: " << cmd << "\n";
    return 1;
  }

  std::string response;
  if (!ClientCall(host, port, line, response)) {
    std::cerr << "RPC failed\n";
    return 1;
  }

  dkv::Fields resp_fields;
  std::string resp_op;
  if (!dkv::DecodeLine(response, resp_op, resp_fields)) {
    std::cerr << "Bad response\n";
    return 1;
  }

  if (resp_op == "OK") {
    if (resp_fields.count("value")) {
      std::cout << resp_fields["value"] << "\n";
    } else {
      for (const auto& [k, v] : resp_fields) {
        std::cout << k << "=" << v << "\n";
      }
    }
    return 0;
  }

  std::cerr << "Error: " << resp_fields["msg"] << "\n";
  return 1;
}
