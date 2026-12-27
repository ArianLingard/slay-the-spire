# 《尖塔余烬》（Spire Echoes）项目说明文档

> 课程选题三：联机卡组构筑冒险（参考《杀戮尖塔》）
>
> 适用版本：当前 `main` 分支代码（含双人联机权威房主同步、共用界面组件、沙盒地图与完整单机冒险）
>
> 读者：课程评审、答辩老师与项目维护者
>
> 配套文件：[README.md](../README.md)（开发环境、构建、启动与操作说明）、[docs/lan-coop.md](lan-coop.md)（联机步骤与核对）、[docs/glossary-and-mechanics.md](glossary-and-mechanics.md)（名词与机制词典）、[docs/phase2-1-code-requirements.md](phase2-1-code-requirements.md)（分阶段代码记录）

---

## 1. 项目概述

《尖塔余烬》是一款使用 C++17 与 cocos2d-x 3.17.2 开发的回合制卡牌构筑冒险游戏。玩家选择英雄、沿分支路线挑战敌人，在回合制战斗中打出卡牌、触发遗物、管理能量与牌堆，战后从三张奖励牌中选择一张扩充牌组，最终击败首领。游戏同时提供：

- **单机冒险**：五名预设英雄与自定义英雄、五套预设卡组与自定义卡组、26 张图鉴卡牌、20 件遗物（5 件初始遗物 + 15 件掉落遗物）、8 种敌人（含精英与 Boss）、沙盒地图与地图编辑器、商店、宝箱、自动存档与「继续之前游戏」。
- **双人联机合作**：Windows 与 Linux 可跨平台通过局域网 TCP 连接，房主创建房间、队友输入房主 IPv4 加入，各选一名英雄后共同游玩单机规则（双英雄 `combat::Battle`），支持整章推进、战后各自选牌、宝箱与遗物、断线自动重连与状态快照恢复。
- **图册与沙盒**：敌人图册、卡组图册（卡牌图鉴 + 预设/自定义卡组）、遗物图册、地图沙盒（拖放建点、拖线连接、同层换位、节点模板与敌人阵容、商店上架设置）。

### 1.1 与课程基础要求的对应

| 课程要求 | 实现情况 |
| --- | --- |
| 角色（至少 2 个，独立初始牌组与专属机制） | 5 名预设英雄：战士、护卫、武者、法师、猎人，各有独立初始卡组、初始遗物与策略定位；另有自定义英雄（名称、生命 20–200、能量 1–5、任意卡组）。 |
| 回合与出牌（抽牌堆/手牌/弃牌堆/能量/结束回合/洗牌，校验与反馈） | `combat::Deck` 管理四个牌堆，抽牌堆空时用带种子 `std::mt19937` 洗回弃牌堆；`Battle::TryPlayCard` 按固定顺序校验战斗状态、回合、手牌下标、目标、主动牌锁与能量，拒绝时不扣能量、不弃牌并写入 `last_message_` 供界面显示。 |
| 效果结算（伤害、护盾、中毒，顺序与日志） | `Combatant::ResolveDamage` 统一伤害管线；护盾先于生命、护盾在持有者回合开始清空、中毒期间每段攻击伤害减 2，中毒本身不扣血、灼烧每回合扣 2 血且持续 2 回合；`BattleLog` 按发生顺序记录关键事件。 |
| 遗物（至少 3 种，覆盖开战/出牌/回合结束时机，多遗物同时生效，结算规则） | `combat::Relic` 虚接口覆盖 `OnBattleStart`、`OnTurnStart`、`OnCardPlayed`、`OnTurnEnd`、`OnBattleWon`；20 件遗物带优先级数值，同一时机按优先级从小到大、同值按获得顺序触发。 |
| 敌人意图（至少 2 种普通敌人与 1 个首领，意图可查看与变化） | 史莱姆、小史莱姆、甲壳虫、洞穴蝙蝠、孢子花、半兽人（精英）、史莱姆之王、火龙（Boss）等；`Enemy::intent()` 显示下一行动与数值，甲壳虫半血后规划反扑、飞行怪每回合获得飞行层数；攻击打破飞行只眩晕并保留意图，冰冻或猎网取消意图时界面显示「意图：已取消」。 |
| 单机冒险（原创章节、分支、战斗、战后选牌、首领战、结算） | 「主线 · 烬河渡口」章节地图与沙盒地图均支持分支与多类型节点；战后三选一奖励牌进入后续牌组；提供角色选择、关卡进度、胜利/失败结算与自动存档。 |
| 双人联机合作（局域网建房/加入、准备、战斗） | `coop::Room` + `coop::Game` + `MultiplayerScene`：TCP 37641 建房/加入、选角准备、主线或沙盒选图、共享关卡地图、双英雄战斗、各自奖励与遗物、断线自动重连与状态快照同步。 |
| 加分项（联机整章、断线重连、测试、跨平台等） | 整章联机、自动重连、两个独立测试套件（4193 项战斗检查 + 6 行联机测试）、Windows/Linux 跨平台同协议、共用界面组件、规范提交历史。 |

---

## 2. 开发与运行环境

详细命令见 [README.md](../README.md)，这里只列版本摘要：

