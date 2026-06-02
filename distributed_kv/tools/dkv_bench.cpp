#include "dkv/lsm/lsm_engine.h"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <string>

int main() {
  auto dir = std::filesystem::temp_directory_path() / "dkv_bench";
  std::filesystem::remove_all(dir);
  dkv::LsmEngine engine(dir.string());
  if (!engine.Open()) {
    std::cerr << "open failed\n";
    return 1;
  }

  constexpr int N = 5000;
  auto t0 = std::chrono::steady_clock::now();
  for (int i = 0; i < N; ++i) {
    engine.Put("key" + std::to_string(i), "value" + std::to_string(i));
  }
  auto t1 = std::chrono::steady_clock::now();

  int hits = 0;
  for (int i = 0; i < N; ++i) {
    if (engine.Get("key" + std::to_string(i))) {
      ++hits;
    }
  }
  auto t2 = std::chrono::steady_clock::now();

  auto put_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count();
  auto get_ms = std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count();
  std::cout << "PUT " << N << " ops in " << put_ms << " ms\n";
  std::cout << "GET " << hits << "/" << N << " hits in " << get_ms << " ms\n";
  engine.Compact();
  return 0;
}
