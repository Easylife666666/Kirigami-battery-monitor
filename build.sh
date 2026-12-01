#!/usr/bin/env bash
# 一键编译：./build.sh
set -euo pipefail
cd "$(dirname "$0")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
# 若采集器正在运行旧二进制，先解除旧链接避免 ETXTBSY
rm -f build/battery-monitor
cmake --build build -j"$(nproc)"
echo
echo "编译完成：$(pwd)/build/battery-monitor"
