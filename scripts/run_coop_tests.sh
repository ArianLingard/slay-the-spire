#!/usr/bin/env bash
# 编译并运行双人联机逻辑与回环测试（不依赖 cocos2d-x；占用 TCP 37641）
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/build-tests"
mkdir -p "$OUT"

g++ -std=c++17 -Wall -Wextra -I"$ROOT/Classes" \
    "$ROOT/tests/coop_test.cc" "$ROOT"/Classes/combat/hero.cc \
    "$ROOT"/Classes/combat/combatant.cc "$ROOT"/Classes/combat/relic.cc \
    "$ROOT"/Classes/combat/relic_manager.cc "$ROOT"/Classes/combat/battle_log.cc \
    -o "$OUT/coop_test" -lpthread
"$OUT/coop_test"
