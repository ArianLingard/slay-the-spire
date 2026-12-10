#!/usr/bin/env bash
# 编译 Spire Echoes（cocos2d-x 3.17）
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ENGINE="$ROOT/cocos2d-x-cocos2d-x-3.17.2"
PROJECT="$ROOT"
BUILD="$ROOT/build-cocos"

if [ ! -d "$ENGINE/cocos" ]; then
    echo "找不到引擎：$ENGINE，请先运行 scripts/setup_from_scratch.sh" >&2
    exit 1
fi

# -no-pie     : 3.17 自带的 freetype 预编译库不是 PIC
# -fuse-ld=gold: 自带 FMOD .so 的 dynsym 格式较旧，binutils 2.42 的 ld 会拒绝
cmake -S "$PROJECT" -B "$BUILD" \
      -DCMAKE_BUILD_TYPE=Release \
      -DDEBUG_MODE=OFF \
      -DCMAKE_EXE_LINKER_FLAGS="-no-pie -fuse-ld=gold"

cmake --build "$BUILD" -j"$(nproc)"

echo
echo "编译完成：$BUILD/bin/SpireEchoes/SpireEchoes"
