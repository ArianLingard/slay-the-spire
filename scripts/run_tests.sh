#!/usr/bin/env bash
# 编译并运行战斗逻辑单元测试（不依赖 cocos2d-x，几秒即可完成）
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/build-tests"
mkdir -p "$OUT"

g++ -std=c++17 -Wall -Wextra -I"$ROOT/Classes" \
    "$ROOT/tests/combat_test.cc" "$ROOT"/Classes/combat/*.cc "$ROOT"/Classes/run/*.cc "$ROOT"/Classes/sandbox/*.cc "$ROOT"/Classes/gallery/*.cc \
    -o "$OUT/combat_test"
"$OUT/combat_test"
