#!/usr/bin/env bash
# 在干净的 Ubuntu 24.04 云主机上从零搭建 cocos2d-x 3.17 开发环境
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
ENGINE="$ROOT/cocos2d-x-cocos2d-x-3.17.2"

echo "==> 1/5 安装系统依赖"
sudo apt-get update -o Acquire::ForceIPv4=true
sudo apt-get install -y -o Acquire::ForceIPv4=true --no-install-recommends \
    build-essential cmake unzip curl pkg-config \
    libx11-dev libxmu-dev libglu1-mesa-dev libgl2ps-dev libxi-dev \
    libzip-dev libpng-dev libfontconfig1-dev libsqlite3-dev libglew-dev \
    libssl-dev libglfw3-dev libopenal-dev libgtk-3-dev libxxf86vm-dev \
    libxrandr-dev libxinerama-dev libxcursor-dev libcurl4-openssl-dev \
    zlib1g-dev

echo "==> 2/5 下载 cocos2d-x 3.17.2 源码（约 77 MB）"
if [ ! -d "$ENGINE" ]; then
    curl -L --retry 3 -o "$ROOT/cocos2d-x-3.17.2.zip" \
        https://codeload.github.com/cocos2d/cocos2d-x/zip/refs/tags/cocos2d-x-3.17.2
    unzip -q "$ROOT/cocos2d-x-3.17.2.zip" -d "$ROOT"
fi

echo "==> 3/5 下载第三方预编译库（约 141 MB）"
if [ ! -d "$ENGINE/external/Box2D" ]; then
    curl -L --retry 3 -o "$ROOT/deps.zip" \
        https://github.com/cocos2d/cocos2d-x-3rd-party-libs-bin/archive/v3-deps-158.zip
    rm -rf /tmp/cocos-deps && mkdir -p /tmp/cocos-deps
    unzip -q "$ROOT/deps.zip" -d /tmp/cocos-deps
    cp -a /tmp/cocos-deps/cocos2d-x-3rd-party-libs-bin-3-deps-158/. "$ENGINE/external/"
    mkdir -p "$ENGINE/tools"
    rm -rf "$ENGINE/tools/fbx-conv"
    mv "$ENGINE/external/fbx-conv" "$ENGINE/tools/"
fi

echo "==> 4/5 应用 GCC 13 兼容补丁"
python3 - "$ENGINE" <<'PY'
import pathlib, sys
p = pathlib.Path(sys.argv[1]) / "cocos/base/allocator/CCAllocatorBase.h"
s = p.read_text()
if "#include <cstdint>" not in s:
    s = s.replace("#include <string>", "#include <string>\n#include <cstdint>", 1)
    p.write_text(s)
    print("patched:", p)
else:
    print("already patched:", p)
PY

echo "==> 5/5 编译"
"$ROOT/scripts/build.sh"

echo
echo "全部完成。运行：$ROOT/scripts/run.sh"
