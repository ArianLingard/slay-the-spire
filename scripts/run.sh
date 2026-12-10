#!/usr/bin/env bash
# 在云桌面中运行示例程序
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
APPDIR="$ROOT/build-cocos/bin/SpireEchoes"

if [ ! -x "$APPDIR/SpireEchoes" ]; then
    echo "还没有编译，请先运行：$ROOT/build.sh" >&2
    exit 1
fi

# 默认使用云主机的 Xvfb 桌面；若没有显示服务则临时启动一个
if ! xdpyinfo >/dev/null 2>&1; then
    echo "未检测到 X 显示，启动 Xvfb :99 ..."
    Xvfb :99 -screen 0 1280x800x24 >/tmp/xvfb-cocos.log 2>&1 &
    sleep 2
    export DISPLAY=:99
fi

cd "$APPDIR"
exec ./SpireEchoes