| 项目 | 版本 / 说明 |
| --- | --- |
| 语言标准 | 游戏代码 C++17（引擎源码 C++11） |
| 引擎 | cocos2d-x 3.17.2 + 第三方预编译库 v3-deps-158 |
| Linux | Ubuntu 24.04、GCC 13、CMake ≥ 3.6、OpenGL（云主机为 Mesa llvmpipe + Xvfb） |
| Windows | Visual Studio 2026 Community（C++ 桌面开发工具）、CMake 4.3、Win32 |
| 图形资源 | `Resources/fonts/NotoSansSC-Regular.otf` |
| 代码风格 | Google C++ Style Guide（见 `docs/google-cpp-style-guide-mini.md`），命名空间 `sts`，文件 `.cc/.h` |

---

## 3. 总体架构

项目按「纯逻辑层（不依赖 cocos2d-x，可单独编译测试）→ 场景与界面层（依赖 cocos2d-x）」分层：

```text
+--------------------------- 表现层（依赖 cocos2d-x） ---------------------------+
| scenes/  主菜单、单机入口、选角、自定义英雄、选图、关卡地图、战斗、商店、        |
|          沙盒/地图编辑/节点编辑、敌人图册、卡组图册/卡组/自定义卡组、遗物图册、  |
|          双人联机；scene_manager 负责 SceneId 工厂与 GoTo 切换；session 保存     |
|          跨场景选择、当前 Run 与当前联机 Room。                                  |
| ui/      可复用控件与共用组件：MenuButton、HpBar、CardView、TargetZone、          |
|          TextInput、ScrollArea/HorizontalScrollArea、MapViewport、scene_widgets、 |
|          ui_theme；共用组件 battle_layout / hero_card / reward_view /            |
|          result_view / relic_view（单机与联机共用同一套界面）。                  |
+----------------------------------+-----------------------------------------------+
                                   | 调用 EnterLevel / Settle / Buy
                                   | 调用 TryPlayCard / ChooseRedraw / EndPlayerTurn
                                   | 读取 hero() / enemies() / deck() / phase()
+----------------------------------v-----------------------------------------------+
| 逻辑层（纯 C++17，不依赖引擎）                                                   |
| combat/   Combatant → Hero / Enemy → 各敌人子类；Card → AttackCard /             |
|           DefendCard / EffectCard；Deck（四个牌堆）；Battle（单/双座位门面）；   |
|           BattleLog；Relic → 5 件初始遗物 + DropRelic；RelicManager。            |
| run/      Run（一局游戏：英雄、牌堆、地图副本、进度、商店、宝箱、存档）；        |
|           HeroTemplate / hero_roster（5 名预设英雄）；导出奖励、遗物、敌人构建。 |
| gallery/  CardCatalog（26 张卡牌数据）、PresetDecks/DeckLibrary（卡组存取）。    |
| sandbox/  MapDef（分层 DAG 与节点规则）、MapLibrary（地图库与序列化）、           |
|           EnemyCatalog（敌人图册）。                                             |
| coop/     Game（双人合作状态机，仅房主执行规则）、ViewCodec（状态快照编解码）。  |
+----------------------------------------------------------------------------------+
```

- **依赖方向**：`scenes`、`ui` 依赖 `combat/run/gallery/sandbox/coop`；逻辑层互不依赖 cocos2d-x，因此 `tests/combat_test.cc` 与 `tests/coop_test.cc` 可直接用 `g++` 编译运行。
- **联机网络层**：`scenes/lan_room.h` 只负责非阻塞 TCP 收发与协议状态机（Windows 用 Winsock，Linux 用 POSIX 套接字），`AppDelegate` 通过 Cocos 调度器在主线程每帧轮询当前房间，打开图鉴或切换地图时仍可收发消息。

---

## 4. 主要对象职责

