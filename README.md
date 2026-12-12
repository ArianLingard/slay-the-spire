# 尖塔余烬 (Spire Echoes)

参考《杀戮尖塔》的联机卡组构筑冒险游戏（课程选题三），基于 cocos2d-x 3.17.2，C++17。

## 当前进度：第二阶段 2.1「最小战斗轮次」

在第一阶段菜单骨架上，实现了一场英雄对史莱姆的最小回合制战斗：

- 英雄：生命、能量、护盾、死亡判定；敌人：生命、攻击力、意图、行动、死亡判定。
- 卡组：初始牌组、抽牌堆 / 手牌 / 弃牌堆、抽牌（抽牌堆空时弃牌堆洗回）、出牌（校验回合、下标、能量，被拒绝时不消耗能量与卡牌）、出牌后进入弃牌堆。
- 卡牌：攻击牌（固定伤害）、防御牌（护盾）。
- 流程：开始 → 回合开始恢复能量并抽 5 张 → 出牌 → 结束回合 → 敌人行动 → 检查生命 → 下一回合或胜负结算。
- 出牌分两步：先点手牌使其进入「已选择、未打出」状态（金色边框、上抬），再点目标面板打出；攻击牌只能指向敌人，防御牌只能指向英雄，目标不合法时给出提示并保留选择。再点一次该牌取消选择。
- 界面：英雄与敌人同一水平线；血条上以灰色覆盖层显示护盾；敌人意图、手牌、右下角结束回合按钮、战斗日志、胜负覆盖层。
- 为便于测试，英雄生命 30，敌人生命 15。

### 战斗规则

- 伤害先由护盾吸收，剩余部分扣生命；生命不低于 0，护盾不为负。
- 护盾在其持有者自己的回合开始时清空；能量每回合回满，不累积。
- 敌人死亡立即胜利、不再行动；英雄死亡则失败。
- 洗牌使用带种子的 `std::mt19937`，同一种子结果一致。

详细设计见 `docs/phase2-1-code-requirements.md`。

## 第一阶段「菜单白板」

- 主菜单：标题、开始单机游戏、双人联机、游戏设置、退出游戏。
- 场景：主菜单、角色选择、游戏、设置、联机大厅（均为占位页面），场景间可切换，游戏场景可返回主菜单。

场景流转：

```
主菜单 ─开始单机游戏─> 角色选择 ─进入游戏─> 游戏场景
  │  └─双人联机──────> 联机大厅（占位）
  └────游戏设置──────> 设置（占位）
各页面均有「返回主菜单」；「退出游戏」关闭窗口。
```

## 开发环境

| 项目 | 版本 |
| --- | --- |
| 系统 | Ubuntu 24.04 |
| 编译器 | GCC 13（游戏代码 C++17，引擎 C++11） |
| 构建 | CMake ≥ 3.6 |
| 引擎 | cocos2d-x 3.17.2 + v3-deps-158 预编译库 |
| 图形 | OpenGL（云主机使用 Mesa llvmpipe + Xvfb） |

## 构建与运行

```bash
./scripts/setup_from_scratch.sh   # 首次：安装依赖、下载引擎、编译（约 10-20 分钟）
./scripts/build.sh                # 之后：增量编译
./scripts/run.sh                  # 运行（无显示服务时自动启动 Xvfb :99）
./scripts/run_tests.sh            # 战斗逻辑单元测试（不需要引擎，几秒完成）
```

可执行文件：`build-cocos/bin/SpireEchoes/SpireEchoes`，资源随构建复制到同目录的 `Resources/`。
引擎目录 `cocos2d-x-cocos2d-x-3.17.2/` 体积较大，不纳入 git，由脚本下载。
已有引擎时，可用 `-DCOCOS2DX_ROOT=<路径>` 指定。

## 目录结构

```
CMakeLists.txt
Classes/
  app/       AppDelegate：窗口、设计分辨率、启动主菜单
  combat/    战斗逻辑（不依赖 cocos2d-x）：Combatant→Hero/Enemy→Slime、Card→AttackCard/DefendCard、Deck、Battle、BattleLog
  scenes/    SceneManager（SceneId、CreateScene、GoTo、QuitGame）与各场景；GameScene 为战斗界面
  ui/        MenuButton、HpBar、CardView、TargetZone、scene_widgets（背景/标签/按钮辅助）、ui_theme（常量与配色）
tests/       combat_test.cc：战斗逻辑单元测试
proj.linux/  main.cc
compat/      glibc 兼容补丁（引擎预编译库所需符号）
Resources/   字体等资源
scripts/     构建、运行、环境重建脚本
docs/        设计文档与代码风格指南
```

## 设计要点（第一阶段）

- `scenes::SceneId` 枚举列出所有场景，`CreateScene` 是唯一的场景工厂，`GoTo` 负责带淡入淡出的切换。新增场景只需加枚举值与一个 `case`，菜单与按钮不直接依赖具体场景类。
- 场景与 `MenuButton` 用 `new (std::nothrow)` + `Init()` 两段式创建并交给 cocos2d-x 的引用计数管理，初始化失败返回 `nullptr`。
- 按钮点击回调为 `std::function<void()>`，使同一控件可用于任意跳转。
- 代码遵循 Google C++ Style Guide（`docs/google-cpp-style-guide-mini.md`）；重写引擎虚函数时保留引擎的命名。

## 后续阶段

回合制战斗、卡牌与效果结算、遗物、敌人意图、单机冒险流程、局域网双人联机，详见课程要求。
