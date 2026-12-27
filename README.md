# 尖塔余烬（Spire Echoes）

参考《杀戮尖塔》的联机卡组构筑冒险游戏（课程选题三）。基于 cocos2d-x 3.17.2、C++17，支持 Windows 与 Linux，单机完整冒险 + 局域网双人合作。

完整设计与代码说明见 [docs/project-report.md](docs/project-report.md)（对象职责、关键交互、规则状态、C++ 特性使用说明与答辩要点）。

## 开发环境与依赖版本

| 项目 | 版本 / 说明 |
| --- | --- |
| 语言标准 | 游戏代码 C++17（引擎源码 C++11） |
| 引擎 | cocos2d-x 3.17.2，第三方预编译库 v3-deps-158 |
| Linux | Ubuntu 24.04、GCC 13、CMake ≥ 3.6、OpenGL（无显示器时脚本自动使用 Xvfb :99） |
| Windows | Visual Studio 2026 Community（安装「使用 C++ 的桌面开发」）、CMake 4.3、Win32 |
| 字体资源 | `Resources/fonts/NotoSansSC-Regular.otf`（构建时随资源复制） |
| 逻辑测试 | 仅需 `g++`（C++17）与 `pthread`，不依赖引擎 |

引擎目录默认位于仓库根目录 `cocos2d-x-cocos2d-x-3.17.2/`（不纳入 git，由脚本下载）；也可用 `-DCOCOS2DX_ROOT=<引擎路径>` 指定。

## 构建步骤

### Linux

首次在新机器上先安装依赖、下载 cocos2d-x 3.17.2 与 v3-deps-158 预编译库并编译；之后更新代码只需重新编译。

```bash
./scripts/setup_from_scratch.sh   # 仅首次：apt 依赖、下载引擎与 3rd-party 库、编译
./scripts/build.sh                # 增量编译到 build-cocos/bin/SpireEchoes/SpireEchoes
./scripts/run.sh                  # 启动（无 X 显示时自动启动 Xvfb :99）
```

### Windows

把 cocos2d-x 3.17.2 与 v3-deps-158 依赖放入仓库根目录的 `cocos2d-x-cocos2d-x-3.17.2`（确保其下有 `cocos`、`cmake/Modules`、`external`）。在 Visual Studio 开发者 PowerShell 中进入仓库根目录：

```powershell
cmake -S . -B build-cocos/win32 -G "Visual Studio 18 2026" -A Win32
cmake --build build-cocos/win32 --config Release --target SpireEchoes --parallel 3
.\build-cocos\win32\bin\SpireEchoes\Release\SpireEchoes.exe
```

分发时保留同目录运行库与 `Resources/fonts`。联机两端必须使用同一提交编译出的同一版本。

## 启动方式与操作说明

### 主菜单

主菜单按钮依次为：开始单机游戏、地图沙盒、敌人图册、卡组图册、遗物图册、双人联机、退出游戏。

### 单机游戏

1. **开始单机游戏** 后选择「新游戏」或「继续之前游戏」。新游戏依次经过：选择英雄（五名预设英雄卡片：战士、护卫、武者、法师、猎人，可左右滚动；最右侧加号进入自定义英雄）→ 选择「主线 · 烬河渡口」或可游玩的沙盒地图→ 关卡地图。没有有效存档时「继续之前游戏」置灰。
2. **关卡地图** 可滚轮缩放、拖动空白处或方向键平移，「适应」显示全部。点击可进入的节点进入战斗、商店或直接通过宝箱/事件；已通过节点变暗；底部可「返回主菜单」。金色「当前关卡」标记上次进入的节点。
3. **战斗**：
   - 点击手牌选中（上抬并显示说明在牌组左侧），再点击敌人面板或英雄面板出牌；再点一次该牌取消选择。攻击牌点敌人；「防御」「急救」「重整旗鼓」可点自己或队友；「自在极意」需要本回合还有能量留存（打出后至少剩 1 点）。
   - 右上角显示敌人意图与状态，左侧为英雄血条、能量与状态；左上角为战斗日志；中央提示出牌结果与拒绝原因；底部显示抽牌堆/弃牌堆/消耗堆与「结束回合」按钮。
   - 「地图 MAP」可随时查看当前路线（只读，可缩放平移），「返回对局」回到原回合。