| 对象 | 位置 | 职责与关键数据 |
| --- | --- | --- |
| `Combatant` | `combat/combatant.h/.cc` | 战斗单位抽象基类：生命、护盾、状态层数（力量、敏捷、易伤、虚弱、脆弱、中毒、灼烧、冰冻、眩晕、固守、专注、再生、荆棘、心流、闪避、无敌等）与 `ResolveDamage`/`GainBlock`/`Heal` 统一规则。 |
| `Hero` | `combat/hero.h/.cc` | 玩家角色：在 `Combatant` 上增加能量（回合开始回满、不累积），`CanAfford`、`OnTurnStart`（清盾/固守保留）。 |
| `Enemy` 及子类 | `combat/enemy.h/.cc` | 抽象敌人：`ChooseIntent`/`ExecuteIntent` 纯虚，`TakeTurn` 固定「中毒/灼烧结算 → 清盾 → 跳过判断 → 执行意图 → 再生」顺序；`OnIncomingAttack` 消耗飞行层，层数归零时眩晕但保留意图，只有 `BreakFlying()`（猎网）取消意图；`intent_cancelled()` 供界面显示「意图：已取消」。子类实现史莱姆、甲壳虫、蝙蝠、孢子花、半兽人、史莱姆之王、火龙等行为。 |
| `Card` 及子类 | `combat/card.h/.cc` | 抽象卡牌：`CardSpec` 描述费用、目标、数值、状态、缩放与条件；`AttackCard`/`DefendCard`/`EffectCard` 实现 `Play`、`Description`；`MakeCard(spec)` 工厂按数据建牌。 |
| `Deck` | `combat/deck.h/.cc` | 持有抽牌堆、手牌、弃牌堆、消耗堆（`std::vector<std::unique_ptr<Card>>`）；`Reset`/`Draw`/`PlayCard`/`RedrawCard`/`DiscardHand`；洗牌使用 `std::mt19937`。 |
| `BattleLog` | `combat/battle_log.h/.cc` | 只追加的事件日志，`Last(n)` 供界面显示最近几行，也是测试断言顺序的依据。 |
| `Battle` | `combat/battle.h/.cc` | 战斗门面：`BattlePhase` 状态机；单座位构造与双座位 `BattleHero` 构造共用同一套规则；`TryPlayCard`/`EndPlayerTurn`/`ChooseRedraw`/`awaiting_redraw`/`attack_locked` 均有座位版本（不传座位等价座位 0）；`summary(seat)` 供结算；`SetOnChanged` 通知界面。 |
| `Relic` / `RelicManager` | `combat/relic.h/.cc`、`relic_manager.h/.cc` | 遗物虚接口覆盖开战、回合开始、出牌、回合结束、战斗胜利；`RelicManager` 按 `priority` 稳定排序后依次派发；`StarterPool()`/`DropPool()` 提供图册数据。 |
| `Run` | `run/run.h/.cc` | 一局游戏：拥有英雄、牌组、地图副本、已过节点、金币、遗物管理器与存档；`RunState` 为 `kChoosingLevel/kInBattle/kWon/kLost`；`EnterLevel`/`Settle`/`TakeRewardCard`/`EnterShop`/`Buy`/`OpenChest`/`PassLevel`/`Checkpoint`/`Restore`。 |
| `HeroTemplate` / `hero_roster` | `run/hero_roster.h/.cc` | 5 个预设英雄的属性与卡组编号；`kHeroSlotCount = 5`；自定义英雄以 `card_ids` 覆盖 `deck_id`。 |
| `CardCatalog` | `gallery/card_catalog.h/.cc` | 26 张卡牌的只读数据表：id、类型、名称、费用、短描述、详情、效果数值与标记（如 `ally_target`、`requires_spare_energy`）；`ToCardSpec` 转成战斗用规格。 |
| `DeckLibrary` / `PresetDecks` | `gallery/deck_library.h/.cc` | 5 套预设卡组与自定义卡组（`deck_library.txt` 持久化，增删改）。 |
| `MapDef` / `MapLibrary` | `sandbox/map_def.h/.cc`、`map_library.h/.cc` | 地图是「起点 + 分层节点 + 相邻层有向边」的 DAG；节点类型含普通/精英/Boss 战、休息点（商店）、宝箱（旧地图兼容特殊事件）；`PlayProblem()` 校验可游玩性；`SerializeMap`/`Parse` 用于存盘与联机同步。 |
| `EnemyCatalog` | `sandbox/enemy_catalog.h/.cc` | 敌人图册、敌人卡组（预设阵容）与 `DescribeAction`。 |
| `coop::Game` | `coop/coop_game.h/.cc` | 双人合作纯逻辑状态机：`GamePhase` 为 `kLobby → kMapSelect → kMap → kBattle → kRewards（或直接 kMap）→ … → kVictory/kDefeat`；`Apply(seat, cmd)` 处理一字节指令，`SelectMap(map)` 选定主线或沙盒地图，`Refusal(seat)` 给出拒绝原因。 |
| `coop::ViewCodec` | `coop/view_codec.h` | 联机状态快照编解码：固定宽度大端字段，长度上限 4 MB；`Encode` 把房主 `Game` 序列化，`Decode` 解码到全新的 `Game` 后再整体替换，避免半截数据污染当前对局。 |
| `coop::Room` | `scenes/lan_room.h` | 局域网单队友 TCP 房间：非阻塞套接字、握手 H2/G2、心跳、请求/快照/确认协议、自动重连与状态版本号；对上层提供 `Open/Retry/Act/SelectMap/Poll/online/idle/can_retry/match/status/seat`。 |
| `SceneManager` / `session` | `scenes/scene_manager.*`、`session.*` | `SceneId` 枚举与 `CreateScene` 唯一工厂、`GoTo` 淡入淡出切换；`CurrentRun()`/`StartNewRun()`/`SaveProgress()`；`ActiveCoopRoom()` 共享当前联机房间。 |
| 场景 | `scenes/*_scene.*` | `GameScene` 战斗界面；`MultiplayerScene` 联机大厅/对局界面；`LevelMapScene`、`MapSelectScene` 单机与联机共用；`CharacterSelectScene` 选角；`SandboxScene`/`MapEditorScene`/`NodeEditorScene` 沙盒；`CardGalleryScene`/`DeckScene`/`CustomDeckScene`/`RelicGalleryScene`/`EnemyGalleryScene` 图册。 |
| 共用 UI 组件 | `ui/battle_layout.*`、`ui/hero_card.*`、`ui/reward_view.*`、`ui/result_view.*`、`ui/relic_view.*` | 战斗 HUD 位置与部件、英雄选择卡片、奖励选牌区、结算页、遗物按钮与遗物图鉴页；单机与联机调用同一份代码。 |

---

## 5. 关键交互

### 5.1 核心类关系（类图）

