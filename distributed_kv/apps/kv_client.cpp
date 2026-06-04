/*
实现客户端，用于与 DKV 服务器进行 RPC 通信
支持的操作:
put <key> <value>   存储键值对
get <key>           获取键对应的值
del <key>           删除键值对
route <key>         查询键的路由信息
*/
#include "dkv/rpc/net_util.h"
#include "dkv/rpc/rpc_codec.h"

#include <iostream>
#include <string>

namespace {
  bool ClientCall(const std::string& host, uint16_t port, const std::string& request, std::string& response) {
    // 初始化网络库
    dkv::net::Init();
    // 创建连接
    int sock = dkv::net::Connect(host, port);
    if (sock < 0) {
      return false;
    }
    // 成功后发送请求数据
    dkv::net::SendAll(sock, request);
    // 接受响应
    bool ok = dkv::net::RecvLine(sock, response);
    // 关闭连接后清理资源返回整个链路完成
    dkv::net::Close(sock);
    dkv::net::Cleanup();
    return ok;
  }
}
// 示例处理： --host 127.0.0.1 --port 9201 put mykey myvalue
int main(int argc, char** argv) {
// 设置默认服务器地址为本地回环地址
// 设置默认端口为 9201
  std::string host = "127.0.0.1";
  uint16_t port = 9201;
  
  if (argc < 3) {
    // 参数解析错误：不够，打印错误日志表明标准
    std::cerr << "Usage: dkv_client [--host H] [--port P] put <key> <value>\n"
              << "       dkv_client [--host H] [--port P] get <key>\n"
              << "       dkv_client [--host H] [--port P] del <key>\n"
              << "       dkv_client [--host H] [--port P] route <key>\n";
    return 1;
  }

  int argi = 1;// 从1开始跳过程序名这一参数
  // 用于解析命令行中的可选参数(以--开头的参数),遇到非 -- 开头的参数就停止循环
  while (argi < argc && std::string(argv[argi]).rfind("--", 0) == 0) {
    std::string flag = argv[argi++];
    // 提取之后分析
    if (flag == "--host" && argi < argc) {// 确保还有下一个参数（argi < argc）
      host = argv[argi++];// 获取当前参数，然后 argi 指向下一个
    } else if (flag == "--port" && argi < argc) {
      port = static_cast<uint16_t>(std::stoul(argv[argi++]));
    }
  }
 // 如果解析完可选参数后没有剩余参数，说明缺少命令
  if (argi >= argc) {
    std::cerr << "Missing command\n";
    return 1;
  }

  std::string cmd = argv[argi++];// 获取命令
  dkv::Fields fields;            // 存储键值字段
  std::string op;                // 未使用的变量
  std::string line;              // 存储未编码的请求行

  if (cmd == "put") {
    if (argi + 1 >= argc) {// 确保至少还有两个参数（key 和 value）
      std::cerr << "put requires key value\n";
      return 1;
    }
    fields["key"] = argv[argi++];
    fields["value"] = argv[argi++];
    // 编码为协议格式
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
  if (!ClientCall(host, port, line, response)) {// 调用 ClientCall 发送请求并接收响应
    std::cerr << "RPC failed\n";
    return 1;
  }

  dkv::Fields resp_fields;
  std::string resp_op;
  // 解码服务器返回的响应行并提取操作码（如 "OK" 或 "ERROR"）和字段
  if (!dkv::DecodeLine(response, resp_op, resp_fields)) {
    std::cerr << "Bad response\n";
    return 1;
  }

  if (resp_op == "OK") {
    if (resp_fields.count("value")) {
      std::cout << resp_fields["value"] << "\n";   // get 命令返回 value
    } else {
      for (const auto& [k, v] : resp_fields) {     // 其他命令打印所有字段
        std::cout << k << "=" << v << "\n";
      }
    }
    return 0;
  }

  std::cerr << "Error: " << resp_fields["msg"] << "\n";
  return 1;
}