4. **结算与奖励**：胜利后显示回合数、出牌数、击败数、生命变化与金币；非最终关可在三张奖励牌中点击预选，再点「确认加入」领取一张（直接进入下一关会放弃未确认奖励）；精英/Boss 掉落遗物；「选择下一关」回到地图。失败或通关后可「重新开始」或「返回主菜单」。
5. **遗物**：战斗界面右上角显示已装备遗物按钮，点开「遗物图鉴」查看说明与来源；主菜单「遗物图册」列出全部 21 件遗物。
6. **存档**：只有一个自动存档槽，结算、确认奖励、商店购买后自动保存。Windows 默认 `%LOCALAPPDATA%\SpireEchoes\single_player.sav`；Linux 在 `~/.config/SpireEchoes/`（地图 `sandbox_maps.txt`、自定义卡组 `deck_library.txt` 也在同一目录）。战斗中退出会保留入场前进度。

### 图册与沙盒

- **敌人图册**：查看敌人生命上限与行动模式。
- **卡组图册**：26 张卡牌列表（点击看完整详情）；右侧「卡组」查看五套预设卡组与自定义卡组，可新建、编辑、删除自定义卡组。
- **遗物图册**：全部初始遗物与掉落遗物，点击查看类别、稀有度、触发优先级与说明。
- **地图沙盒**：新增/删除/查看地图；地图页拖放建点、拖线连接、同层换位，节点设置里选关卡模板（普通/精英/Boss 战、休息点、宝箱、特殊事件）、敌人阵容、宝箱模板与商店上架商品。地图是「起点 + 分层节点 + 相邻层有向边」的 DAG，自动保存到 `sandbox_maps.txt`。

## 双人联机准备步骤

两台电脑运行同一版本的 SpireEchoes（Windows 或 Linux 均可，可跨平台），连入同一可信局域网。

1. **查看房主 IP**：Windows 在 PowerShell 输入 `ipconfig` 看当前 Wi-Fi/以太网适配器的 IPv4；Linux 输入 `ip addr` 或 `hostname -I`（常见 192.168.x.x、10.x.x.x）。连不上的两台电脑先互 ping 一次。
2. **放行端口**：使用 TCP 37641，无需公网映射。Windows 弹出防火墙提示时仅对「专用网络」允许 `SpireEchoes.exe`；Linux 若开了 ufw，执行 `sudo ufw allow 37641/tcp`。跨平台时两端都要放行。
3. **建房/加入**：
   - 房主：主菜单 →「双人联机」→ 居中「创建房间」。
   - 队友：「双人联机」→「加入房间」，此时出现房主 IPv4（房间号）输入框（默认 `127.0.0.1`），填入房主 IP 后按 Enter 或点「加入」。同一台电脑开两个窗口测试保留 `127.0.0.1` 即可。
4. **选角与准备**：连接后进入与单机相同的横向英雄卡片界面，两名玩家可各选一名预设英雄（可选相同英雄）。提示依次为「请选择英雄」→「已选择「X」，请点击准备」→「已准备，等待队友准备」→ 双方准备后开始。
5. **选图与关卡**：双方准备后房主自动进入单机的「选择地图」界面，点击右上角「主线 · 烬河渡口」或选择下方可游玩的沙盒地图。地图会同步给队友；之后进入与单机相同的关卡地图，任一玩家点击可进入的节点决定下一站。
6. **战斗与奖励**：房主先行动，再轮到队友，然后敌人对两人行动。每人各自使用自己的手牌、能量、生命、护盾、牌组与遗物；选中「防御」「急救」「重整旗鼓」可点击自己或队友英雄面板施加；其他辅助牌只能点自己。非终关战斗胜利后每人必须从三张单机奖励牌中确认一张（不能跳过），双方都确认后进入下一关；终关（无后续节点）直接结算，不再发奖励牌。任一英雄倒下即失败。结算页提供「再来一局」（双方都点才回到选角）与「返回主菜单」。
7. **查看信息**：战斗中「遗物」打开单机同一张遗物图鉴页，按「房主/队友已装备」标注；「记录」翻页查看本章操作记录；「地图 MAP」查看当前地图。
8. **断线自动重连**：连接断开后保留游戏窗口，房主约 0.25 秒后恢复监听、队友约 2 秒后自动重连，失败会继续重试；首次建房或加入失败需手动重试。首次 TCP 连接失败时可直接修改房主 IPv4 再加入。房主统一执行游戏规则并向队友下发最新状态快照，未送达房主的点击需重做。关闭游戏或返回主菜单会释放房间，进度只在内存中保存。