```text
                 +-------------------+
                 |    Combatant      |  抽象基类
                 | hp/block/状态...  |
                 | ResolveDamage()   |
                 +---------+---------+
                    ^             ^
        +-----------+             +------------+
        |                                        |
  +-----+-----+                          +-------+-------+
  |   Hero    |                          |     Enemy     | 抽象基类
  +-----------+                          +-------+-------+
                                                 ^
                             +---------+---------+---------+---------+
                             |         |         |         |         |
                           Slime   Shellback    Bat    Sporeling   Orc / Dragon ...

  +--------+    拥有     +--------+  使用   +--------+
  |  Run   |----------->|  Deck  |-------->|  Card  | 抽象基类
  |        |            +--------+         +---+----+
  |        |                                  ^
  |        |                    +-------------+-------------+
  |        |                    |             |             |
  |        |               AttackCard    DefendCard    EffectCard
  |        |
  |        |-----> RelicManager ----> Relic 抽象基类
  |        |                         ├─ EmberCharm / MoltenBadge / StarCrystal / ...
  |        |                         └─ DropRelic
  |        |-----> Battle（门面）----> BattleLog
  |        |           |
  +--------+           +----> BattleHero[0..1]（Hero*, Deck*, RelicManager*）
                              Enemy 列表

  +----------------+  持有  +----------------+  持有  +----------------+
  |  coop::Room    |------->|  coop::Game    |<-------| coop::ViewCodec|
  | TCP/协议/重连   |        | 阶段/双 Member | 编解码 |  快照序列化     |
  +----------------+        +----------------+        +----------------+
            ^                         ^
            | 读状态                   | 读 match()
  +----------------+        +-------------------+
  | MultiplayerScene|------>| MapSelectScene /  |
  | 大厅/战斗/奖励   |       | LevelMapScene     |
  +----------------+        +-------------------+
```

### 5.2 单机一次出牌（时序图）

```text
玩家           GameScene              Battle               Deck / Card / Enemy        RelicManager
 |  点击手牌       |                     |                        |                        |
 |--------------->| 记录 selected_index |                        |                        |
 |  点击目标面板   |                     |                        |                        |
 |--------------->| TryPlayCard(index,  |                        |                        |
 |                | target) ----------->| 校验顺序：结束/回合/重抽/下标/目标/锁/能量        |
 |                |                     |---- 非法: 写 last_message_，不扣能量不弃牌 ---->|
 |                |                     |---- 合法: 扣能量，Deck::PlayCard 结算效果 ------>|
 |                |                     |---- Card::Play -> Combatant::ResolveDamage --->|
 |                |                     |---- 触发遗物 OnCardPlayed ---------------------->|
 |                |                     |---- 移除死亡敌人、检查胜负、记录日志 ------------>|
 |                |<-- on_changed ------|                        |                        |
 |                | RequestRefresh -> Refresh() 重建面板/手牌/日志/提示                    |
```

### 5.3 双人联机请求与快照（时序图）

```text
队友(MultiplayerScene)       Room(客端)              Room(房主)              coop::Game(房主)
 | 点击出牌/结束回合           |                        |                        |
 |-- Act(cmd) ---------------->| 发送 Q+版本+阶段+cmd    |                        |
 |                             |----------------------->| 校验版本/阶段，Apply(1, cmd)
 |                             |                        |----------------------->|
 |                             |                        | 执行规则，++revision_    |
 |                             |                        | 编码快照 ViewCodec::Encode
 |                             |                        | 发送 A(接受)/R(拒绝)+版本+快照
 |                             |<-----------------------|                        |
 |                             | Decode 到新 Game 成功后替换 match_，清除 waiting_   |
 |<-- 每 50ms Poll 重建界面 ----|                        |                        |
 |                             |                        |                        |
 |  断线：约 2 秒后自动重连     |                        |  断线：约 0.25 秒后恢复监听
 |  发送 H2+原 session          |                        |  发送 H2+session
 |<-- G2+原 session ------------|------------------------|                        |
 |  发送 Q（空操作请求）-------->|                        | 收到 Q 即回 S+当前快照  |
 |<-- S+版本+完整快照 -----------|                        |                        |
```

说明：`Q` 携带客端看到的 `revision_` 与阶段；大厅、奖励、结算阶段的独立投票允许版本略有先后，战斗与选路的索引类操作必须对应房主当前视图，否则被拒绝并回滚为 `R` + 最新快照。客端同一时刻只允许一个未确认请求（`waiting_`），避免重复执行。

---

## 6. 规则与状态机

### 6.1 战斗状态机（`BattlePhase`）

```text
            Start()
 kSetup ──────────────> kPlayerTurn ──EndPlayerTurn(seat)──> 下一位存活座位
                             │                                   │
                             │  所有座位行动完                    │
                             v                                   │
                        kEnemyTurn ── 每个存活敌人 TakeTurn ─────┤
                             │                                   │
                             +──────> kPlayerTurn（下一轮）      │
                             │                                   │
  任意时刻任一方 hp <= 0 ────┴──────> kVictory / kDefeat <────────┘
```

