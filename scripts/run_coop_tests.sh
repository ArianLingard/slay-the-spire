#!/usr/bin/env bash
# 编译并运行双人联机逻辑与回环测试（不依赖 cocos2d-x；占用 TCP 37641）
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/build-tests"
mkdir -p "$OUT"

g++ -std=c++17 -Wall -Wextra -I"$ROOT/Classes" \
    "$ROOT/tests/coop_test.cc" "$ROOT"/Classes/coop/*.cc \
    "$ROOT"/Classes/combat/*.cc "$ROOT"/Classes/run/*.cc \
    "$ROOT"/Classes/sandbox/*.cc "$ROOT"/Classes/gallery/*.cc \
    -o "$OUT/coop_test" -lpthread
"$OUT/coop_test"