更详细的联机核对、演示与协议说明见 [docs/lan-coop.md](docs/lan-coop.md)。

## 测试

```bash
./scripts/run_tests.sh        # 战斗逻辑测试：4057 项检查，不依赖引擎
./scripts/run_coop_tests.sh   # 联机逻辑与回环测试：回环端口 TCP 47641
```

`run_coop_tests.sh` 会用本机回环启动房主/客端两个 TCP 端点，验证快照同步、出牌确认、重复点击拦截与断线自动重连。也可以按脚本中的 `g++ -std=c++17 -IClasses ...` 命令手动编译运行。

## 目录结构

```
CMakeLists.txt
Classes/
  app/       AppDelegate：窗口、设计分辨率、启动主菜单
  combat/    战斗逻辑（不依赖引擎）：Combatant/Hero/Enemy 及敌人子类、Card 及卡牌子类、Deck、Battle、BattleLog、Relic/RelicManager
  run/       一局游戏：Run（进度、结算、商店、宝箱、存档）、HeroTemplate/hero_roster（5 名预设英雄）
  gallery/   图鉴数据：CardCatalog（26 张卡牌）、PresetDecks/DeckLibrary（预设与自定义卡组）
  sandbox/   沙盒数据：MapDef（分层 DAG 与节点）、MapLibrary（地图库/序列化）、EnemyCatalog（敌人图册）
  coop/      联机逻辑：coop_game（Game 阶段机）、view_codec（状态快照编解码）
  scenes/    SceneManager 与各场景（主菜单、单机入口、选角、自定义英雄、选图、关卡地图、战斗、商店、
             沙盒/地图编辑/节点编辑、敌人图册、卡组图册/卡组/自定义卡组、遗物图册、双人联机）
             lan_room.h：TCP 房间与协议；session：跨场景状态与当前 Run/Room
  ui/        通用控件（MenuButton、HpBar、CardView、TargetZone、TextInput、ScrollArea、
             HorizontalScrollArea、MapViewport、scene_widgets、ui_theme）与单机/联机共用组件
             （battle_layout、hero_card、reward_view、result_view、relic_view）
tests/       combat_test.cc（战斗逻辑测试）、coop_test.cc（联机测试）
proj.linux/  main.cc
compat/      glibc 兼容补丁（引擎预编译库所需符号）
Resources/   字体等资源
scripts/     构建、运行、环境重建与测试脚本
docs/        项目说明文档、联机说明、机制词典、阶段设计记录与代码规范
```

## 文档

- [docs/project-report.md](docs/project-report.md)：完整项目说明文档（架构、对象职责、关键交互、规则状态、C++ 特性使用说明）。
- [docs/lan-coop.md](docs/lan-coop.md)：双人联机准备、跨平台编译、结算演示、断线续玩与协议约定。
- [docs/glossary-and-mechanics.md](docs/glossary-and-mechanics.md)：名词与机制词典。
- [docs/phase2-1-code-requirements.md](docs/phase2-1-code-requirements.md)：分阶段代码记录（2.1–2.15）。
- [docs/sandbox-map-editor.md](docs/sandbox-map-editor.md)：沙盒地图编辑器说明。
- [docs/google-cpp-style-guide-mini.md](docs/google-cpp-style-guide-mini.md)：C++ 编码规范摘要。

## 阶段记录摘要

- **2.1–2.2**：最小回合制战斗 → 多敌人、多关卡、`Run` 与关卡地图。
- **2.3**：沙盒地图编辑器、敌人图册、先选英雄再选地图。
- **2.4–2.7**：五名预设英雄与自定义英雄、五套预设卡组与自定义卡组、26 张卡牌、8+ 种状态、横向英雄卡片。
- **2.8–2.9**：金币/商店/宝箱、遗物系统（21 件）、单机自动存档与「继续之前游戏」、战斗中地图与遗物图鉴。
- **2.10–2.12**：双人联机；改为复用单机规则与双座位 `Battle`，旧联机专用代码移出仓库。
- **2.13**：友军目标牌（防御/急救/重整旗鼓）、自在极意能量留存条件、主菜单遗物图册。
- **2.14**：联机地图改为房主在沙盒选图，关卡地图与地图查看复用单机场景。
- **2.15**：联机改为房主权威执行规则 + `ViewCodec` 状态快照同步 + 自动重连；联机界面全部复用单机共用组件；非终关强制确认奖励牌、终关直接结算。