- 单座位时 `EndPlayerTurn()` 直接进入敌人阶段；双座位时座位 0 结束行动后交给座位 1，座位 1 结束后所有敌人对存活英雄各行动一次，再进入下一轮。
- 每轮开始：清空上一轮护盾（固守保留）、能量回满、各自抽 5 张（受旧手札、星图卷等遗物影响可多抽）。
- 胜负：任一英雄倒下即 `kDefeat`；全部敌人被移除即 `kVictory`。死亡检查在每次伤害结算后立即执行。

### 6.2 出牌校验与结算顺序

`Battle::TryPlayCard(seat, index, target)` 固定按以下顺序检查，任一步失败都不修改战斗数据：

1. 战斗是否结束（`kBattleEnded`）→ 2. 是否轮到该座位（`kNotPlayerTurn`）→ 3. 是否等待重抽（`kAwaitingRedraw`）→ 4. 手牌下标是否有效（`kInvalidHandIndex`）→ 5. 目标侧是否匹配、敌人下标是否存在、辅助牌是否只能对自己/可对队友（`kInvalidTarget`）→ 6. 主动牌是否被冰冻/固守锁定（`kAttackLocked`）→ 7. 能量是否足够（`kNotEnoughEnergy`）→ 8. 特殊条件（如「自在极意」需要打出后至少剩 1 点能量，`kRequirementUnmet`）。

成功后：扣能量 → `Card::Play` 结算效果 → 触发遗物 `OnCardPlayed` → 移除死亡敌人 → 检查胜负 → 记录日志并回调 `on_changed`。

### 6.3 伤害、护盾与状态规则

`Combatant::ResolveDamage` 的管线：

```text
基础伤害
 + 攻击者力量
 + 攻击者专注（>0 时 +3）
 × 攻击者虚弱（×3/4，向下取整）
 × 目标易伤（×3/2，向下取整）
 + 目标眩晕（+2）
 - 攻击者中毒惩罚（-2，最低 0）
 - 目标伤害减免（消耗）
 → 飞行怪减半/破层（OnIncomingAttack）
 → 无敌归零
 → 目标闪避判定（直接闪开）
 → 护盾吸收（有闪避状态时护盾翻倍）
 → 剩余扣生命
 → 荆棘/藤甲反伤、反击虚弱
```

| 规则 | 说明 |
| --- | --- |
| 护盾清除时机 | 在持有者自己的回合开始时清空；「固守」保留剩余护盾到下一回合。 |
| 中毒 | 行动开始时消耗 1 层，当次行动每段攻击伤害减 2，最低为 0。叠加延长持续时间。中毒本身不扣生命，也不消耗护盾。 |
| 灼烧 | 行动开始扣 2 点生命，持续 2 回合；火属性攻击命中并造成掉血会使藤甲荆棘脱落。 |
| 冰冻 / 固守 | 英雄冰冻或固守时禁用红色主动牌，蓝/绿/灰牌仍可用；敌人冰冻或固守跳过下一次意图并在界面即时更新。 |
| 眩晕 | 目标受击时每段 +2 伤害，持续到其下一次行动结束；新施加的第一次跳过衰减。 |
| 心流 / 闪避 | 「自在极意」需打出后至少剩 1 点能量，给予 5 点护盾与心流；回合结束时心流必定生效，下个敌方回合完全闪避第一次攻击（不要求本回合不再出牌）。 |
| 飞行与意图取消 | 攻击打破飞行（层数归零）只眩晕并保留意图；只有「猎网」清除飞行时同时眩晕并取消当前意图；被冰冻或猎网取消意图的敌人在面板显示「意图：已取消（冰冻/被击落）」。 |
| 宝箱遗物 | 木宝箱随机掉落普通遗物、铁宝箱稀有遗物、金宝箱传说遗物（只从同档次的未获得遗物中随机抽取）；金币分别为 3–6 / 6–10 / 10–16。 |
| 商店 | 可用金币购买药水或卡牌；「血之契约」上架价格为 10 金币，卡牌费用为 0（消耗牌，回复上回合实际失血）。 |
| 遗物结算 | `RelicManager` 按 `priority` 稳定排序（同值按获得顺序）依次触发同一时机的全部遗物。 |
| 战后奖励 | 单机胜利后展示 3 张奖励牌，预选后确认加入牌组（消耗牌不进奖励池）；联机非终关必须确认一张，终关直接结算。 |

### 6.4 单机一局（`RunState`）

```text
 kChoosingLevel ──EnterLevel(战斗)──> kInBattle ──Settle──> kChoosingLevel
       │                                 │
       ├──EnterShop/Buy/LeaveShop         ├── 最后关卡胜利 / 失败 ──> kWon / kLost
       ├──OpenChest / PassLevel           │
       └──Checkpoint 写 single_player.sav ┘
```

- 英雄生命、金币、卡组与遗物跨关卡保留；护盾、能量、手牌只属于单场战斗。
- 存档为单槽自动存档：进入战斗前、确认奖励、商店购买、开宝箱后更新；战斗中退出回到开战前快照。

### 6.5 双人联机状态机

**`coop::Game` 阶段**：

```text
 kLobby ──双方选英雄并准备──> kMapSelect ──房主 SelectMap──> kMap
   ^                                                         │ 任一玩家点节点
   │                                                         v
   │                                                      kBattle ──胜利且有后续──> kRewards ──双方各确认一张──> kMap
   │                                                         │                              │
   │                                                         └─ 胜利且无后续 ──> kVictory    └─ 完成本关
   │                                                         └─ 任一英雄倒下 ──> kDefeat
   └──────────────── 双方都按「再来一局」(N) 并 Reset ───────────┘
```

