# 三节点 DKV 集群启动脚本（作品集演示）
$root = Split-Path -Parent $PSScriptRoot
$bin = Join-Path $root "build\Release"
if (-not (Test-Path $bin)) { $bin = Join-Path $root "build" }

$server = Join-Path $bin "dkv_server.exe"
if (-not (Test-Path $server)) {
    Write-Host "请先编译: cmake -B build; cmake --build build --config Release"
    exit 1
}

$peers = "1:127.0.0.1:9101:9201,2:127.0.0.1:9102:9202,3:127.0.0.1:9103:9203"

Start-Process $server -ArgumentList "--node-id","1","--data","$root\data1","--peers",$peers,"--shards","8"
Start-Process $server -ArgumentList "--node-id","2","--data","$root\data2","--peers",$peers,"--shards","8"
Start-Process $server -ArgumentList "--node-id","3","--data","$root\data3","--peers",$peers,"--shards","8"

Write-Host "集群已启动。客户端示例:"
Write-Host "  dkv_client --port 9201 put hello world"
Write-Host "  dkv_client --port 9201 get hello"
