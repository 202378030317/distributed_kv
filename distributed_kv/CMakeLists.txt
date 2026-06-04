cmake_minimum_required(VERSION 3.16)
project(DistributedKV VERSION 2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(DKV_USE_ETCD "Build with etcd HTTP client (cpp-httplib)" OFF)
option(DKV_BUILD_TESTS "Build unit tests" ON)
option(DKV_BUILD_BENCH "Build benchmark tool" ON)

find_package(Threads REQUIRED)

include(FetchContent)
if(DKV_USE_ETCD)
  FetchContent_Declare(
    httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG v0.15.3
  )
  FetchContent_MakeAvailable(httplib)
endif()

add_library(dkv_common STATIC src/common/codec.cpp)
target_include_directories(dkv_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

add_library(dkv_cache STATIC src/cache/lru_cache.cpp)
target_link_libraries(dkv_cache PUBLIC dkv_common)

add_library(dkv_lsm STATIC
  src/lsm/memtable.cpp
  src/lsm/wal.cpp
  src/lsm/bloom_filter.cpp
  src/lsm/sstable.cpp
  src/lsm/manifest.cpp
  src/lsm/compaction.cpp
  src/lsm/leveled_compaction.cpp
  src/lsm/checkpoint.cpp
  src/lsm/block_cache.cpp
  src/lsm/iterator.cpp
  src/lsm/lsm_engine.cpp
)
target_link_libraries(dkv_lsm PUBLIC dkv_common dkv_cache)

add_library(dkv_storage STATIC src/storage/mvcc.cpp)
target_link_libraries(dkv_storage PUBLIC dkv_lsm dkv_common)

add_library(dkv_raft STATIC
  src/raft/raft_log.cpp
  src/raft/raft_storage.cpp
  src/raft/raft_snapshot.cpp
  src/raft/raft_node.cpp
)
target_link_libraries(dkv_raft PUBLIC dkv_common dkv_storage Threads::Threads)

add_library(dkv_shard STATIC src/shard/consistent_hash.cpp)
target_link_libraries(dkv_shard PUBLIC dkv_common)

add_library(dkv_meta STATIC src/meta/meta_store.cpp src/meta/etcd_client.cpp)
target_link_libraries(dkv_meta PUBLIC dkv_common)
if(DKV_USE_ETCD)
  target_compile_definitions(dkv_meta PUBLIC DKV_HAS_ETCD=1)
  target_link_libraries(dkv_meta PUBLIC httplib::httplib)
endif()

add_library(dkv_kv STATIC
  src/kv/command.cpp
  src/kv/shard_node.cpp
  src/kv/cluster.cpp
)
target_link_libraries(dkv_kv PUBLIC dkv_raft dkv_storage dkv_cache dkv_shard dkv_meta)

add_library(dkv_rpc STATIC
  src/rpc/rpc_codec.cpp
  src/rpc/net_util.cpp
  src/rpc/connection_pool.cpp
  src/rpc/raft_transport.cpp
  src/rpc/rpc_server.cpp
)
target_link_libraries(dkv_rpc PUBLIC dkv_kv Threads::Threads)

add_executable(dkv_server apps/kv_server.cpp)
target_link_libraries(dkv_server PRIVATE dkv_rpc Threads::Threads)

add_executable(dkv_client apps/kv_client.cpp)
target_link_libraries(dkv_client PRIVATE dkv_rpc Threads::Threads)

if(DKV_BUILD_TESTS)
  add_executable(dkv_test test/dkv_test.cpp)
  target_link_libraries(dkv_test PRIVATE dkv_kv dkv_lsm dkv_cache dkv_shard dkv_storage)
endif()

if(DKV_BUILD_BENCH)
  add_executable(dkv_bench tools/dkv_bench.cpp)
  target_link_libraries(dkv_bench PRIVATE dkv_lsm)
endif()

if(WIN32)
  target_link_libraries(dkv_rpc PUBLIC ws2_32)
  target_link_libraries(dkv_server PRIVATE ws2_32)
  target_link_libraries(dkv_client PRIVATE ws2_32)
  if(TARGET dkv_test)
    target_link_libraries(dkv_test PRIVATE ws2_32)
  endif()
endif()

if(MSVC)
  target_compile_options(dkv_lsm PRIVATE /W4)
else()
  target_compile_options(dkv_lsm PRIVATE -Wall -Wextra)
endif()

enable_testing()
if(TARGET dkv_test)
  add_test(NAME dkv_unit COMMAND dkv_test)
endif()