- 指令编码：大厅 `'1'..'5'` 选英雄、`R` 准备；地图 `a`..`z` 选 `available_levels()` 第 0..25 项（`Game::LevelCommand`）；战斗 `E` 结束行动、`128 + 手牌槽 × 4 + 目标序号` 出牌（攻击牌目标为敌人序号，辅助牌为目标英雄座位 0/1）、`168 + 手牌槽` 重抽；奖励 `X/Y/Z` 选 0..2；结算 `N` 同意再战。
- 联机规则全部复用单机：初始卡组/遗物用 `run::MakeStarterCards`/`MakeStarterRelic`，敌人用 `run::BuildEnemies`，奖励用 `run::RollRewardCards`，遗物掉落用 `run::AwardRelic`，金币用 `run::GoldForNode`，战斗直接用双座位 `combat::Battle`。

**`Room` 状态机**：

```text
 kIdle ──Open(host)──> kListening ──accept──> kHello ──H2/G2──> kOnline
   │                   │                        │                 │
   │                   └──Open(guest)──> kConnecting ──connect──> kHello ──G2──> kSync ──S 快照──> kOnline
   │                                                                    │
   └──────────── Retry()（自动或按钮）<── kClosed <── 超时/断开/协议错误/Decode 失败
```

- 协议：房主 `H2 + 4 字节 session`，客端 `G2 + 4 字节 session`（0 表示新房间）；之后房主主动同步 `S`、请求 `Q + 版本 + 阶段 + cmd`、应答 `A`（接受）/`R`（拒绝）均携带 `版本 + 4 字节长度 + ViewCodec 快照`；`.` 为心跳（约 1 秒一次）。
- 超时：连接/握手 10 秒、快照接收 30 秒、8 秒无响应暂停本地操作、12 秒无数据断开；断线后房主约 0.25 秒、队友约 2 秒自动尝试重连，首次建房或加入失败需手动重试，首次 TCP 连接失败后可修改房主 IPv4。
- `ViewCodec` 仅编解码展示所需字段：阶段、金币、地图、已选/已过节点、双方 Member（英雄属性、牌堆、遗物、奖励）、敌人展示状态、日志与操作记录；解码端不运行任何随机数、敌人 AI 或遗物触发，敌人以展示对象存在，行为永不被调用。

---

## 7. C++ 特性的使用（答辩重点）

本项目使用了多项 C++ 特性，下面列出 7 项最核心的，说明使用场景、为什么使用以及解决的设计问题。

### 7.1 类与继承、多态（`virtual`/`override`/`final`）

- **使用场景**：`Combatant → Hero / Enemy → Slime / Shellback / Bat / ...`（`Classes/combat/combatant.h`、`enemy.h`），`Card → AttackCard / DefendCard / EffectCard`（`Classes/combat/card.h`），`Relic → EmberCharm / MoltenBadge / ... / DropRelic`（`Classes/combat/relic.h`）。
- **为什么用**：战斗规则只写一份。`Battle` 通过 `Combatant&`、`Enemy&`、`Card&`、`Relic&` 驱动对象，伤害管线、回合流程与遗物派发不需要知道具体类型。
- **解决的设计问题**：避免在每个结算处写 `if (kind == ...)` 分支；新增敌人或卡牌只需新增子类/数据项，不改 `Battle`、`Deck` 和 `RelicManager`；同时用 `final` 明确叶子类、`override` 让编译器检查签名。

### 7.2 STL 容器与智能指针

- **使用场景**：`Deck` 用 `std::vector<std::unique_ptr<Card>>` 管理抽牌堆、手牌、弃牌堆、消耗堆（`Classes/combat/deck.h`）；`Battle` 用 `std::vector<std::unique_ptr<Enemy>>` 持有敌人并用 `std::stable_partition` 移除死亡敌人；`std::optional<std::size_t>` 表示「当前没有选中的手牌」（`game_scene.h`）；`std::mt19937` + `std::shuffle` 实现可复现洗牌；`std::shared_ptr<run::Run>` 让场景在切换动画期间仍持有旧 Run；`std::array` 存放两个座位。
- **为什么用**：单一所有权由 `unique_ptr` 表达并随容器析构自动释放，避免手写 `new/delete`；`optional` 把「空」变成类型状态；固定种子随机数保证测试与联机结果可复现。
- **解决的设计问题**：内存所有权清晰、无泄漏；卡牌/敌人增删安全；界面与逻辑可共享 Run 生命周期而不悬垂。

### 7.3 函数对象与 Lambda（`std::function`）

- **使用场景**：`Battle::SetOnChanged(std::function<void()>)`（`Classes/combat/battle.h`）；`MenuButton` 的点击回调（`ui/menu_button.h`）；`ui/reward_view.h`、`ui/result_view.h` 把「点击预选 / 确认加入 / 再来一局」作为回调传给共用组件；`ui/battle_layout.cc` 的 `BuildEnemyRow` 回调点击的敌人序号。
- **为什么用**：逻辑层与界面层解耦，`Battle` 不需要继承或包含界面类；共用组件只负责画界面，行为由调用方注入，因此单机与联机可复用同一组件而动作不同（如联机确认发网络指令）。
- **解决的设计问题**：消除大量针对不同场景的回调类；界面刷新只在状态变化时由 `std::function` 触发，避免轮询整棵节点树。

### 7.4 强类型枚举（`enum class`）

- **使用场景**：`BattlePhase`、`PlayResult`、`CardKind`、`TargetSide`、`TargetScope`（`combat/`）；`RunState`（`run/run.h`）；`GamePhase`（`coop/coop_game.h`）；`Room::State`（`scenes/lan_room.h`）；`SceneId`（`scenes/scene_manager.h`）。
- **为什么用**：状态与结果用有限枚举表达，编译器阻止不同枚举间隐式转换和整数误用。
- **解决的设计问题**：替代裸 `int` 状态码，使 `switch` 能配合 `-Wswitch` 检查遗漏分支，状态机流转一目了然，也方便测试断言。

### 7.5 模板、折叠表达式与异常处理（C++17）

- **使用场景**：`coop::ViewCodec`（`Classes/coop/view_codec.h`）中 `template <class... T> void Fields(T&... v) { (Field(v), ...); }` 用 C++17 折叠表达式一次写入/读取任意数量字段；`template <class T, class F> void List(std::vector<T>& items, int limit, F visit)` 统一处理变长列表并做上限检查；`Check(bool)` 在数据非法时抛出 `std::runtime_error`，`Decode` 用 `try/catch (const std::exception&)` 返回 `false`。
- **为什么用**：快照包含数十个字段，模板 + 折叠表达式让同一段代码既能编码也能解码，减少重复；长度、枚举范围、数值约束集中在 `Check`。
- **解决的设计问题**：恶意或损坏的联机数据不会导致越界读取或半更新状态；解码先写入全新 `Game`，全部校验通过后才 `std::move` 替换，保证异常安全；同时避免手写几十行对称的序列化/反序列化代码。

### 7.6 移动语义与 RAII

- **使用场景**：`ViewCodec::Encode` 返回 `std::move(writer.data_)`；`Decode` 用 `target = std::move(fresh)`；`Room::match_` 与 `Game` 的默认移动构造；`Battle`、`Deck` 禁止拷贝（`= delete`）；场景使用 `new (std::nothrow)` + `Init()` 两段式创建并交给 `autorelease()`；`Room` 析构时关闭套接字并 `WSACleanup`。
- **为什么用**：大对象（快照字符串、`Game` 状态）传递时不复制；资源在析构时确定释放；禁止拷贝避免两个对象共享同一组 `unique_ptr` 或同一副牌。
- **解决的设计问题**：减少无谓拷贝、避免浅拷贝导致的双重释放；异常或提前返回时仍能正确清理。

### 7.7 友元与封装（`friend class ViewCodec`）

- **使用场景**：`Battle`、`Combatant`、`Hero`、`Enemy`、`Deck`、`BattleLog`、`coop::Game` 把 `coop::ViewCodec` 声明为友元，只允许它访问私有字段做快照编解码。
- **为什么用**：规则类保持私有封装，界面只能通过只读接口访问；联机快照需要精确读取全部展示状态，又不想为此给每个字段增加公有 getter/setter。
- **解决的设计问题**：在不破坏封装的前提下支持高效快照，同时把「谁能读写内部状态」限定在一个明确类中，便于审计。

> 其他：`const` 正确性贯穿只读接口；`std::optional`、`std::array`、`std::min/max`、`std::stable_sort`、范围 `for`、lambda 捕获与 `std::string` 值语义广泛使用；条件编译 `#ifdef _WIN32` 统一 Winsock/POSIX 套接字。

---

## 8. 联机架构设计要点

1. **权威房主**：只有房主执行 `coop::Game::Apply(0, cmd)`（选英雄、准备、战斗、选路、奖励、再战），队友的 `Game` 只保存房主下发的展示快照。随机数只在房主推进，彻底消除双端随机不一致。
2. **状态版本与请求校验**：房主每次成功执行后 `++revision_`；`Q` 携带客端版本与阶段。大厅/奖励/结算的独立投票允许旧版本到达，战斗和选路的索引必须匹配当前版本，防止过期点击作用到新状态。
3. **快照原子替换**：`ViewCodec::Decode` 失败不会污染当前 `Game`；`Room` 收到损坏数据时断开并进入自动重连，重连后房主直接下发最新快照。
4. **自动重连**：`Room::Poll` 在 `kClosed` 时按 `retry_delay_` 自动调用 `Retry()`；保留原 `session_`，握手时校验 `G2` 中的会话号，原队友可无缝恢复；新加入的客端必须使用 0 会话号。
5. **界面完全复用单机**：`ui/battle_layout`（战斗 HUD）、`ui/hero_card`（选角卡片）、`ui/reward_view`（奖励选牌区）、`ui/result_view`（结算页）、`ui/relic_view`（遗物图鉴）由单机与联机共用；`MapSelectScene::CreateCoop()` 与 `LevelMapScene::CreateCoop()/CreateCoopPreview()` 复用单机地图场景。`MultiplayerScene` 只保留房间入口、网络状态、提示文字与联机操作记录翻页。
6. **跨平台**：`lan_room.h` 用 `#ifdef _WIN32` 选择 Winsock/POSIX 接口，协议、端口（TCP 37641）与字节序一致，Windows 与 Linux 可互相建房/加入。

---

## 9. 测试与验证

两个测试套件都不依赖 cocos2d-x，可在几秒内完成：

| 测试 | 文件 | 内容 | 当前结果 |
| --- | --- | --- | --- |
| 战斗逻辑测试 | `tests/combat_test.cc` | 伤害/护盾管线顺序、状态计时、遗物触发与优先级、奖励/金币、卡牌特殊效果、多敌人、飞行与意图取消、宝箱遗物档次、商店商品、友军目标牌、自在极意能量条件等 | 4193 项检查，0 失败 |
| 联机测试 | `tests/coop_test.cc` | 联机复用单机规则（五英雄、26 卡、地图、战斗、奖励、遗物）、宝箱/失败/再战、大厅选角与准备、防御/急救对队友、两个本机 TCP 端点同步、单请求限制、队友出牌确认与重复点击拦截、战斗断线自动重连与快照一致、无效请求拒绝 | 6 行 PASS（Windows 本机回环） |

运行方式：

```bash
./scripts/run_tests.sh        # 战斗逻辑测试
./scripts/run_coop_tests.sh   # 联机逻辑与回环测试（占用 TCP 47641）
```

界面层在云主机上用 `g++ -fsyntax-only` 做了语法检查；完整可执行程序需在本地 Windows/Linux 按 README 构建后运行。代码格式与命名遵循 Google C++ Style Guide：类型用大驼峰、函数与变量用小驼峰、成员变量带尾下划线、`override` 不写 `virtual`、复杂规则处有中文注释说明。

---

## 10. 加分项与答辩演示建议

- **功能扩展**：整章联机、断线自动重连与状态快照、自定义英雄与卡组、沙盒地图编辑器、遗物图册、商店、宝箱、自动存档。
- **代码质量**：逻辑与表现分层、纯逻辑独立测试（战斗检查与联机回环）、`ViewCodec` 异常安全解码、共用界面组件消除重复。
- **协作与工程实践**：CMake 跨平台构建、`scripts/setup_from_scratch.sh` 可复现环境、按模块提交的 git 历史（`git log --oneline` 可核查）。
- **体验与平台**：Windows 与 Linux 同协议联机；界面提示统一（选中牌说明在手牌左侧、点击敌人/英雄直接出牌、奖励预选与确认）。

答辩可现场演示：

1. 单机：选英雄 → 选地图 → 战斗出牌（选牌后点敌人/队友）→ 胜利结算 → 预选奖励牌并确认 → 打开地图查看 → 商店/宝箱。
2. 联机：两个窗口（127.0.0.1）或两台机器：创建房间/加入 → 选角准备 → 房主选主线或可玩的沙盒地图 → 关卡地图 → 战斗中一人出牌另一人看到同步 → 战后各自选牌 → 拔网线/关闭网络几秒观察自动重连与状态一致。
3. 代码讲解：`Battle::TryPlayCard` 校验顺序、`Combatant::ResolveDamage` 管线、`RelicManager` 优先级排序、`coop::Game` 阶段机、`ViewCodec` 模板折叠表达式与异常处理、共用 UI 组件注入回调。

---

## 11. 已知限制

- 联机只面向可信局域网，无账号认证、无跨进程存档恢复、两端必须使用同一版本编译。
- 联机进度保存在房间内存中，关闭游戏或返回主菜单会释放房间；断线时未送达房主的点击需要重做。
- 商店/休息点、宝箱（旧地图兼容特殊事件）的交互规则相对简单；部分状态与旧版条件牌只保留底层机制而不在卡池出现。
- 卡牌升级、药水、多存档槽、战斗中逐回合存档尚未实现。
- 云主机无法链接/运行 cocos2d-x 图形程序，界面效果需在本地构建验证。

---

## 12. 文档索引

| 文档 | 内容 |
| --- | --- |
| [README.md](../README.md) | 开发环境、依赖版本、构建步骤、启动方式、操作说明、联机准备步骤、测试与目录结构 |
| [docs/lan-coop.md](lan-coop.md) | 双人联机准备、跨平台编译、结算演示、断线续玩、协议约定与独立测试 |
| [docs/glossary-and-mechanics.md](glossary-and-mechanics.md) | 名词与机制词典（英雄、卡牌、战斗规则、状态、地图、图册、存档） |
| [docs/phase2-1-code-requirements.md](phase2-1-code-requirements.md) | 分阶段代码记录与对象/算法细节 |
| [docs/hero-system.md](hero-system.md)、[docs/phase2-4-heroes-decks.md](phase2-4-heroes-decks.md)、[docs/phase2-5-hero-selection.md](phase2-5-hero-selection.md)、[docs/phase2-7-cards-heroes.md](phase2-7-cards-heroes.md) | 英雄、卡组、选角与卡牌重做的历史设计记录 |
| [docs/sandbox-map-editor.md](sandbox-map-editor.md) | 沙盒地图编辑器使用说明 |
| [docs/google-cpp-style-guide-mini.md](google-cpp-style-guide-mini.md) | 项目采用的 C++ 编码规范摘要 |
