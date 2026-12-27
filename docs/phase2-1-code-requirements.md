# 杀戮尖塔项目文档

> 本文说明第二阶段各小阶段的代码：谁是一个对象、对象内部封装什么数据与函数、函数用什么算法、类之间如何继承与多态协作。
> - 2.1 最小轮次模板：一个英雄 + 一个敌人 + 两种卡牌 + 一个回合循环。
> - 2.2 完整多关卡战斗流程：在 2.1 之上扩展为多敌人、多关卡，英雄生命与卡组跨关卡保留。
> - 2.3 沙盒系统：地图沙盒（地图是以「起点」为唯一源点、只连相邻层的分层有向无环图，每个关卡可设置模板与敌人）、敌人图册，以及进入游戏后「先选英雄、再选地图」。
> - 2.4–2.7 卡牌与英雄：图鉴卡牌与 4 套预设卡组、自定义卡组；状态系统（易伤、虚弱、中毒、灼烧、冰冻、眩晕、固守、专注、心流、荆棘等）；四名预设英雄与自定义英雄；敌人图册扩充到 7 种；沙盒地图编辑器改为拖放建点、拖线连接、同层换位。
> - 2.8 闯关精进：选中卡牌在卡组页显示注释，恢复牌与装备牌两种新类别（2.9 已并入技能、消耗）；敌人分杂鱼怪、普通怪、精英怪、Boss怪四种标签并调整数值；战斗胜利后按标签发金币、给 3 张新卡可选，商店（原休息点）可用金币买补给；新增 3 张卡牌、猎人英雄，狂袭降为 1 费。
> - 2.9 遗物与存档（现状）：卡牌改为主动（红）、被动（蓝）、技能（绿）、消耗（灰）四类；中毒、冰冻、固守不再跳过英雄回合；遗物系统（5 件初始遗物、15 件掉落遗物）、宝箱、商店上架设置；单机自动存档与「继续之前游戏」；战斗中可查看地图与遗物图鉴。
> - 2.10 双人联机（Windows 与 Linux，可跨平台）：局域网 TCP 双人合作章节「烬河远征」，房主建房、队友加入，各选战士/护卫/刺客并同步出牌；五战路线与分支、各自开箱选遗物、营地奖励、双方再战与断线重放恢复（`Classes/scenes/coop_match.h`、`lan_room.h`、`multiplayer_scene.cc`）。单机新增主线「第一章 · 烬河渡口」（`MapLibrary::CreateChapter`）；甲壳虫半血反扑；战后推荐同时受职业偏好和已装备遗物影响；遗物图鉴显示本场触发记录。联机两端可用 Windows 或 Linux 任意组合，单机之外的功能不读取单机存档和沙盒地图。文中凡标注「（2.2）」「（2.3）」「（2.7）」等的是该阶段新增或改动的部分。
> - 2.16 机制修订（现状）：飞行怪被攻击打破飞行（层数归零）只进入眩晕、保留当前意图，只有猎网（`Enemy::BreakFlying`）清除飞行并取消意图；敌人意图被冰冻或被猎网取消时，界面通过 `Enemy::intent_cancelled()` 显示「意图：已取消（冰冻/被击落）」。自在极意只保留「打出后至少剩 1 点能量」的使用条件，心流不再要求「本回合不再出牌」，回合结束时必定生效。木/铁/金宝箱分别只从普通/稀有/传说档次的未获得遗物中随机抽取（`run::ChestRelicRarity`、`AwardRelic(..., rarity)`）。删除遗物「淬毒獠牙」（遗物共 20 件：5 初始 + 15 掉落；`RelicId` 3 保留不复用）。「血之契约」改为 0 费并加入商店（`ShopItem::kBloodPact = 7`，10 金币，`ShopStock` 扩为 8 位，旧地图缺位补为上架）。
> - 2.15 联机权威同步（2.15 起）：联机改为「房主统一执行规则，队友只接收状态快照」：`coop::ViewCodec`（`coop/view_codec.h`）用 C++17 折叠表达式与模板做固定宽度大端编解码，解码到全新 `Game` 成功后才整体替换；`Room` 协议升级为 H2/G2 握手、`Q` 请求（带版本与阶段）、`S` 主动同步、`A/R` 接受或拒绝 + 快照，断线后房主约 0.25 秒、队友约 2 秒自动重连并直接下发最新快照；联机非终关必须确认一张奖励牌（终关无后续节点时直接结算），结算页新增「返回主菜单」。
> - 2.14 联机地图复用单机（2.14 起）：删除联机专用地图界面与硬编码章节；双方准备后进入 `kMapSelect`，房主用 `MapSelectScene::CreateCoop()`（单机沙盒选图界面）选图，`Room::SelectMap` 把地图序列化后同步并记入操作记录；关卡选择与「地图 MAP」查看使用 `LevelMapScene::CreateCoop()` / `CreateCoopPreview()` 复用单机地图场景，联机只有地图阶段指令 `a`..`z`（`Game::LevelCommand`）和地图消息 `M`。
> - 2.13 规则修订：联机里蓝卡「防御」、绿卡「急救」「重整旗鼓」可点击队友英雄施加给队友，其他辅助牌仍只能对自己使用（`CardSpec::ally_target`、`Target::OnHero(seat)`）；蓝卡「自在极意」新增使用条件——本回合必须有能量留存，打出后至少剩 1 点（`CardSpec::requires_spare_energy`、`PlayResult::kRequirementUnmet`）；主菜单新增「遗物图册」（`scenes/relic_gallery_scene`，展示 `combat::StarterPool()` 与 `DropPool()` 共 20 件遗物），删去「游戏设置」入口。
> - 2.12 联机复用单机：联机不再使用专用章节与规则，改为两名英雄共玩单机主线第一章：地图、26 张卡牌、敌人、战斗结算、奖励牌、遗物掉落、初始卡组与遗物全部调用单机代码，`combat::Battle` 扩展为双座位（各自手牌、能量、遗物、回合），`Enemy::TakeTurn` 接受全体英雄。旧联机代码留存在不提交的 archive/coop-legacy/。
> - 2.11 规则修订：联机岔路自由选路；洞穴蝙蝠、孢子花改为普通怪；毒刃改名「巫毒」（2伤×n 中毒）；中毒改为每回合攻击 -2、持续 2 回合，灼烧改为每回合扣 2 血、持续 2 回合；飞行怪改为每回合获得飞行层数，每次受攻击伤害减半并消耗 1 层，归零即失去飞行、眩晕并打断意图（蝙蝠 1 层，火龙 3 层）；猎网改为 1 费灰色消耗牌，可在商店购买，效果为清空飞行怪的飞行状态；猎人卡组中的猎网换成巫毒；刺客改为武者（70 血，5 打击 3 防御 七伤拳 自在极意），专属遗物改为「气沉丹田」（剩余能量下回合转为 2 倍力量）。
> 代码标准与命名遵循 `AGENTS.md` 指向的 Google C++ Style Guide（C++17）。所有新代码放在 `sts` 命名空间下，文件后缀 `.cc`/`.h`。

---

## 1. 分层与总体思路

战斗逻辑与界面严格分成两层，中间只通过一个 `Battle` 门面对象交互：

```
+---------------------------  表现层（依赖 cocos2d-x）  ---------------------------+
|  scenes/game_scene   战斗界面：血条、能量、状态、手牌、意图、日志、结束回合按钮 |
|  ui/hp_bar、card_view、target_zone   血条、卡牌图、目标区                       |
|  scenes/level_map_scene  关卡地图：显示流程、选择进入的关卡                     |
|  scenes/sandbox_scene、map_editor_scene、node_editor_scene  沙盒三级页面        |
|  scenes/enemy_gallery_scene、map_select_scene  敌人图册、选地图                  |
|  scenes/character_select_scene、custom_hero_scene  （2.7）选英雄、自定义英雄    |
|  scenes/card_gallery_scene、deck_scene、custom_deck_scene  （2.7）卡牌与卡组    |
|  ui/map_viewport、scroll_area、horizontal_scroll_area、text_input  通用控件     |
+----------------------------------+-----------------------------------------------+
                                   |  调用 EnterLevel / Settle（跑局）
                                   |  调用 TryPlayCard / ChooseRedraw / EndPlayerTurn
                                   |  读取 hero() / enemies() / deck() / phase()
+----------------------------------v-----------------------------------------------+
|  run/run             一局游戏：持有英雄、卡组、地图副本与进度，结算每场战斗       |
|  run/hero_roster     英雄栏位：5 个预设英雄（战士、护卫、武者、法师、猎人）            |
|  gallery/card_catalog、deck_library  （2.7）图鉴卡牌、预设与自定义卡组          |
|  sandbox/map_def、map_library  地图数据（分层有向无环图）与全部地图的文本存取    |
|  sandbox/enemy_catalog  敌人图册，以及每种关卡能放哪些敌人的规则                |
|  combat/battle       战斗门面：借用英雄与卡组，持有敌人，驱动回合状态机          |
|  combat/hero         英雄（能量；护盾与状态继承自 Combatant）                    |
|  combat/enemy        敌人基类（意图、标签、飞行）与 Slime、Shellback、Orc、SpecialAttacker |
|  combat/combatant    战斗单位抽象基类（生命、护盾、状态、伤害结算）              |
|  combat/card         卡牌抽象基类与 AttackCard、DefendCard、EffectCard           |
|  combat/deck         抽牌堆、手牌、弃牌堆、消耗堆与洗牌、抽牌算法                |
|  combat/battle_log   战斗日志（只追加的事件记录）                                |
+----------------------------------------------------------------------------------+
```

硬性约束：

1. `Classes/combat/`、`Classes/run/`、`Classes/sandbox/` 与 `Classes/gallery/` 下的文件**不允许** `#include "cocos2d.h"`，也不使用 `cocos2d::` 任何符号。这样战斗规则可以脱离图形环境单独编译、单独测试（为后续加分项「可运行的单元测试」打基础）。
2. 表现层只做两件事：把玩家操作转成 `Battle` 的方法调用；在每次操作后调用一次刷新函数，把 `Battle` 的只读状态画到屏幕上。表现层不修改任何战斗数据。
3. 所有随机行为（洗牌）必须能注入种子，便于复现和测试。

---

## 2. 对象清单：每个类封装什么

### 2.1 `Combatant`——战斗单位抽象基类（`combat/combatant.h/.cc`）

把「会掉血、会有护盾、会有状态、会死」的共性抽出来，英雄和敌人都继承它。这就是**继承**的第一层：两者共享同一套生命、护盾和状态规则，不允许各写一份。

数据成员（全部 `private`，只能通过函数访问）：

| 成员 | 含义 |
| --- | --- |
| `max_hp_`、`hp_`、`block_` | 生命上限、当前生命 `[0, max_hp_]`、当前护盾 `>= 0` |
| `strength_`、`dexterity_` | 力量（每次攻击加伤害）、敏捷（每次获得护盾加数值） |
| `vulnerable_`、`weak_`、`frail_` | 易伤（受伤 ×1.5）、虚弱（造成伤害 ×0.75）、脆弱（获得护盾 ×0.75），按回合数计 |
| `poison_`、`burn_`、`poison_penalty_` | 中毒：剩余回合内本回合攻击每段 -2（不扣血）；灼烧：开始行动时扣 2 点生命 |
| `freeze_`、`fortify_` | 冰冻、固守：敌人跳过下一次行动；英雄只是不能用主动牌，固守还让下回合保留剩余护盾（`OnTurnStart` 在固守时不清盾） |
| `stun_`、`focus_`、`flow_`、`dodge_next_attack_` | 眩晕（被攻击每次多 2 点）、专注（每次攻击 +3）、心流与闪避 |
| `regeneration_`、`thorns_`、`turn_thorns_`、`thorn_armor_` | 再生、永久荆棘、本回合荆棘、藤甲荆棘 |
| `damage_reduction_`、`evasion_`、`weak_retaliation_`、`invincible_` | 只持续到自己下一回合的防御效果；无敌（金钟罩）无视所有伤害，包括中毒与灼烧的扣血 |
| `*_added_in_action_`、`stun_fresh_`、`in_action_` | 记录本次行动中刚加上的层数，防止刚施加就被扣掉一层 |

公开接口按用途分组：

```cpp
struct DamageResult {              // 一次伤害结算的拆分结果，日志和界面直接用它
  int damage, blocked, hp_lost;    // 修正后伤害、护盾吸收、实际扣血
  int thorns, thorns_blocked, thorns_hp_lost;   // 反伤及攻击者的承受情况
  int weak_applied;                // 反击施加给攻击者的虚弱
  bool dodged, armor_burned;       // 被心流闪避、火攻烧掉藤甲
  bool invincible;                 // 本次伤害被无敌无视（反伤照常）
};

class Combatant {
 public:
  // 读取：name()、max_hp()、hp()、block()、IsAlive()，以及每个状态各一个只读函数。
  bool HasSkipTurnStatus() const;                // 冰冻、固守之一（敌人据此跳过行动）

  DamageResult TakeDamage(int amount);           // 非攻击来源（自伤、反伤），不吃力量、虚弱
  DamageResult TakeAttackDamage(int amount, Combatant& attacker, bool fire = false);
  void GainBlock(int amount);                    // (数值 + 敏捷) 再受脆弱影响
  int Heal(int amount);                          // 不超过上限，返回实际回复量
  void ClearBlock();

  // AddStrength / AddVulnerable / AddPoison / AddBurn / AddFreeze / AddStun / AddFocus /
  // EnableFlow / AddThornArmor / AddDamageReduction ... 负数一律按 0 处理。
  // Tick* / ConsumeSkipTurn / BeginAction / BeginDefensePhase / ClearTurnEffects /
  // ClearNegativeStatuses / ClearStatuses：回合各阶段推进或清除状态。

  virtual void OnTurnStart() = 0;                // 子类回答「我的回合开始时做什么」
 protected:
  Combatant(std::string name, int max_hp);       // max_hp 至少为 1，初始满血
};
```

`TakeAttackDamage` 是唯一的攻击结算入口，算法按固定顺序执行：

1. 目标带 `dodge_next_attack_`（心流）时整次攻击落空，清除标记并返回 `dodged`。
2. 伤害 = 基础值 + 攻击者力量；攻击者有专注再 +3；攻击者虚弱则 ×3/4。
3. 目标易伤则 ×3/2；目标眩晕则 +2；目标有 `damage_reduction_` 则减去并清零。
4. 护盾吸收：目标有 `evasion_` 且有护盾时，本次可吸收的护盾翻倍，并清除该效果；剩余扣生命，不低于 0。
5. 攻击者仍存活时：火属性攻击清掉目标的藤甲；目标的荆棘总和（永久 + 本回合 + 藤甲）通过 `TakeDamage` 反伤给攻击者（反伤本身不会再触发荆棘）；目标有 `weak_retaliation_` 则给攻击者加虚弱。

`TakeDamage` 用于自伤和反伤这类没有攻击者的伤害：与攻击共用同一段结算（`ResolveDamage`），所以易伤、眩晕、减伤、护盾翻倍照常生效，但没有攻击者的力量、专注、虚弱，不能被心流闪避，也不触发荆棘和反击虚弱。中毒与灼烧由 `TickPoison`（扣 2 点、减 1 层）和 `TickBurn`（扣 1 点、减 1 层）直接扣生命，无视护盾。**所有对生命的修改都只出现在这个类里**，不允许绕过。

状态结算规则（写进类注释，战斗各阶段按此调用）：

- 护盾在该单位**自己的回合开始时**清空（`OnTurnStart`）。
- 易伤、虚弱、脆弱在持有者自己的行动阶段结束时各减一层；**本行动阶段内刚施加的层数不扣**（`*_added_in_action_`），这样刚施加的效果能完整作用于下一轮。英雄的易伤在敌人阶段之后才减（`BeginDefensePhase` 重置计数）。
- 中毒（2.11）：开始行动时若还有毒层就开启本回合**每段攻击伤害 -2**（`poison_penalty_`，行动结束时 `EndPoisonPenalty`），然后减 1 回合；不扣生命、不跳过行动。灼烧（2.11）：开始行动时扣 2 点生命，减 1 回合。冰冻、固守：敌人各跳过一次行动后消失（`ConsumeSkipTurn`）；英雄冰冻、固守只禁用红色主动牌，用 `ConsumeFreeze` / `ConsumeFortify` 分开消耗。
- 所有扣生命都走私有的 `LoseHp`，同时累加 `total_hp_lost_`（实际失血，与回复无关），供「复仇」「血之契约」读取。
- 眩晕持续到对手的下一个回合结束（`TickStunEndOfOpponentTurn`，刚施加的第一次不扣）。专注持续自己的两个回合。
- 再生在自己回合结束时回复层数点生命（不超过上限），再减 1 层。
- 心流（`EnableFlow` / `ResolveFlow`）：2.16 起不再比较出牌数；回合结束时只要心流仍在就给自己 `dodge_next_attack_`，下一次受到的攻击被完全闪避。
- `ClearTurnEffects` 清除只持续到下一回合的防御效果；`ClearNegativeStatuses` 清除所有负面状态（重整旗鼓）；`ClearStatuses` 在整场战斗结算时清空全部状态。

### 2.2 `Hero`——英雄（`combat/hero.h/.cc`）

继承 `Combatant`，在共性之外增加能量。

```cpp
class Hero final : public Combatant {
 public:
  Hero(std::string name, int max_hp, int base_energy);

  int base_energy() const;
  int energy() const;
  bool CanAfford(int cost) const { return energy_ >= cost; }
  bool SpendEnergy(int cost);       // 够则扣除并返回 true，不够返回 false 且不变
  void RefillEnergy();              // energy_ = base_energy_

  void OnTurnStart() override;      // 清空护盾与回合效果、开始行动阶段、回满能量
 private:
  int base_energy_;
  int energy_;
};
```

`OnTurnStart` 的算法：`ClearBlock()`，`ClearTurnEffects()`，`BeginAction()`，`RefillEnergy()`。能量是「每回合重置为上限」，不做跨回合累积。

### 2.3 `Intent` 与 `Enemy`——敌人基类与意图（`combat/enemy.h/.cc`）

敌人与英雄的差异在于：它在自己的回合之前就决定好下一步动作，并把意图暴露给界面。

```cpp
enum class IntentKind { kUnknown, kAttack, kDefend };

struct Intent {                         // 被动数据结构
  IntentKind kind = IntentKind::kUnknown;
  int value = 0;                        // 攻击为伤害值，防御为护盾值
};
```

`Enemy` 是**抽象类**，封装「当前意图」和「回合执行」的通用流程，把「决定下一个意图」和「怎样执行」留给具体子类：

```cpp
class Enemy : public Combatant {
 public:
  const Intent& intent() const;             // 界面用：只读查看下一步
  void ChooseNextIntent(const Hero& hero);  // 调 ChooseIntent 写入 intent_
  void TakeTurn(Hero& hero, BattleLog& log);
  void OnTurnStart() override;              // 清护盾、清回合效果、BeginAction

 protected:
  Enemy(std::string name, int max_hp);
  virtual Intent ChooseIntent(const Hero& hero) = 0;   // 非 const：可以掷骰子
  bool Chance(int percent);                            // 种子固定的随机数
  virtual void ExecuteIntent(Hero& hero, BattleLog& log) = 0;
  void SetIntent(Intent intent);            // 允许子类临时改写意图
};
```

`TakeTurn` 是**模板方法模式**，顺序固定：

1. 中毒结算（`TickPoison`，开启本回合攻击 -2）；死亡则直接返回。
2. 灼烧结算（`TickBurn`）；死亡则直接返回。
3. `OnTurnStart()`：清空自己的护盾与回合效果。
4. 冰冻、固守任一在身时跳过行动并写日志（用 `ConsumeSkipTurn` 消耗一层）；否则 `ExecuteIntent`。行动结束 `EndPoisonPenalty()`。
5. 再生结算，然后 `TickTurnStatuses()`（易伤、虚弱、脆弱各减一层）。

`ChooseNextIntent` 在战斗开始和每回合敌人阶段结束后调用，保证玩家看到的始终是「下一次真正会执行」的意图。

**四个具体敌人**（均为 `final`，按自己的回合计数，互不影响）：

| 类 | 行动 | 构造参数 |
| --- | --- | --- |
| `Slime` | 每回合攻击固定伤害（小史莱姆、史莱姆、洞穴蝙蝠、史莱姆之王共用） | `max_hp, attack_damage, name` |
| `Shellback` | 防御、攻击交替，从防御开始；护盾保留到它下一次行动前。`ChooseIntent` 时若生命不超过一半（`hp() <= max_hp() / 2`），改为「反扑」：攻击伤害 + `kShellbackCounterBonus`（2），意图的 `special` 填「反扑」，`ExecuteIntent` 据此调 `AttackHero(..., false, planned.special)`，日志写「使用反扑攻击」。只在规划意图时判断，本轮已公布的意图不因玩家出牌变化 | `max_hp, block, attack_damage, name` |
| `Orc` | 攻击、防御、重击三回合一循环；重击在意图里标「重击」，命中后使英雄眩晕 | `max_hp, attack_damage, block, heavy_damage, heavy_stun, name` |
| `SpecialAttacker` | 每回合普通攻击，或用一次特殊攻击（毒攻、火攻）；特殊攻击用过后冷却 2 回合，之后每回合 50% 概率再次出现 | `max_hp, attack_damage, Special{name, damage, poison, fire}, name` |

`SpecialAttacker::ChooseIntent` 的算法：冷却计数大于 0 就减 1 并选普通攻击；否则 `Chance(50)` 成立选特殊攻击。执行特殊攻击后冷却设为 2，所以之后连续两次规划都只能是普通攻击。毒攻只有真正打掉英雄的生命（`DamageResult::hp_lost > 0`）才使英雄中毒，被护盾完全挡住或被闪避都不中毒；火攻用 `fire = true` 打出，会烧掉藤甲。`Intent::special` 保存特殊攻击的名字（空字符串表示普通行动），界面据此显示「意图：毒攻 5」而不是「意图：攻击 5」。

英雄被眩晕后，`Battle` 在敌人阶段结束时对英雄调用 `TickStunEndOfOpponentTurn`，与敌人被眩晕的计时一致。

**敌人标签**：主标签 `EnemyTag { kMinion, kNormal, kElite, kBoss }`（杂鱼怪、普通怪、精英怪、Boss怪），`TagName` 给中文名，`GoldForTag` 给金币权重 1 / 2 / 5 / 20。另有两个附加标签：飞行怪（`flying`）和特攻怪（`special_attacker`），`TagLine(spec)` 把它们连成「【Boss怪】【飞行怪】【特攻怪】」。`MakeEnemy` 把这些设到 `Enemy` 上。

**飞行怪（2.11 重做）**：飞行是可消耗的防御资源，不再随机闪避。`EnemySpec::flying_layers` 给出每回合层数（洞穴蝙蝠 1，火龙 3），`Battle::BeginPlayerTurn` 与开战时对存活敌人调 `Enemy::RefillFlying()` 补满层数。攻击结算到 `Combatant::ResolveDamage` 时调用虚函数 `OnIncomingAttack(int* damage)`，`Enemy` 的覆写：若 `flying_layers_ > 0`，伤害减半（`*damage /= 2`）、层数减 1，结果记入 `DamageResult` 的 `flight_halved` / `flight_broken` / `flight_layers`；层数归零时只调用 `AddStun(1)`（2.16 起不再取消意图）。`Enemy::BreakFlying()` 仅用于猎网：清空层数、眩晕并置 `flight_interrupted_ = true`，`TakeTurn` 见到该标记就跳过本回合的 `ExecuteIntent`（日志「被猎网击落，眩晕，意图已取消，本次行动被取消」）；`Enemy::intent_cancelled()` 在冰冻或 `flight_interrupted_` 时返回 true，界面据此显示「意图：已取消」。飞行的减伤在力量、易伤等修正之后、护盾之前。旧的 TryDodgeAttack / DodgedByFlyer 与 `ignores_flying_dodge` 字段已删除；`Battle::TryPlayCard` 比较出牌前后每个敌人的 `dodges()`，把「X 闪避了「卡名」！」放进反馈行。

**死亡分裂**：`EnemySpec::on_death` 列出敌人被击败后补位的新敌人（史莱姆之王分成两个史莱姆，它们的 `on_death` 为空，不再分裂）。`Battle::SpawnReplacements` 造出它们、写日志、规划意图；`RemoveDeadEnemies` 把它们放在死者原来的位置，`RunEnemyPhase` 里被毒死的敌人也一样，但新敌人在当前敌人阶段不行动。有分裂体时战斗不会胜利。

敌人用统一的函数 `AttackHero` 攻击英雄：走 `TakeAttackDamage`，日志里写出伤害、护盾吸收、扣血、反伤和反击虚弱。

关卡数据只描述「要哪些敌人」，由工厂函数按描述造出对象，关卡定义不依赖具体类：

```cpp
// 行动模板：多种敌人可以共用一种行为。
enum class EnemyKind { kSlime, kShellback, kBat, kSporeling, kOrc, kSlimeKing, kDragon };

struct EnemySpec {                // 纯数据
  EnemyKind kind = EnemyKind::kSlime;
  std::string name;
  int max_hp = 10;
  int value = 5;                  // 普通攻击伤害
  int block = 0;                  // 仅 kShellback、kOrc
  int special_damage = 0;         // kOrc 的重击、kSporeling / kDragon 的特殊攻击
  EnemyTag tag = EnemyTag::kNormal;
  bool flying = false;            // 飞行怪：每回合获得飞行层数
  int flying_layers = 1;          // 每回合飞行层数（蝙蝠 1，火龙 3）
  bool special_attacker = false;  // 特攻怪
  int special_poison = 0;         // 特殊攻击使英雄中毒的回合数
  int special_stun = 0;           // 重击使英雄眩晕的回合数
  bool special_fire = false;
  std::vector<EnemySpec> on_death;   // 被击败后补位的敌人
};

std::unique_ptr<Enemy> MakeEnemy(const EnemySpec& spec, std::uint32_t seed = 12345u);
// kSlime / kBat / kSlimeKing -> Slime；kShellback -> Shellback；kOrc -> Orc；
// kSporeling / kDragon -> SpecialAttacker。seed 是该敌人骰子的种子，Run 给每个敌人一个。
```

### 2.4 `Card`——卡牌抽象基类（`combat/card.h/.cc`）

卡牌对外暴露「费用、名称、效果描述」，对内由子类实现「打出去以后发生什么」。

```cpp
// 卡面颜色、战斗规则、奖励资格都由 kind 决定：
//   kActive 主动牌（红）  kPassive 被动牌（蓝）  kSkill 技能牌（绿）  kConsumable 消耗牌（灰，本局只能用一次）
enum class CardKind { kActive, kPassive, kSkill, kConsumable };
enum class CardScaling { kNone, kHandSize, kLowHp, kPreviousLoss };   // 随局面变化的数值
enum class TargetSide { kHero, kEnemy };      // 主动牌指向敌人，其余指向英雄
// 影响几个单位。kAllEnemies 仍要玩家点一个敌人，但效果落在所有存活敌人上；
// kTargetAndBehind 打被选中的敌人和它身后的下一个存活敌人。
enum class TargetScope { kSingle, kAllEnemies, kTargetAndBehind };

struct Target {                                // 玩家实际点中的目标
  TargetSide side = TargetSide::kEnemy;
  std::size_t enemy_index = 0;                 // 仅 side == kEnemy 时有意义
  static Target OnHero();
  static Target OnEnemy(std::size_t index);
};

// （2.7）本回合已发生的出牌，由 Battle 在每回合开头清零、每次成功出牌后累加，
// 当前这张牌不计入自己的条件。
struct CardPlayContext {
  int attacks_played_this_turn = 0;
  int skills_played_this_turn = 0;
  int cards_played_this_turn = 0;
};

class Card {
 public:
  virtual ~Card() = default;
  int cost() const;  const std::string& name() const;  CardKind kind() const;
  TargetSide target() const;  TargetScope scope() const;
  bool exhaust() const;               // 打出后进消耗堆
  bool requires_card_choice() const;  // 打出后要玩家再选一张手牌（疾走）
  bool fire() const;                  // 火属性

  // 结算效果。调用前 Battle 已校验回合、索引、目标、能量。targets 是 Battle
  // 按玩家选择和 scope() 解析出的单位列表，卡牌不知道场上有几个敌人。
  virtual void Play(Hero& hero, const std::vector<Combatant*>& targets,
                    Deck& deck, BattleLog& log,
                    const CardPlayContext& context) const = 0;
  virtual std::string Description() const = 0;   // 卡面短描述
};
```

**三个具体卡牌类**（`final`）：

- `AttackCard(name, cost, damage)`：目标为敌人，对 `targets.front()` 调 `TakeAttackDamage`，日志写出伤害、护盾吸收、扣血、闪避、反伤。短描述「6伤」。
- `DefendCard(name, cost, block)`：目标为英雄，`GainBlock`。短描述「5防」。
- `EffectCard(spec)`（2.7）：由 `CardSpec` 拼出的组合效果，覆盖多段伤害、护盾、状态、治疗、抽弃牌等。

纯数据 `CardSpec` 描述一张牌，并由工厂 `MakeCard(spec)` 造对象；图鉴、卡组配方、自定义卡组只写数据，不依赖具体类。`CardSpec` 的字段分组：

| 分组 | 字段 |
| --- | --- |
| 基本 | `kind`、`name`、`description`（卡面短文本，空则自动生成）、`note`（选中时显示的完整说明）、`cost`、`scope` |
| 伤害与护盾 | `damage`、`hits`（段数）、`block` |
| 对目标的状态 | `vulnerable`、`poison`、`burn`、`freeze`、`stun` |
| 对自己的状态 | `focus`、`fortify`、`flow`、`thorn_armor`、`turn_thorns`、`damage_reduction`、`evasion`、`weak_retaliation` |
| 资源 | `heal`、`self_damage`、`draw`、`discard`、`refill_energy`、`energy_gain`、`purify` |
| 手牌操作 | `refresh_hand`（重抽全部）、`redraw_choice`（选一张重抽） |
| 条件加成 | `condition`（`CardCondition`）与 `bonus_damage`、`bonus_block`、`bonus_draw` |
| 其他 | `fire`、`invincible`、`ignores_flying_dodge`、`scaling` |

`CardCondition` 有四种：目标生命高于英雄、本回合已出过攻击牌、本回合已出过技能牌、手牌中还有技能牌（`kind == kSkill`）；条件满足时才加上对应的 `bonus_*`。

（2.8）`TargetSide` 的判定：`kind` 是主动牌，或牌本身有伤害（`damage > 0`）时指向敌人，所以绿色的茹毛饮血也要点敌人。`CardCondition` 里的「已出过攻击牌 / 技能牌」现在分别数主动牌和非主动牌。新增字段 `energy_gain`（获得能量）、`invincible`（无敌）、`ignores_flying_dodge`（飞行怪无法闪避）。

`EffectCard::Play` 的结算顺序：

1. 先获得护盾（含条件加成），让盾击的护盾能挡住目标荆棘的反伤。
2. 对 `targets` 里每个存活单位打 `hits` 段伤害（条件加成加在第 1 段）；英雄中途被反伤打死就停止。每个目标一行日志。
3. 治疗、自伤、本回合荆棘、藤甲、减伤、护盾翻倍、反击虚弱、专注、固守、清除负面状态、回满能量。
4. 对每个存活目标施加易伤、中毒、灼烧、冰冻、眩晕。
5. 心流（出牌数记为已出牌数 + 1）、重抽全部手牌、抽牌（含条件加成）、随机弃牌。

`kConsumable` 的牌 `exhaust()` 恒为真（`CardSpec::exhaust` 字段已删除）：打出后进消耗堆，本局不会回来，也不会出现在战斗后奖励里。`CardScaling` 让伤害或回复随局面变化：`kHandSize` 为出牌前手牌数（含本牌）× 基础伤害（冲击），`kLowHp` 为生命低于上限 20% 时伤害翻倍（背水一战），`kPreviousLoss` 为上回合实际失血量（复仇打伤害，血之契约回血）；这三个值由 `Battle` 放进 `CardPlayContext`（`hand_size_before_play`、`previous_hp_loss`）。

`MakeCard` 的选择：没有任何额外效果的单段、单体攻击牌造 `AttackCard`，只有护盾的 `kPassive` 造 `DefendCard`，其余都造 `EffectCard`。`EffectCard::Description()` 在 `spec.description` 为空时按字段自动拼出文字。

设计要求：

- 界面不写「如果是攻击牌就指向敌人」的分支：它只读 `target()` 决定高亮哪一侧。新增效果时只在 `CardSpec` 加字段、在 `EffectCard::Play` 加一段，界面与 `Battle` 不用改。
- 卡牌对象构造后不再改变（`Play` 为 `const`）。牌组里存放 `std::unique_ptr<Card>`，通过基类指针调用 `Play`，这就是运行时多态。

### 2.5 `Deck`——卡组与四个牌堆（`combat/deck.h/.cc`）

`Deck` 的生命周期是一局游戏：它由 `Run` 持有，`Battle` 只借用。每场战斗开始时 `Reset()` 把手牌、弃牌堆、消耗堆全部收回抽牌堆并重新洗牌，所以卡牌总数始终不变，英雄的牌组跨关卡保留。

```cpp
class Deck {
 public:
  static constexpr std::size_t kMaxHandSize = 10;
  Deck(std::vector<std::unique_ptr<Card>> starting_cards, std::uint32_t seed);

  void Reset();                 // 全部收回抽牌堆并洗牌
  void AddCard(std::unique_ptr<Card> card);        // （2.8）永久加入牌组（进抽牌堆）
  std::vector<std::string> AllCardNames() const;   // 剩余牌（抽牌堆、手牌、弃牌堆）的名字，不含已用掉的消耗牌
  int Draw(int count);          // 抽牌堆空时把弃牌堆洗回；两堆都空或手牌满 10 张就停
  bool PlayCard(std::size_t index, Hero& hero,
                const std::vector<Combatant*>& targets, BattleLog& log,
                const CardPlayContext& context = CardPlayContext());
  void DiscardHand();           // 整手牌按顺序进弃牌堆
  std::vector<std::string> DiscardRandom(int count);   // 随机弃手牌，返回牌名
  std::unique_ptr<Card> TakeCard(std::size_t index);   // 取出手牌（疾走用）
  void Discard(std::unique_ptr<Card> card);   // 归档：消耗牌进消耗堆，其余进弃牌堆
  std::string RedrawCard(std::size_t index);  // 弃掉一张手牌再抽一张，返回新牌名

  const std::vector<std::unique_ptr<Card>>& hand() const;
  int draw_pile_size() const;  int discard_pile_size() const;
  int exhaust_pile_size() const;  int hand_size() const;
  int total_cards() const;     // 四堆合计，恒定不变
  const Card* CardAt(std::size_t index) const;   // 越界返回 nullptr
};
```

算法要求：

- **洗牌**：`std::shuffle(..., rng_)`，`rng_` 为用构造参数 `seed` 初始化的 `std::mt19937`，同一种子得到同一场战斗。随机弃牌也使用 `rng_`。
- **抽牌**：循环 `count` 次，抽牌堆为空先 `ReshuffleDiscardIntoDraw()`，仍为空就 `break`；把 `draw_pile_.back()` 移入手牌。消耗堆里的牌不会被洗回。
- **打出**：先确认索引合法且能量够，把牌从手牌取出，扣能量，调用 `card->Play(...)`，再用 `Discard` 归档（消耗牌进消耗堆）。失败时手牌、能量、牌堆一律不变。
- **防重复**：每张牌是一个 `unique_ptr`，始终只存在于四个容器之一，移动用 `std::move`，同一张牌不可能被抽两次。

### 2.6 `BattleLog`——战斗日志（`combat/battle_log.h/.cc`）

只追加的字符串队列，供界面显示，也便于测试断言。

```cpp
class BattleLog {
 public:
  void Add(std::string message);
  const std::vector<std::string>& Entries() const;
  std::vector<std::string> Last(std::size_t count) const;  // 最近 count 条
  void Clear();
};
```

规则：所有改变战斗状态的行为（造成伤害、获得护盾、抽牌、出牌、敌人行动、回合切换、胜负）都必须留下一条记录，并按实际发生顺序写入。

### 2.7 `Battle`——战斗门面（`combat/battle.h/.cc`）

把英雄、敌人、卡组、日志和回合状态机组装成一个对象，是表现层唯一对话的入口。

```cpp
enum class BattlePhase { kSetup, kPlayerTurn, kEnemyTurn, kVictory, kDefeat };

enum class PlayResult {
  kOk, kNotPlayerTurn, kBattleEnded, kInvalidHandIndex,
  kInvalidTarget,      // 目标与卡的 target() 不符，或敌人已不在场上
  kNotEnoughEnergy,
  kAwaitingRedraw,     // （2.7）正在等玩家选一张手牌重抽
  kAttackLocked,       // （2.8）冰冻或固守的回合不能打主动牌
};

class Battle {
 public:
  static constexpr int kCardsPerTurn = 5;
  // 借用英雄与卡组（由 Run 持有、跨战斗保留），自己持有一组敌人。
  Battle(Hero& hero, Deck& deck, std::vector<std::unique_ptr<Enemy>> enemies);

  void Start();
  PlayResult TryPlayCard(std::size_t hand_index, Target target);
  void EndPlayerTurn();
  // （2.7）疾走打出后进入等待状态，玩家点一张手牌后调用；没有待选时返回 false。
  bool ChooseRedraw(std::size_t hand_index);
  bool awaiting_redraw() const;
  // （2.8）力量药水：开战前调用，英雄前 `turns` 回合每次攻击多 `amount` 点伤害。
  void GrantStrength(int amount, int turns);

  BattlePhase phase() const;   bool IsOver() const;   int turn() const;
  const Hero& hero() const;
  const std::vector<std::unique_ptr<Enemy>>& enemies() const;  // 只含存活敌人，按行动顺序
  const Deck& deck() const;    const BattleLog& log() const;
  BattleSummary summary() const;               // 结算统计
  const std::string& last_message() const;     // 给界面显示的一句反馈
  void SetOnChanged(std::function<void()> on_changed);
};

struct BattleSummary {            // 一场战斗的统计，用于结算界面
  int turns, cards_played, enemies_defeated, hero_hp_at_start, hero_hp_lost;
};
```

`Battle` 持有 `Hero&` 与 `Deck&`（借用）和 `std::vector<std::unique_ptr<Enemy>>`（通过基类指针持有敌人）。成员 `play_context_`（`CardPlayContext`）记录本回合出牌情况，`pending_choice_card_` 保存等待重抽期间暂放的疾走牌。

初始牌组不再写死：由英雄决定（见 2.11 的 `DeckRecipeForHero` 与 2.12）。

### 2.8 `MapDef`——地图数据（`sandbox/map_def.h/.cc`，2.2 起，2.3 重写）

地图是一组分层的关卡（节点）加上它们之间的有向连接，形状像 AOV 网：

- **起点不是关卡。** 它是放在第 1 层之前的哨兵头结点，是整张图唯一的源点：第 1 层的每个关卡都由起点通向，所以第 1 层的关卡共享同一个前驱（起点）；起点本身不能有前驱，也不会出现在 `nodes()` 里，进入游戏的第一件事就是在第 1 层的分支里选一个。
- **每个关卡属于一层**（`layer`，1 到 `kMaxLayers`=10），界面里一层是一列。
- **一个关卡可以有多个前驱和多个后继**，但新连接只能指向**紧邻的下一层**：不能连到同一层，不能返回前面的层，也不能跳层。这样不可能出现环，图始终是有向无环的。

```cpp
enum class LevelType {            // 关卡模板
  kNormalBattle, kEliteBattle, kBossBattle,   // 战斗类：可设置敌人
  kShop, kChest, kEvent                       // 商店（旧称休息点）、宝箱、特殊事件
};
enum class ChestTemplate { kWooden, kIron, kGolden };

struct NodeDef {                  // 一个关卡
  int id;
  std::string title;              // 关卡名称（填写类）
  LevelType type;                 // 关卡模板（选择类）
  std::vector<std::string> enemy_ids;   // 战斗类：敌人图册里的 id
  ChestTemplate chest;            // 宝箱类：宝箱模板
  std::string text;               // 特殊事件：描述（填写类）
  int layer;                      // 所在层，1..kMaxLayers
  std::vector<int> next;          // 有向连接：通关后可去的关卡
  int layout_y = -1;              // 手动摆放的高度（百分之一行，从画布底部算），-1 为自动
};

enum class EdgeResult { kOk, kMissingNode, kSameNode, kSameLayer,
                        kBackward, kDuplicate, kSkippedLayer };

class MapDef {
 public:
  int AddNode(std::string title, int layer);   // 新增节点，编号不复用
  bool RemoveNode(int id);               // 同时删掉与它相连的所有连接
  EdgeResult AddEdge(int from, int to);
  bool RemoveEdge(int from, int to);
  int LayerCount() const;                // 使用中的层数（层号始终连续）
  void CompactLayers();                  // 空层之后的层号依次前移
  bool SwapRows(int a, int b);           // 同层两个节点互换高度
  bool ReduceCrossings(int column_pitch, int node_width);   // 点「适应」时整理连线
  std::vector<int> ParentsOf(int id) const;    // 所有前驱（不含起点）
  std::vector<int> FirstLayer() const;   // 第 1 层的关卡，即起点的后继
  std::string PlayProblem() const;       // 空串表示可游玩，否则是第一个问题
};
```

**连接规则**写在 `AddEdge` 里，按下面的顺序检查，任一条不满足就返回对应的 `EdgeResult`，地图不变：

1. 两端节点都存在，否则 `kMissingNode`。
2. `from != to`，否则 `kSameNode`。
3. 两端不在同一层，否则 `kSameLayer`。
4. `from` 的层小于 `to` 的层，否则 `kBackward`（不能返回）。
5. `to` 恰好在 `from` 的下一层，否则 `kSkippedLayer`（2.7）。
6. 这条连接还不存在，否则 `kDuplicate`。

因为每条连接都严格走向更大的层号，沿着连接走层号只增不减，所以无环由这条规则直接保证，不需要另做环检测。使用中的层号始终是 1 到 N 连续：删除关卡后若某层变空，后面的层号依次前移（`MapDef::CompactLayers`，`LayerCount()` 返回层数）；新增关卡的层号最多是 `LayerCount()+1`，不能跳层；读取文件时也会补齐空层。从起点到第 1 层关卡的连接是隐含的，不能新增也不能删除；第 1 层的关卡因此不可能有前驱（没有更小的层可连过来）。

`PlayProblem()` 判定一张地图能不能被选来玩，按顺序检查：至少有一个关卡；第 1 层不为空（否则起点无处可去）；第 2 层及以后的每个关卡都至少有一个前驱（否则走不到，等于多出一个源点）；每个关卡的连线都指向紧邻的下一层（旧文件里留下的跳层线会提示「存在跳层连线，请反向拖动断开」）；每个战斗类关卡至少有一个敌人，且敌人 id 都在图册里。满足这几条，每个关卡都能沿前驱一路回溯到第 1 层，也就能从起点走到。非战斗类关卡不检查敌人。

**手动高度与整理连线**（2.7）：`layout_y` 缺省为 -1，表示按层内顺序自动排布；编辑器第一次拖入节点或移动节点时，会先把已有节点当前的高度固定下来，避免新增节点引起重排。`SwapRows(a, b)` 只接受同层、都已有 `layout_y` 的两个不同节点，交换它们的高度。`ReduceCrossings(column_pitch, node_width)` 供「适应」按钮调用：按每条连线的两端坐标，用水平重叠区间内两端高度差的符号是否相反数交叉（共用端点不算），第 1 层位置不动，依次尝试第 2 层起各层内的两两交换，再对各层的排列做有预算的组合搜索（最多约 10000 次候选，并随连线数缩小）；只有交叉数减少才改写 `layout_y` 并返回 `true`。

**关卡模板的实现程度**：6 种模板都能在沙盒里选择和设置；战斗类（普通、精英、Boss）在游戏里按战斗处理；商店有补给可买（见 2.11 的 `EnterShop` / `Buy`）；宝箱、特殊事件目前只是占位，游戏里到达后点击直接通过（见 2.11 的 `PassLevel`）。

### 2.9 `EnemyCatalog`——敌人图册（`sandbox/enemy_catalog.h/.cc`，2.3；2.7、2.8 扩充）

```cpp
struct EnemyEntry { std::string id; combat::EnemySpec spec; };

class EnemyCatalog {
 public:
  static const EnemyCatalog& Default();     // 只读，全局一份（new 出来不释放，避免静态析构）
  const std::vector<EnemyEntry>& entries() const;
  const EnemyEntry* Find(const std::string& id) const;
};
std::string DescribeAction(const combat::EnemySpec& spec);   // 行动模式文字
// 某种关卡能不能再放这个敌人；空字符串表示可以，否则是原因。
std::string EnemyPlacementProblem(LevelType type, const std::vector<std::string>& current_ids, const EnemyEntry& entry);
std::string AllowedEnemyHint(LevelType type);                // 节点设置页的提示文字
```

关卡只保存敌人的 `id`，战斗开始时再由 `MakeEnemy(spec)` 造出对象。图册里现有 8 种敌人（敌人卡组这套预设阵容已删除，只保留图册）。`id` 一旦发布就不改，所以半兽人仍用 `stone_guard`，旧地图文件照常可用：

| id | 名称 | 标签 | 行动模板 | 生命 | 普通攻击 | 其他 |
| --- | --- | --- | --- | --- | --- | --- |
| `slime` | 史莱姆 | 普通怪 | `kSlime` | 15 | 6 | |
| `small_slime` | 小史莱姆 | 杂鱼怪 | `kSlime` | 8 | 4 | |
| `shellback` | 甲壳虫 | 普通怪 | `kShellback` | 18 | 4 | 防御 6 |
| `bat` | 洞穴蝙蝠 | 普通怪、飞行怪 | `kBat`（同 `Slime`） | 15 | 7 | 每回合飞行 1 层，受攻击伤害减半；层数用尽眩晕但保留意图，猎网可取消意图 |
| `sporeling` | 孢子花 | 普通怪、特攻怪 | `kSporeling` | 12 | 5 | 毒攻 5，打掉生命时使英雄中毒 2 回合（每回合攻击 -2） |
| `stone_guard` | 半兽人 | 精英怪 | `kOrc` | 40 | 8 | 攻击 8、防御 5、重击 12 并眩晕 |
| `slime_king` | 史莱姆之王 | 精英怪 | `kSlimeKing`（同 `Slime`） | 50 | 8 | 被击败后分裂成 2 个史莱姆 |
| `fire_dragon` | 火龙 | Boss怪、飞行怪、特攻怪 | `kDragon` | 70 | 15 | 火攻 15，扣血时烧掉藤甲并施加 2 回合灼烧；每回合飞行 3 层 |

火龙没有在需求里写主标签，按「Boss 关需要 Boss怪」定为 Boss怪。

`DescribeAction` 按 `EnemyKind` 生成行动文字，新增敌人种类时只在这里加一个分支，图册页面不用改。

**每种关卡能放的敌人**：`EnemyPlacementProblem(type, current_ids, entry)` 管单个敌人能不能加：普通战斗只收杂鱼怪和普通怪，精英战斗再收精英怪，Boss 战斗再收 Boss怪且最多一个。`EnemyLineupProblem(type, ids)` 管整套阵容能不能开局：最多 4 个，每个都通过上面的规则，并且必须含「必需敌人」：普通战斗至少 1 个普通怪或杂鱼怪，精英战斗至少 1 个精英怪，Boss 战至少 1 个 Boss怪。`MapDef::PlayProblem()` 用它检查每个战斗节点，不合格的地图不能开局；节点设置页在放满 3 个而阵容仍缺必需敌人时，只列能补上必需敌人的选项。

### 2.10 `MapLibrary`——沙盒里的全部地图（`sandbox/map_library.h/.cc`，2.3）

```cpp
class MapLibrary {
 public:
  static MapLibrary CreateDefault();       // 只有「基础地图」
  static MapDef CreateChapter();           // 主线第一章「烬河渡口」，与沙盒地图库无关
  const std::vector<MapDef>& maps() const;
  const MapDef* Find(int id) const;
  MapDef* FindMutable(int id);
  int AddMap(std::string name);            // 带一个第 1 层关卡（打 1 只史莱姆），立刻可玩
  bool RemoveMap(int id);                  // 地图编号不复用
  std::string Serialize() const;
  static bool Parse(const std::string& text, MapLibrary* out);
};
```

**基础地图**：起点之后有两条分支可选（第 1 层），两条分支在第 2 层汇合，用来演示「一个关卡有多个前驱」：

| id | 层 | 关卡 | 敌人 | 前驱 | 后继 |
| --- | --- | --- | --- | --- | --- |
| 0 | 1 | 林间小径 | 小史莱姆 ×2 | 起点 | 2 |
| 1 | 1 | 岩石洞窟 | 甲壳虫、小史莱姆 | 起点 | 2 |

**主线第一章**（2.10）：`MapLibrary::CreateChapter()` 返回固定地图「烬河渡口」：第 1 层「浅滩哨卡」（甲壳虫 + 史莱姆）→ 第 2 层二选一「旧船仓」（铁宝箱）或「孢子林」（精英·半兽人、孢子花）→ 第 3 层「龙火渡口」（Boss 火龙）。它不写进沙盒，旧地图或空地图库都能开局；选地图页右上角「第一章 · 烬河渡口」按钮调用 `StartNewRun(SelectedHero(), MapLibrary::CreateChapter())`，沙盒为空时提示「沙盒暂无地图，可直接进入第一章」。
| 2 | 2 | 峡谷出口 | 史莱姆 | 0、1 | 无 |

**存取算法**：地图保存为按行的 `key=value` 文本（第一行 `STS-MAPS 2`），`map=` 开始一张地图，`node=` 开始一个关卡，其后的 `title/layer/layout_y/type/chest/text/enemy/next` 属于当前关卡，`enemy` 和 `next` 可重复；`type` 的商店写成 `shop`，读取时仍认旧文件里的 `rest`；`layout_y` 只在手动摆放过的节点上出现（范围 50 到 100000），旧版程序读到会当作未知字段忽略。值里的反斜杠和换行写成 `\\`、`\n`、`\r`，所以名称和事件描述里可以含任意字符。读取时先建好全部关卡并 `CompactLayers()` 补齐空层，再用 `AddEdge` 逐条连接，因此文件里同层连接、返回前面层的连接、指向不存在关卡的连接都会被拒绝，整个读取失败且不改动原来的地图库（失败时回到基础地图）。唯一的例外是旧文件里的跳层连线：`AddEdge` 返回 `kSkippedLayer` 时仍把它保留下来（重复的除外），让玩家能在编辑器里看到并断开，但 `PlayProblem()` 会阻止这张地图开局。未知的 key 被忽略，方便以后加字段。

**旧文件的迁移**：第一版文件头是 `STS-MAPS 1`，没有 `layer`，起点是一个普通关卡的树。读取时按连接给每个关卡分层（无前驱的是第 1 层，其余取「前驱最大层 + 1」，用反复松弛直到不再变化；超过 `kMaxLayers` 层或一直变化即有环，读取失败），旧起点于是成为第 1 层的唯一关卡。保存时一律写成第 2 版。

文件位置：`FileUtils::getWritablePath() + "sandbox_maps.txt"`（Linux 下是 `~/.config/SpireEchoes/sandbox_maps.txt`），由界面层的 `scenes/session.cc` 读写，`combat/`、`run/`、`sandbox/` 本身不接触文件系统。第一次启动没有文件时使用基础地图；每次修改后立即保存。

### 2.11 `Run`——一局游戏（`run/run.h/.cc`，2.2；2.3 起按所选英雄和地图创建）

`Run` 持有所有「比一场战斗活得久」的东西：英雄、卡组、关卡图、通关进度。它是持续状态管理的唯一负责人。

```cpp
enum class RunState { kChoosingLevel, kInBattle, kWon, kLost };

struct Settlement {              // 一场战斗结束后的结算
  int level_id = 0;
  bool won = false;
  combat::BattleSummary summary;
  int hero_hp = 0;
  int hero_max_hp = 0;
  bool run_finished = false;     // 通关最后一关或失败
  int gold_earned = 0;           // （2.8）本关金币：每个敌人按标签 1/2/5/20
  int gold_total = 0;
  std::optional<combat::RelicInfo> relic_reward;   // 精英、Boss 胜利的新遗物
  int compass_heal = 0;                            // 岔路罗盘的回血
};

using ShopItem = sandbox::ShopItem;   // 定义在 map_def.h：商品的稳定位序，不得重排
struct PurchaseResult { bool ok; std::string message; };   // message 是一句提示
struct RewardCard { std::string card_id; bool taken; std::string reason, synergy;
                    int Weight() const; };   // reason = 职业偏好，synergy = 遗物配合；权重 = 1 + 两者各 1
struct ChestReward { ChestTemplate type; int gold; std::optional<RelicInfo> relic; bool pool_empty; };

class Run {
 public:
  // （2.3）hero_slot 是选中的英雄栏位；map 是沙盒地图的一份副本，游玩期间
  // 编辑沙盒不会影响这一局。
  Run(std::uint32_t seed, int hero_slot, sandbox::MapDef map);
  // （2.7）直接用英雄配置创建，自定义英雄走这个构造函数。
  Run(std::uint32_t seed, HeroTemplate hero, sandbox::MapDef map);

  RunState state() const;
  const combat::Hero& hero() const;
  const combat::Deck& deck() const;
  const sandbox::MapDef& map() const;
  int hero_slot() const;                             // 自定义英雄为 -1
  const HeroTemplate& hero_template() const;         // 「重新开始」用它重建
  const std::vector<int>& available_levels() const;  // 现在可选的关卡
  const std::vector<int>& cleared_levels() const;    // 已通过，按顺序

  // 只有 id 在 available_levels() 里、且是有敌人的战斗类关卡才成功：
  // 造出该关的 Battle（敌人由 id 经图册造出，重名的加「甲、乙」后缀），
  // 进入 kInBattle。
  combat::Battle* EnterLevel(int id);
  // （2.3）宝箱、特殊事件暂未实现（商店见 EnterShop）：直接记为通过，开放后继关卡；
  // 没有后继则通关。对战斗类关卡或不可选的关卡返回 false。
  bool PassLevel(int id);                  // 只放行事件；宝箱必须走 OpenChest
  std::optional<ChestReward> OpenChest(int id);   // 开宝箱：金币、可能的遗物，立即完成该节点
  bool ShopOffers(ShopItem item) const;    // 当前商店是否上架
  bool AtShopStop() const;                 // 停在商店，等玩家点「下一关」
  bool AdvanceShop();                      // 结束购物、开放后继；LeaveShop 只回地图，不前进
  std::string Checkpoint(int pending = -1) const;                  // 序列化存档
  static std::shared_ptr<Run> Restore(const std::string& data, std::uint32_t seed);
  std::vector<combat::RelicInfo> EquippedRelics() const;  bool HasRelic(combat::RelicId id) const;
  combat::Battle* battle();
  int current_level() const;

  // 战斗结束后调用：记录结果、推进状态。战斗未结束返回 nullptr；重复调用
  // 返回同一份结算，不会重复推进。
  const Settlement* Settle();

  // （2.8）金币、战斗后选牌、商店。
  int gold() const;
  const std::vector<RewardCard>& reward_cards() const;   // 最多 3 张，进下一关前有效
  const combat::Battle* battle() const { return battle_.get(); }   // 只读访问，供遗物图鉴统计本场记录
  bool TakeRewardCard(std::size_t index);                // 加入牌组，三张里只能拿一张
  bool EnterShop(int id);          // 进入可选的商店，开放 Buy；本关尚未通过
  PurchaseResult Buy(ShopItem item);
  bool LeaveShop();                // 离开商店并通过本关，开放后继
  int shop_level() const;          // 正在逛的商店，没有为 -1
  bool strength_potion_pending() const;
};
int ShopPrice(ShopItem item);      // 4 / 8 / 8 / 6 / 4 / 10（恢复、力量、魔法、藤甲、肾上腺素、金钟罩）
const char* ShopItemName(ShopItem item);
```

状态转移：

```
kChoosingLevel --EnterLevel(id)--> kInBattle --Settle(胜, 还有后继)--> kChoosingLevel
                                           |--Settle(胜, 无后继)----> kWon
                                           +--Settle(败)-------------> kLost
```

`Settle()` 的算法：

1. 战斗没结束返回 `nullptr`；已经结算过直接返回上次的结果。
2. 读取 `Battle::summary()`、英雄当前生命，写入 `Settlement`。
3. 英雄**生命原样保留**，清空护盾与全部状态（`ClearStatuses`）、回满能量（它们只属于单场战斗）。
4. （2.8）胜利时把本关敌人的 `GoldForTag` 之和加进金币（有铜铃钱袋再 +2；本关有多条出口且有岔路罗盘则回 3 点生命）；精英、Boss 胜利时 `AwardRelic` 发一件掉落遗物；本关之后还有后继关卡时，用 `RollRewards` 加权抽 3 张：候选是名字不在牌组里、且不是消耗牌的图鉴牌；符合当前英雄偏好（`RewardReason`：战士高费主动牌、护卫防御、刺客施毒或过牌或低费主动牌、法师技能或冰冻灼烧、猎人回复或眩晕冰冻）的权重 2，其余 1，并带上职业技能推荐理由；`RelicReason` 再看已装备的遗物给每张牌至多一条「遗物配合」理由（按手牌数缩放的牌配旧手札/星图卷、有护盾的牌配流云绸、低费主动牌配赤羽笔、有伤害的牌配铸铁印、高费牌配曜石核心/潮汐钟/朝露电池，按此顺序先命中先得）。`RewardCard::Weight()` = 1 + 职业理由 + 遗物理由，因此同时符合两者的牌权重为 3。
5. 失败 → `kLost`，可选关卡清空；胜利 → 把本关加入 `cleared_levels_`，可选关卡设为本关的 `next`；`next` 为空则 `kWon`，否则回到 `kChoosingLevel`。

**持续状态如何保证：**

| 状态 | 保存在 | 跨关卡行为 |
| --- | --- | --- |
| 英雄生命 | `Run::hero_` | 不回血，下一关带着剩余生命进入 |
| 金币、待用的力量药水 | `Run::gold_`、`strength_potion_pending_` | 一直保留；力量药水在下一次 `EnterLevel` 时交给 `Battle::GrantStrength(1, 5)` 并清除 |
| 卡组 | `Run::deck_` | 同一个 `Deck`，下一场 `Reset()` 把手牌、弃牌堆收回抽牌堆再洗牌；消耗堆在 `Reset()` 时清空，用掉的消耗牌本局不再回来 |
| 遗物、金币 | `Run::relics_`、`gold_` | 一直保留，`drops_` 按获得顺序记录掉落遗物 |
| 手牌 | `Deck` | 回合结束整手弃掉；战斗结束后下一场开始前被收回，不会残留 |
| 能量 | `Hero` | 每个玩家回合开始回满，结算时也回满 |
| 护盾与状态 | `Combatant` | 护盾自己回合开始清零；状态在结算时全部清空，不带入下一关 |
| 敌人 | `Battle::enemies_` | 每场战斗按关卡配置新建，死亡即移除，不带入下一关 |

**起始牌组**由英雄决定：

```cpp
// 优先用英雄自带的 card_ids，否则取预设卡组 deck_id；两者都没有可用的牌时回退为
// 4 打击、4 防御、1 劈砍、1 重击的战士牌组。
std::vector<combat::CardSpec> DeckRecipeForHero(const HeroTemplate& hero);
std::vector<combat::CardSpec> DeckRecipeForSlot(int hero_slot);
```

`Run` 的构造函数把配方交给 `MakeCard` 造成 `Deck`。预设英雄在构造时按名称找回自己的栏位，所以「重新开始」仍然能回到同一个栏位。

### 2.12 `HeroTemplate`——英雄栏位（`run/hero_roster.h/.cc`，2.3；2.7 重做）

```cpp
inline constexpr int kHeroSlotCount = 5;   // 角色选择页的预设栏位数

struct HeroTemplate {
  std::string name;
  std::string role;                        // 定位，只做展示
  int max_hp = 30;
  int base_energy = 3;
  int deck_id = 1;                         // 指向 gallery::PresetDecks()
  std::vector<std::string> card_ids;       // 自定义英雄的卡牌 id，非空时优先于 deck_id
};

HeroTemplate HeroForSlot(int slot);        // 栏位 -> 英雄配置，越界返回第一个
```

| 栏位 | 英雄 | 生命 | 能量 | 定位 | 预设卡组 |
| --- | --- | --- | --- | --- | --- |
| 0 | 战士 | 80 | 3 | 劈砍 / 重击 / 均衡 | 战士 |
| 1 | 护卫 | 90 | 3 | 格挡 / 盾击 / 急救 | 护卫 |
| 2 | 武者 | 70 | 3 | 七伤拳 / 自在极意 / 蓄力 | 武者 |
| 3 | 法师 | 65 | 3 | 冰冻 / 灼烧 / 全体攻击 | 法师 |
| 4 | 猎人 | 70 | 3 | 巫毒 / 回复 / 控场 | 猎人 |

猎人的生命和能量需求里没有给，按 70 生命、3 能量设定。

预设英雄在 `Run` 构造时装备各自的初始遗物（自定义英雄没有）：战士熔火徽章、护卫余烬护符、武者气沉丹田、法师星辉水晶、猎人森林之心。

自定义英雄不占栏位：名称、定位、生命（20 到 200，步长 10）、能量（1 到 5）和卡牌列表由玩家填写，保存在会话里的 `HeroTemplate`，卡牌列表取自任意一套预设或自定义卡组。

### 2.13 `CardCatalog`——图鉴卡牌（`gallery/card_catalog.h/.cc`，2.7）

```cpp
struct CardEntry {
  std::string id;                 // 稳定编号，自定义卡组按它保存
  combat::CardKind kind;  std::string name;  int cost;
  std::string description;        // 卡面短文本，如「4伤 冰冻」
  std::string detail;             // 图鉴放大预览里的完整说明
  // 其余字段与 combat::CardSpec 一一对应（damage、hits、block、burn、freeze ...）
};
combat::CardSpec ToCardSpec(const CardEntry& entry);   // 转成战斗层要的纯数据

class CardCatalog {
 public:
  static const CardCatalog& Default();    // 只读
  const std::vector<CardEntry>& entries() const;
  const CardEntry* Find(const std::string& id) const;
};
```

图鉴有 26 张牌，卡面只写短描述，详细解释（括号里的机制说明）只在点开卡牌时显示，选中战斗手牌时也显示在手牌左侧。类别：红 = 主动、蓝 = 被动、绿 = 技能、灰 = 消耗。

| 费用 | 卡牌（id）与类别 | 卡面 |
| --- | --- | --- |
| 0 | 疾走（`quick_step`，绿） | 重抽 1 张牌 |
| 0 | 肾上腺素（`adrenaline`，灰） | 回满能量 |
| 1 | 打击（红）、防御（蓝） | 6伤、5防 |
| 1 | 狂袭（`frenzy`，绿） | 重抽所有手牌 |
| 1 | 冰霜、火花（红） | 4伤 冰冻、4伤 灼烧（灼烧每回合扣 2 血，持续 2 回合） |
| 1 | 巫毒（`poisoned_blade`，红） | 2伤×n 中毒（对所有敌人 2 伤并中毒 2 回合，每回合攻击 -2） |
| 1 | 急救（`first_aid`，绿） | 回4血 |
| 1 | 重整旗鼓（`regroup`，绿） | 清除负面状态（已降为 1 费） |
| 1 | 冲击（`impact`，红） | 手牌数×2伤 |
| 1 | 背水一战（`last_stand`，红） | 6伤，生命低于 20% 时 12伤 |
| 2 | 重击、劈砍、盾击、雷击、七伤拳（红） | 8伤 眩晕、6伤×2（目标及其身后）、8防 4伤、4伤×n（所有敌人）、12伤 自伤4 |
| 1 | 猎网（`hunting_net`，灰） | 清除飞行状态（清空所有飞行怪的飞行层数，使其眩晕并取消当前意图；商店可买，使用后消耗） |
| 2 | 茹毛饮血（`blood_feast`，红） | 4伤 回4血 回1能量 |
| 2 | 复仇（`revenge`，红） | 伤害 = 上回合实际失血 |
| 2 | 自在极意（`ultra_instinct`，蓝） | 5防 心流（2 费；打出后至少剩 1 点能量；回合结束必定闪避下一次攻击） |
| 2 | 藤甲（`rattan_armor`，灰） | 10防 荆棘（火攻扣血时脱落） |
| 2 | 血之契约（`blood_pact`，灰） | 0 费，回复上回合实际失血；商店 10 金币 |
| 3 | 铜墙铁壁（`iron_wall`，蓝） | 20防 固守（下回合保留剩余格挡，仅禁用主动牌） |
| 3 | 全神贯注（`focus`，红） | 9伤 专注 |
| 3 | 金钟罩（`golden_bell`，灰） | 无敌：下一回合内无视所有伤害 |

数值表里放不进列的效果（冰冻、灼烧、范围、消耗、火属性等）在 `BuildEntries()` 里按 id 单独补上，保持表格可读。

### 2.14 `DeckLibrary`——预设卡组与自定义卡组（`gallery/deck_library.h/.cc`，2.7）

```cpp
struct DeckEntry {
  int id;  std::string name, description;
  std::vector<std::string> card_ids;      // 每张牌一项，五张打击就是五个 "strike"
};
const std::vector<DeckEntry>& PresetDecks();   // 四套预设卡组，各 10 张，只读

class DeckLibrary {                             // 玩家自建的卡组
 public:
  const std::vector<DeckEntry>& custom_decks() const;
  bool AddDeck(std::string name, std::vector<std::string> card_ids);   // 名称或牌为空返回 false
  bool RemoveDeck(int id);                      // 编号不复用
  std::string Serialize() const;
  static bool Parse(const std::string& text, DeckLibrary* out);
};
```

| 编号 | 卡组 | 构成 |
| --- | --- | --- |
| 1 | 战士 | 打击×4、防御×4、劈砍、重击 |
| 2 | 护卫 | 打击×4、防御×4、盾击、急救 |
| 3 | 武者 | 打击×5、防御×3、七伤拳、自在极意 |
| 4 | 法师 | 打击×3、防御×4、冰霜、火花、雷击 |
| 5 | 猎人 | 打击×4、防御×4、巫毒、茹毛饮血 |

`DeckLibrary::UpdateDeck(id, name, card_ids)` 替换某套自定义卡组的名称和牌（名称空或没有牌返回 `false` 且不改动）；卡组页详情页的「编辑卡组」通过 `SetEditingDeckId` 让编辑页载入这套卡组，保存时走 `UpdateDeck`。

自定义卡组保存为按行的 `key=value` 文本（第一行 `STS-DECKS 1`，`deck=` 开始一套，其后 `name=`、可重复的 `card=`），转义规则与地图文件相同，未知 key 被忽略。文件位置为 `FileUtils::getWritablePath() + "deck_library.txt"`，由 `scenes/session.cc` 读写，`gallery/` 本身不接触文件系统。

### 2.15 `Relic` 与 `RelicManager`——遗物（`combat/relic.h/.cc`、`relic_manager.h/.cc`，2.9）

```cpp
enum class RelicId { kEmberCharm = 1, ..., kForestHeart, kDawnCell = 101, ... kCompass = 115 };   // 存档用编号，不得重排
enum class RelicCategory { kEnergy, kGold, kAttack, kDefense, kDraw, kHealth, kMap };
enum class RelicRarity { kCommon, kRare, kLegendary };
struct RelicInfo { RelicId id; RelicCategory category; RelicRarity rarity;
                   std::string name, description; bool starter; int priority; };
struct RelicCardEvent { CardKind kind; Combatant* poisoned; bool applied_element; };   // 只在回调内借用

class Relic {                                     // 抽象基类，事件钩子默认什么也不做
 public:
  virtual const RelicInfo& info() const = 0;
  virtual void OnBattleStart(Hero&, BattleLog&);   virtual void OnTurnStart(Hero&, BattleLog&);
  virtual void OnCardPlayed(const RelicCardEvent&, Hero&, BattleLog&);
  virtual void OnTurnEnd(Hero&, BattleLog&);       virtual void OnBattleWon(Hero&, BattleLog&);
};
const std::vector<RelicInfo>& DropPool();          // 15 件掉落遗物，不含初始遗物
std::unique_ptr<Relic> MakeDropRelic(RelicId id);

class RelicManager {                              // 玩家已装备的遗物，拒绝空指针和重复
 public:
  bool AddRelic(std::unique_ptr<Relic>);  bool HasRelic(RelicId) const;
  std::vector<RelicInfo> EquippedInfo() const;     // 复制展示数据，界面不持有遗物指针
  void OnBattleStart(...);  void OnTurnStart(...);  void OnCardPlayed(...);  void OnTurnEnd(...);  void OnBattleWon(...);
};
```

管理器按 `priority`（小的先）触发各事件。5 件初始遗物各是一个子类：余烬护符（开战 +5 护盾）、熔火徽章（每回合首次打出主动牌 +2 护盾）、武者专属「气沉丹田」（`QiDanTian`，`RelicId::kQiDanTian = 6`；`OnTurnEnd` 时把剩余 x 点能量转为 `AddStrength(2 * x)`，力量累积到后续回合）、星辉水晶（每场首次打出技能牌或施加冰冻、灼烧 +1 能量）、森林之心（胜利回 3 点生命）；旧「淬毒獠牙」已于 2.16 删除。15 件掉落遗物共用一个按 `RelicId` 分支的类，分七类：

| 类别 | 遗物（稀有度） |
| --- | --- |
| 能量 | 朝露电池（普通，开战 +1 能量）、潮汐钟（稀有，每 3 回合 +1）、曜石核心（传说，每回合开始 +1） |
| 进攻 | 铸铁印（稀有，开战 +1 力量）、赤羽笔（传说，每打出 3 张主动牌 +1 力量）、荆棘种（普通，开战 +1 荆棘） |
| 防御 | 贝壳扣（普通，开战 +4 护盾）、流云绸（稀有，开战 +1 敏捷）、暮色城墙（传说，回合结束无护盾时 +5） |
| 抽牌 | 旧手札（普通，首回合多抽 1 张）、星图卷（稀有，偶数回合多抽 1 张） |
| 血量 | 甘露瓶（普通，开战回 2）、长青根（稀有，开战 +2 再生） |
| 金币 | 铜铃钱袋（普通，每场胜利 +2 金币） |
| 地图 | 岔路罗盘（稀有，战胜多出口关卡回 3 点生命） |

**获得方式**（`Run::AwardRelic`）：精英胜利走低档，Boss 胜利走高档；候选是还没有的掉落遗物，权重按稀有度（低档 普通 6 / 稀有 3 / 传说 1，高档 1 / 4 / 8），符合英雄偏好类别（战士进攻、护卫防御、刺客抽牌、法师能量、猎人血量）的权重翻倍；宝箱传入 `rarity`（`run::ChestRelicRarity`：木→普通、铁→稀有、金→传说），只从同档次的未获得遗物中等概率抽取；全部集齐或该档次已抽完时返回空，界面显示「已集齐」。

**宝箱**：`OpenChest` 发金币（木 3–6、铁 6–10、金 10–16）并必定从对应档次（木普通 / 铁稀有 / 金传说）随机抽取一件遗物；结算后立即完成该节点并存档，结果由 `ShowChestReward` 场景显示。

**商店上架**：`NodeDef::shop_stock`（`std::bitset<8>`，位序即 `ShopItem` 的值，`kHuntingNet = 6` 猎网 10 金币，`kBloodPact = 7` 血之契约 10 金币，买下后加入牌组）记录这家商店卖什么，旧地图全部上架；文件里写成 8 位 `shop_stock=01010111`，读到更短的旧串时把缺少的商品补为已上架。`Buy` 前先 `ShopOffers` 检查；节点设置页的商店面板用八个按钮切换上架。商店可反复进入，点地图上的「下一关」（`AdvanceShop`）才算结束购物。

### 2.16 单机存档（`run::Run::Checkpoint/Restore`、`scenes/session.cc`，2.9）

主菜单「开始单机游戏」进入单机页（`SceneId::kSinglePlayer`）：「新游戏」走选英雄、选地图；「继续之前游戏」恢复存档。存档文件为 `getWritablePath() + "single_player.sav"`，格式 `SPIRE-RUN-2`：英雄配置、当前生命、金币、力量药水、待进入的关卡、自带卡牌 id、剩余牌组 id、已通过关卡顺序、掉落遗物顺序，以及这局地图的文本（`MapLibrary::SerializeMap`），最后一行 `END`。存档点只在地图位置上：`SaveProgress` 在进入关卡、购买、领奖、开宝箱、回地图或主菜单时调用，战斗进行中不写（保留战前存档），通关或失败写 `FINISHED`；写入先写 `.tmp` 再改名，失败时页面提示。`Restore` 不重放奖励和战斗，只沿路线逐个 `CompleteLevel`，任何一项校验失败（版本、数值范围、卡牌 id、地图可玩性、路线可达）都返回空指针。读取兼容旧的 `SPIRE-RUN-1`（没有遗物行）。

### 2.17 双人联机（`coop/coop_game.h`、`scenes/lan_room.h`、`scenes/multiplayer_scene.cc`，2.10，2.12 改为复用单机）

联机把规则和网络分开：`sts::coop::Game` 是纯逻辑（不依赖 cocos2d 和 socket，可在 Linux 编译 `tests/coop_test.cc`），`Room` 只做非阻塞 TCP 收发（`#ifdef _WIN32` 用 Winsock，其他平台用 POSIX 套接字，接口由 `SocketHandle`、`SetNonBlocking`、`CheckConnect`、`ParseIpv4` 等小工具统一），`MultiplayerScene` 只显示，不区分平台。玩家说明见 `docs/lan-coop.md`。

**`Game`**（`coop/coop_game.h`）——双英雄共用单机规则的状态机，阶段 `kLobby → kMapSelect → kMap → kBattle → kRewards（或直接 kMap）→ … → kVictory / kDefeat`。**只有房主执行规则**（`Apply(0, cmd)`），队友的 `Game` 只承载房主下发的展示快照（`ViewCodec` 解码）：

- `Member`：单机英雄模板（`run::HeroForSlot` 五选一，可选相同）、`combat::Hero`、`combat::Deck`（`run::MakeStarterCards`）、`combat::RelicManager`（`run::MakeStarterRelic`）、本次掉落的遗物 `drops`、奖励牌 `rewards`、`reward_pick`、`ready`、`rematch`。
- 地图来自沙盒：双方准备后 `BeginRun` 进入 `kMapSelect`，房主 `SelectMap(map)` 检查 `PlayProblem()` 后设置 `map_` 与 `available_ = map_.FirstLayer()` 并进入 `kMap`；可选节点 `available_levels()`，已过节点 `cleared_levels()`。战斗进入时 `run::BuildEnemies(*node, rng_)` 生成敌人，构造 `combat::Battle(std::vector<BattleHero>, enemies)` 并 `Start()`。宝箱用 `run::RollChestGold`、`ChestYieldsRelic` 和 `run::AwardRelic`。
- 战斗结算沿用单机：胜利按 `run::GoldForNode` 发金币（每名持有聚宝袋的英雄 +2），岔路持有罗盘者回 3 血；精英/Boss 每人用 `run::AwardRelic` 掉一件遗物；非终关每人用 `run::RollRewardCards` 生成 3 张奖励牌（带单机推荐理由），两人都确认一张（`X/Y/Z`，不可跳过）后完成本关；没有后续节点时直接 `SettleVictory` 进入结算，不发奖励牌。任一人倒下（`Battle` 的多座位失败判定）即 `kDefeat`。
- 选角时洗牌用由「房间种子 + 座位 + 英雄槽」派生的局部 `std::mt19937`，不共用全局 `rng_`。其余随机（建敌人、奖励、遗物）只在房主指令触发后按固定顺序推进。
- 指令编码：大厅 `'1'..'5'` 选英雄、`R` 准备；地图 `a`..`z` 选 `available_levels()` 的第 0..25 项（`Game::LevelCommand`，任一玩家在单机关卡地图场景里点击）；战斗 `E` 结束行动，出牌 `128 + 手牌槽 × 4 + 目标序号`，待重抽时 `168 + 手牌槽`（字节超过 127，统一按 `unsigned char` 比较）；奖励 `X/Y/Z` 选 0..2；结算 `N` 同意再战（双方都点后从 `rng_` 取新种子并 `Reset`）。`Refusal(seat)` 给本机玩家未生效指令的原因。

**多英雄 `combat::Battle`**（2.12）：新增 `struct BattleHero { Hero* hero; Deck* deck; RelicManager* relics; }` 与 `Battle(std::vector<BattleHero>, enemies)`，单英雄构造仍保留并委托给它；`kMaxSeats = 2`。座位接口 `TryPlayCard(seat, index, target)`、`EndPlayerTurn(seat)`、`awaiting_redraw(seat)`、`ChooseRedraw(seat, index)`、`attack_locked(seat)`、`deck(seat)`、`hero(seat)`、`summary(seat)`；不传座位的旧接口等价于座位 0，单机行为不变。一轮流程：座位 0 回合 → 座位 1 回合 → `RunEnemyPhase`（敌人通过 `Enemy::TakeTurn(const std::vector<Hero*>&)` 攻击所有存活英雄）→ 下一轮。任一英雄死亡即失败；胜利时对每个座位的遗物触发 `OnBattleWon`。

**`run` 导出函数**（2.12）：`MakeStarterRelic`、`MakeStarterCards`、`BuildEnemies`、`GoldForNode`、`RewardReason`、`RelicReason`、`RollRewardCards`、`AwardRelic`、`RollChestGold`、`ChestYieldsRelic`，`Run` 自身也改为调用它们，保证单机与联机完全同一条代码路径。

**`ViewCodec`**（`coop/view_codec.h`）：联机状态快照编解码。固定宽度大端整数，字段长度上限 4 MB；`template<class... T> void Fields(T&... v) { (Field(v), ...); }` 用折叠表达式统一读写任意字段组，`List` 统一处理带数量上限的列表；`Check` 失败抛 `std::runtime_error`，`Decode` 捕获后返回 `false`。解码先写入全新 `Game`，全部校验通过才 `std::move` 替换目标，避免半截快照污染当前对局。敌人解码为展示对象，行为永不调用。

**`Room`**（`lan_room.h`）——局域网单队友连接：

- 状态机 `kIdle → kListening（房主）/ kConnecting（客端）→ kHello → kOnline`（客端多一个 `kSync` 接收快照），断线进 `kClosed`（`can_retry()`）。TCP 端口固定 37641，非阻塞 `socket`/`bind`/`listen`/`connect`/`select`/`recv`/`send`，由 `AppDelegate` 在主线程每帧调用 `Poll(dt)`，`Flush()` 写 `pending_` 缓冲。Linux 监听前设 `SO_REUSEADDR`。两端字节协议一致，Windows 与 Linux 可互通。
- 握手：房主发 `H2 + 4 字节大端 session`，客端回 `G2 + 4 字节 session`（新房间为 0，原队友回原会话号），房主校验后进入 `kOnline` 并发送 `S` 快照。断线后自动重连：房主约 0.25 秒、队友约 2 秒后自动 `Retry()`，保留 `session_`。
- 请求与快照：客端 `Act(cmd)` 发送 `Q + 4 字节版本 + 1 字节阶段 + cmd`，同一时刻只允许一个未确认请求（`waiting_`）；房主校验版本与阶段（大厅/奖励/结算允许版本落后，战斗与选路必须匹配），执行 `Apply(1, cmd)` 后 `++revision_`，回 `A`（接受）或 `R`（拒绝）+ 当前版本 + 4 字节长度 + `ViewCodec` 快照；房主自己操作后主动发 `S + 版本 + 快照`。`SelectMap` 由房主调用后发 `S`。
- 心跳与超时：在线时约每 1 秒发 `.`；8 秒无响应暂停本地操作，12 秒无数据断开；连接/握手 10 秒、快照接收 30 秒超时。
- 旧版 `journal_` 重放协议与 `scenes/coop_match.h` 已移除（留存在不提交的 `archive/coop-legacy/`）。

**`MultiplayerScene`**（`multiplayer_scene.cc`）：Windows 与 Linux 都接 `Room`。入口只居中显示「创建房间」「加入房间」，点「加入房间」后才出现房主 IPv4（房间号）输入框与「加入」按钮；连接后进入与单机 `CharacterSelectScene` 共用的 `ui/hero_card` 横向英雄卡片界面（`AddHeroModule`、`HeroContentWidth` 与窗口尺寸），按已选英雄高亮，提示依次为「请选择英雄」→「已选择「X」，请点击准备」→「已准备，等待队友准备」，双方点准备后由房主选择主线或沙盒地图；「恢复房间」「重新连接」调用 `Room::Retry()`；按 `match()` 刷新界面，网络轮询由应用统一调度：大厅五名英雄按钮与准备；地图阶段不再自绘地图：`kMapSelect` 时自动打开 `MapSelectScene::CreateCoop()`，`kMap` 时自动打开 `LevelMapScene::CreateCoop()`；战斗区与单机 `GameScene` 共用 `ui/battle_layout`（状态/意图文字、面板与手牌说明位置、`ui::CreateUnitPanel`、`ui::BuildEnemyRow`、`ui::AddHandNote`、`ui::AddBattleLogLabel`、`ui::AddBattleMessageLabel`、`ui::AddBattlePileLabel`、`ui::AddEndTurnButton`、`ui::AddMapButton`、`ui::PileText`、`ui::SetBattleMessage`）：日志在左上角，两个英雄面板在左侧上下居中，右上敌人面板与左侧英雄面板都是 `TargetZone`，选中手牌后直接点击敌人或当前行动的英雄即可出牌（点错目标给出与单机相同的拒绝提示），不画额外目标按钮；手牌用 `CardView`（点选，大于 127 的指令字节由 `Room` 原样传输），选中牌的说明画在手牌正左侧，底部显示牌堆与「结束回合」；奖励页复用单机结算页的 `ui::BuildRewardCards`（`ui/reward_view`：三张牌、职业/遗物推荐、预选与「确认加入」，联机不可跳过），确认发送 `'X'+index`；结算页复用单机同一套 `ui::CreateResultView`（`ui/result_view`）显示胜利或失败与「再来一局」「返回主菜单」；「遗物」打开单机同一张 `ui::ShowRelicScreen`（`ui/relic_view`，按房主/队友标注已装备），「记录」为联机特有操作记录的本地翻页。离开场景时释放套接字。

---

## 3. 回合状态机与算法顺序

`BattlePhase` 的状态转移：

```
            Start()
 kSetup ──────────────> kPlayerTurn
                             │   EndPlayerTurn()
                             │   （敌人死亡或英雄死亡时直接去终局）
                             v
                        kEnemyTurn
                             │  所有敌人依次 TakeTurn、检查英雄死亡
                             │
                             +──────> kPlayerTurn（开始下一轮）
                             │
  任意时刻任一方 hp <= 0 ────┴──────> kVictory / kDefeat
```

具体调用顺序：

**`Start()`**

1. 记录开局英雄生命（供结算算损失），写日志「战斗开始：英雄 对阵 敌人们」。
2. `deck_.Reset()`：把全部卡牌收回抽牌堆并洗牌。若 `GrantStrength` 设过加成，英雄获得对应力量；第 `turns + 1` 回合开始时用 `RemoveStrength` 收回。
3. 对每个敌人调用 `ChooseNextIntent(hero)`，供玩家查看第一个意图。
4. 进入 `BeginPlayerTurn()`。

**`BeginPlayerTurn()`（私有）**

用一个循环实现，这样连续被跳过回合时不会递归：

1. `phase_ = kPlayerTurn`，`++turn_`，清空 `play_context_`。
2. 先记下上回合实际失血量（`total_hp_lost()` 相减，第 1 回合为 0）。英雄中毒则 `TickPoison()` 开启本回合攻击 -2；再 `TickBurn()` 扣 2 点。两步之后英雄死亡 → `kDefeat`，直接返回。
3. `ConsumeFreeze()` 记下「冰冻」；`hero_.OnTurnStart()`（固守时保留护盾，其余清盾与回合效果、回满能量）；第 1 回合此时才触发开战遗物（`RelicManager::OnBattleStart`），每回合再触发 `OnTurnStart` 遗物；然后 `ConsumeFortify()`。冰冻或固守 → `attack_locked_ = true`，本回合不能使用红色主动牌，蓝、绿、灰色牌照常用。**英雄的回合不再被跳过**，所以这里不再需要循环。
4. 抽 5 张牌；有旧手札（首回合）或星图卷（偶数回合）再多抽 1 张；日志写出被锁的原因，触发 `on_changed`。

`Battle(hero, deck, enemies, RelicManager* relics = nullptr)` 借用 `Run` 持有的遗物管理器；每次出牌后 `RecordCardPlayed` 把「牌类别、是否有目标中毒、是否施加冰冻或灼烧」组成 `RelicCardEvent` 交给遗物；回合结束触发 `OnTurnEnd`；胜利时 `FinishVictory` 触发 `OnBattleWon`（森林之心回血）。

**`TryPlayCard(index, target)`**

校验顺序固定为「战斗是否结束 → 回合 → 是否在等待重抽 → 索引 → 目标 → 主动牌是否被锁 → 能量」，任一步失败都**不扣能量、不弃牌、不改任何战斗数据**，只写 `last_message_`：

1. 战斗已结束 → `kBattleEnded`；`phase_ != kPlayerTurn` → `kNotPlayerTurn`；`awaiting_redraw()` → `kAwaitingRedraw`。
2. `CardAt(index) == nullptr` → `kInvalidHandIndex`。
3. `card->target() != target.side` → `kInvalidTarget`（消息形如「「打击」只能对敌人使用」）；打敌人时 `enemy_index` 已越界也是 `kInvalidTarget`（「这个敌人已经不在场上」）。
4. `hero_.CanAfford(cost)` 为假 → `kNotEnoughEnergy`。
5. 如果是选择类卡牌（疾走）：扣能量、把牌取出暂存到 `pending_choice_card_`，返回 `kAwaitingRedraw`；手牌已空则直接弃掉，返回 `kOk`。
6. 否则按 `scope` 解析目标列表：英雄自己；`kAllEnemies` 为所有存活敌人；`kTargetAndBehind` 为被选敌人加上它后面的一个；其余为被选的那一个。`deck_.PlayCard(index, hero_, 目标列表, log_, play_context_)` 扣能量并结算，牌按是否消耗归档。
7. 更新 `play_context_` 的攻击、技能、总出牌计数，累计 `cards_played_`。
8. `RemoveDeadEnemies()`：`std::stable_partition` 把死敌移出 `enemies_`，逐个写「X 被击败」。随后英雄死亡 → `kDefeat`（优先于胜利）；敌人全灭 → `kVictory`。
9. 触发 `on_changed`，返回 `kOk`。

**`ChooseRedraw(index)`**：没有待选牌或索引越界返回 `false`；否则 `deck_.RedrawCard(index)` 弃掉所选牌并抽一张，把暂存的疾走归档，清除等待状态。

**`EndPlayerTurn()`**

1. 仅当 `phase_ == kPlayerTurn` 且不在等待重抽时才继续。
2. `FinishPlayerActionPhase()`：整手牌弃掉；再生结算；心流结算（心流存在即获得下一次闪避）；英雄的虚弱、脆弱、专注各减一层；`BeginDefensePhase()` 让敌人阶段新加的易伤不在本阶段结束时被扣。
3. `RunEnemyPhase()`：`phase_ = kEnemyTurn`，按 `enemies_` 顺序依次 `TakeTurn(hero_, log_)`。英雄死亡 → `kDefeat`，后面的敌人不再行动。行动中被毒或烧死的敌人当场移除。敌人全灭 → `kVictory`。
4. 之后英雄的易伤减一层；每个敌人的眩晕推进一步（`TickStunEndOfOpponentTurn`）并 `ChooseNextIntent`。
5. 战斗没有结束则进入 `BeginPlayerTurn()`。

**胜负判定**：任何一次伤害结算之后立即检查 `hp <= 0`；英雄死亡优先结束战斗，不再结算后续效果（包括多目标牌的后续目标）；每个敌人独立死亡并被移除，场上敌人全部死亡才算胜利。

**跑局流程**（2.2，由 `Run` 与场景配合完成）：

1. （2.3）主菜单点「开始单机游戏」→ 选预设英雄，或点最右边的「自定义英雄」创建 → 选地图（沙盒里可玩的地图）→ 新建 `Run(seed, 英雄配置, 地图副本)` → 关卡地图：起点是固定入口，不是关卡，一开始可选的是第 1 层的所有分支。
2. 点战斗类关卡 → `Run::EnterLevel(id)` → 进入战斗界面，`Battle::Start()`；点商店 → `Run::EnterShop(id)` → 商店页，「离开商店」调用 `LeaveShop`；点宝箱 / 特殊事件 → `Run::PassLevel(id)` 直接通过，回到地图。
3. 战斗结束 → 界面调用 `Run::Settle()` → 显示结算（用时回合数、打出牌数、击败敌人数、剩余/损失生命、获得金币），胜利且还有后继时在结算下方列出 3 张可选新卡，三张里最多拿一张，点一张就 `TakeRewardCard`，已拿的显示「已加入牌组」，其余变灰。
4. 胜利且还有后继 →「选择下一关」回到地图，已通过的关卡变暗，只剩刚通过关卡的后继可点（汇合的关卡可以从任一前驱进入）；最后一关胜利显示「通关」；失败显示「失败」并可「重新开始」（用同一份英雄配置和同一张地图新建 `Run`，自定义英雄也保留自己的名称、属性和卡组）；最后一关是非战斗关卡时，通过后直接在地图页显示「通关」。

---

## 4. 继承与多态：设计意图说明

| 基类 | 派生类 | 虚函数 | 为什么这样设计 |
| --- | --- | --- | --- |
| `Combatant`（抽象） | `Hero`、`Enemy` 及其子类 | `OnTurnStart`（纯虚） | 生命、护盾、状态、伤害结算只实现一次，规则不可能在英雄和敌人之间漂移 |
| `Enemy`（抽象） | `Slime`、`Shellback`、`Orc`、`SpecialAttacker` | `ChooseIntent`、`ExecuteIntent`（均纯虚） | `Battle` 通过 `Enemy&` 驱动一组敌人；`TakeTurn` 固定「中毒、灼烧、清护盾、跳过判断、执行、再生」的顺序，新增敌人只写子类 |
| `Card`（抽象） | `AttackCard`、`DefendCard`、`EffectCard` | `Play`、`Description`（纯虚）、`target`（构造时固定的数据） | 牌堆只保管 `unique_ptr<Card>`，出牌时不写 `if (kind == attack)` 分支；新效果只在 `EffectCard` 里加一段，不动 `Deck` 与 `Battle` |

写作要求：

- 覆写一律写 `override`，不写 `virtual`；基类析构函数声明为 `virtual ~X() = default;`。
- 基类构造函数 `protected`，禁止直接实例化抽象类。
- 派生类使用 `final`，表示不再往下派生。
- 不允许在基类里用 `typeid`、`dynamic_cast` 或自建类型标签来区分具体类型；需要区分「我方/敌方」时用基类指针的归属关系，需要区分目标归属时读 `Card::target()`，需要区分卡牌类型时用 `kind()` 只做界面配色，不做逻辑分支。

**要满足的 C++ 特性（答辩可写）**

1. **类与继承、多态**：`Combatant → Hero/Enemy → Slime/Shellback/Orc/SpecialAttacker`、`Card → AttackCard/DefendCard/EffectCard`，严格按上表。
2. **STL 容器与智能指针**：`std::vector<std::unique_ptr<Card>>` 管理四个牌堆，所有权单一且随 `Deck` 析构自动释放；`std::vector<std::string>` 保存日志。
3. **函数对象**：`Battle::SetOnChanged(std::function<void()>)` 用于状态变化通知，界面不必继承 `Battle`。
4. **枚举类**：`BattlePhase`、`PlayResult`、`CardKind`、`IntentKind`、`TargetSide` 全部用 `enum class`，避免裸 `int` 状态码。
5. **工厂函数与描述结构**：`MakeCard(CardSpec)`、`MakeEnemy(EnemySpec)` 让关卡、图鉴和卡组配方只写数据，不依赖具体类；`CardCatalog`、`EnemyCatalog` 用只读的单例表保存这些数据。
6. **模板/算法库**：`std::shuffle`、`std::min/max`、`std::move` 与 `std::mt19937` 完成可复现的洗牌；`std::optional<std::size_t>` 表示「当前没有选中的牌」。

---

## 5. 表现层改造（`scenes/game_scene` 与 `ui/`）

`GameScene` 从占位页改造成战斗界面，持有一个 `std::unique_ptr<combat::Battle>`。

界面元素与刷新规则：

| 区域 | 内容 | 刷新时机 |
| --- | --- | --- |
| 左侧英雄面板 | 名称、血条（含灰色护盾层与「（护盾 N）」）、「能量 当前/上限」，后面跟英雄身上的状态，如「易伤 2  中毒 1  心流」（`StatusText`，只列层数大于 0 的状态） | 每次 `on_changed` |
| 右侧敌人面板 | （2.2）每个活着的敌人一个面板，按数量整体居中：名称、血条（同上）、各自的意图文字「意图：攻击 6」或「意图：防御 5」，下一行是该敌人的状态文字；死亡的敌人不再有面板。（2.3 修订）敌人一行最宽 860 像素：每个面板占 280 像素，敌人多到放不下时（如 4 个）所有面板按 `槽宽 / 280` 等比缩小，保证不超出页面 | 每次 `on_changed` |
| 底部手牌区 | 每张牌一个 `CardView`：名称、费用角标、卡面短描述（如「4伤 冰冻」）；能量不足、或攻击牌被锁时变灰；选中的牌金色双框并上抬；选中有注释的牌时，注释（`Card::note()`，来自图鉴的 `detail`）显示在手牌左侧，手牌太多放不下时移到手牌左上方 | 每次 `on_changed` |
| 右下角 | 「结束回合」按钮 | 每次 `on_changed`；非玩家回合或战斗结束时禁用 |
| 左上方日志区 | `BattleLog::Last(4)` | 每次 `on_changed` |
| 屏幕中部 | 一句反馈：最近一次操作结果，或「已选择「X」，请点击…」的提示；等待重抽时提示「请点击一张手牌重抽」；拒绝用红字 | 每次 `on_changed` |
| 右上角 | （2.2）「关卡：标题」与「返回主菜单」 | 进入战斗时 |
| 战斗结束 | 覆盖层显示「胜利 / 失败 / 通关」、结算数据、获得金币和 3 张可选新卡；按钮：胜利有后继→「选择下一关」；通关或失败→「重新开始」；另有「返回主菜单」 | 进入 `kVictory`/`kDefeat` 时调用一次 `Run::Settle()` |

牌堆行显示「抽牌堆 / 弃牌堆 / 消耗堆」张数。等待重抽时「结束回合」按钮禁用。

战斗界面采用左右对称布局：英雄与敌人在同一水平线上（名称、血条、状态三行对齐），「结束回合」固定在页面右下角。

新增控件：

- `ui/hp_bar.h/.cc`：`class HpBar : public cocos2d::Node`，构造时给定尺寸；`SetValue(int current, int max, int block)` 用 `DrawNode` 画底槽、填充条和**覆盖在血条之上的灰色护盾层**（宽度 `block / max`，封顶满条），文字显示「当前/上限」，有护盾时追加「（护盾 N）」。血条颜色随比例变化（>50% 绿色、>25% 橙色、其余红色）。
- `ui/card_view.h/.cc`：`class CardView : public cocos2d::Node`，`Create(card, affordable, selected, on_click)` 封装一张牌的名称、费用、描述与「已选择、未发出」状态（`selected` 为真时画金色双框）。另有一个直接用名称、费用、类型、描述造图的重载，供图册和卡组页使用（`on_click` 可为空）。未选中时点击 → `GameScene::OnCardClicked(index)`，只改变选择状态，不调用 `Battle`。
- `ui/target_zone.h/.cc`：`class TargetZone : public cocos2d::Node`，覆盖在角色面板上的透明点击区，`Mode` 为 `kIdle`（不显示边框）、`kValidTarget`（金色框）、`kInvalidTarget`（红色框）三态。有牌被选中时，与 `card->target()` 一致的一侧亮金框，另一侧亮红框；点击时回调 `GameScene::OnTargetClicked(side)`，由它调用 `Battle::TryPlayCard`。

- `ui/scroll_area.h/.cc`、`ui/horizontal_scroll_area.h/.cc`（2.7）：竖向与横向的滚动窗口，内容放进 `content()`，超出窗口的部分被裁剪。滚轮滚动；在空白处按左键拖动，或在任何位置按中键、右键拖动；窗口边上有一条细滚动条；内容比窗口小时不显示滚动条。子按钮先于窗口收到触摸，所以拖动只在空白处开始。两个类都有静态函数 `IsClippedOut(node, world_point)`，`MenuButton` 用它忽略窗口外被裁掉的部分（与 `MapViewport` 同一做法）。
- `ui/map_viewport`（2.3，2.7 补充）：`MapViewState` 多了 `show_hint`（编辑器关闭底部操作说明），`MapViewport` 多了 `SetOnFit(callback)`：点「适应」时在显示全图之后回调，地图编辑器借它触发整理连线。
- `ui/menu_button` 多了 `SetText`，只替换文字，不改按钮大小。

**（2.2）关卡地图场景** `scenes/level_map_scene.h/.cc`：

- 左边是「起点」框（不可点，它不是关卡），向第 1 层的每个关卡连线；其后每一层一列、同列竖向排开，连线带箭头圆点。每个关卡只显示名字和类型（如「普通战斗」），不显示敌人，已通过的在类型后加「（已通过）」。
- 只有 `Run::available_levels()` 里的关卡按钮可点，其余（未解锁、已通过）变暗；点击调用 `Run::EnterLevel(id)`，成功才切换到战斗场景；商店走 `Run::EnterShop` 进商店页，其余非战斗关卡走 `Run::PassLevel`；页头显示金币。
- 顶部显示英雄当前/最大生命与牌组张数，用来看到生命是否被带入下一关。
- **缩放与平移**（2.3 再次修订）：地图放进 `ui/map_viewport` 的 `MapViewport`（裁剪窗口）。地图按自然大小排好后，用户可以用鼠标滚轮以光标为中心放大缩小（0.15 到 3 倍），用拖动空白处、鼠标中键或右键拖动、方向键横向和纵向平移，也可以点右上角的「－」「＋」「适应」（适应=整张显示，最大 1 倍）。用户没有操作过时自动适应；缩放和平移状态存在 `MapViewState`，场景重建后保留。地图小于窗口时居中，大于窗口时限制平移范围。`MenuButton` 对窗口外的部分不响应点击和悬停（`MapViewport::IsClippedOut`）。地图页面（沙盒）使用同一套 `LayoutMap` + `MapViewport`。

**场景之间共享状态：** `scene_manager` 提供 `StartNewRun(英雄配置或栏位, 地图)` 与 `CurrentRun()`，当前 `Run` 是 `std::shared_ptr<run::Run>`，由它持有一份。战斗场景和关卡地图场景各自再持有一份：「重新开始」会在旧战斗场景还在淡出时就换掉当前的 `Run`，场景自己持有引用才保证旧 `Run` 和它的 `Battle` 不会被提前释放；`Battle` 的回调用「场景还活着」标记保护，场景销毁后回调什么也不做。

**（2.3）页面流转：**

```
主菜单 ─开始单机游戏─> 选英雄 ─选预设英雄─────────> 选地图 ─选可玩的地图─> 关卡地图 ─> 战斗
  │                       └最右「自定义英雄」─> 自定义英雄 ─下一步─> 选地图
  ├────地图沙盒───────> 沙盒（地图列表）─点地图─> 地图页面 ─双击节点/查看─> 关卡节点设置页面
  ├────敌人图册───────> 图册（敌人列表 + 详情）
  └────卡组图册───────> 卡牌图册 ─右侧卡组图标─> 卡组页 ─新建─> 自定义卡组编辑
各页面左下或底部有返回按钮；地图页面返回沙盒，节点设置页面返回地图页面。
```

- **联机大厅** `scenes/multiplayer_scene`（2.10）：见 2.17，Windows 与 Linux 下都是真实 TCP，可跨平台互连。
- **地图选择页**（2.10）：右上角「第一章 · 烬河渡口」直接开始主线章节。
- **敌人图册** `scenes/enemy_gallery_scene`：左侧列出图册里的敌人，被选中的用「【】」标出；右侧显示名称、标签行（`TagLine`，如「【Boss怪】【飞行怪】【特攻怪】」）、满血的血条（直接复用 `HpBar`）、生命值上限和「行动模式」文字（`DescribeAction`）。列表里每行 50 像素高，8 个敌人放得下。
- **选英雄** `scenes/character_select_scene`：放在 `HorizontalScrollArea` 里，并排 4 个 260×400 的英雄卡片和最右侧虚线加号的「自定义英雄」模块。卡片显示栏位、名称、生命、能量、定位、预设卡组名称与构成（如「打击×4 防御×4 …」）、张数；点击记下英雄（`SetSelectedHero`）并进入选地图。
- **自定义英雄** `scenes/custom_hero_scene`：名称和定位用 `TextInput`，生命（20–200，步长 10）和能量（1–5）用「－」「＋」调整，下方 `ScrollArea` 列出所有预设与自定义卡组供选一套。自定义卡组行有「删除」，要点两次确认，预设卡组不能删。名称为空或没选卡组时在页面上红字提示；确认后 `SetSelectedHero` 并进入选地图。自定义英雄只存在于本次会话，不写文件。
- **战斗界面新增**（2.9）：右上角「遗物 N · 图鉴」和最多 4 个遗物按钮（初始绿、传说金、稀有蓝），点开用独立场景（`pushScene`）显示 20 件遗物的图鉴，已装备高亮；点开已装备的遗物时，`ShowRelics` 扫描当前战斗日志里以「[遗物] 名称：」开头的行，显示「本场记录 N 次，最近一次 …」（2.10）。「地图 MAP」按钮 `pushScene` 一个只读的关卡地图，标出当前战斗；状态栏新增「中毒伤害输出 -2」。结算页独占整个画面：金币、新遗物、3 张奖励牌，点一张先预选（显示「职业 · 理由」和「遗物 · 理由」），再点「确认加入」才 `TakeRewardCard`；牌下标签分「点击预选 / 职业推荐 / 遗物配合 / 双重推荐」；直接进入下一关则放弃奖励。
- **关卡地图新增**：标注「当前战斗 / 当前关卡 / 可进入 / 已通过」；点宝箱直接开箱；停在商店时底部是「下一关」按钮。
- **图册滚动**：卡牌图册的网格放在 `ScrollArea` 里（每行 7 张），预览时暂停网格的触摸监听，关闭后保留滚动位置；`CardView` 点击先检查 `ScrollArea::IsClippedOut`；卡牌按类别配色（`ActiveCardColor`、`PassiveCardColor`、`SkillCardColor`、`ConsumableCardColor`），买不起或被锁时只把色调减半，保留类别颜色。
- **商店** `scenes/shop_scene`（2.8）：顶部显示金币、生命和牌组张数，只列出这家店上架的按钮，最多六行：恢复药水（4 金币，恢复 10% 生命上限）、力量药水（8，下一场战斗前 5 回合伤害 +1）、魔法药水（8，随机加入冰霜、火花或雷击，提示里写出是哪张）、藤甲（6）、肾上腺素（4）、金钟罩（10）。点击调用 `Run::Buy`，成功与失败（金币不足、生命已满、已有力量药水）都在下方用一行字说明；「离开商店」调用 `LeaveShop` 回到地图。
- **卡牌图册** `scenes/card_gallery_scene`：每行 8 张（共 3 行），用 `CardView` 画出图鉴里的 22 张牌（卡面短描述；攻击红、技能蓝、恢复绿、装备灰）；点一张弹出放大预览，显示 `detail` 完整说明；右侧「卡组」图标进入卡组页。
- **卡组页** `scenes/deck_scene`：`ScrollArea` 里列出 5 套预设卡组和玩家的自定义卡组，点一套看全部卡牌，详情页里点一张牌（再点取消）会在卡牌网格左侧显示它的完整注释（`CardEntry::detail`，与卡面文字相同的牌显示「没有特殊注释」）；自定义卡组的详情页有「删除」，要点两次确认；列表末尾虚线的「新建自定义卡组」进入编辑页。
- **自定义卡组编辑** `scenes/custom_deck_scene`：名称输入框加全部图鉴卡牌，点卡牌加一张，卡上有「−」减一张，总数最多 20；「保存」调用 `DeckLibrary::AddDeck` 并由 `SaveDecks()` 写文件，名称为空或没有牌时红字提示。
- **选地图** `scenes/map_select_scene`：列出沙盒里的地图，每页 5 个；`PlayProblem()` 不为空的地图变暗并在旁边显示原因；点击可玩的地图 → `StartNewRun(栏位, 地图)` → 关卡地图。
- **地图沙盒** `scenes/sandbox_scene`：地图列表（每页 5 个）；点名字进入地图页面；「删除」要点两次（第二次按钮变为「确认删除？」）；「新增地图」建一张新地图，里面有一个第 1 层关卡，建好即可游玩。
- **地图页面** `scenes/map_editor_scene`（2.7 改为拖放编辑）：用 `LayoutMap` 画出「起点」和各层关卡，一层一列（列顶标「第 N 层」），最右边多一列带「＋」的新层，放在可缩放、可平移的 `MapViewport` 中；节点的竖直位置读 `NodeDef::layout_y`（缺省时按前驱的平均高度排序）。顶部是地图名称输入框，左侧是六种关卡模板的列表，没有底部工具栏。操作：
  - **建点**：从左侧列表按住一种模板拖到某一层的位置。绿色框是实际落点，红色表示不能放（起点列、视口外、与同层节点中心距小于 95、标题区等），拖出视口松开则取消。创建时同时写入类型和 `layout_y`，不自动连线。
  - **连线**：按住节点往紧邻下一层的节点拖，松开建立连接（`AddEdge`）；跳层、同层、返回都会显示红色并被拒绝。已有 A → B 时反向从 B 拖到 A，仅移除这条连接。
  - **断线**：按住连线两端的圆点拖到空白处松开；或单击一条线选中（加粗高亮），按 Delete 删除。起点到第 1 层的线不能删。
  - **移动与换位**：按住节点上下拖动调整高度；拖到另一个同层节点上时出现蓝框「松开交换位置」，松开调用 `SwapRows`。
  - **删除**：节点右上角的红色 × 立即删除节点及其连线（`RemoveNode`，之后层号补齐），没有二次确认；按住后移出再松开则取消。选中节点后按 Delete 也可删除。
  - **查看节点**：双击节点进入节点设置页面；点「起点」只会提示它是固定入口。
  - **适应**：点「适应」显示全图，并用 `ReduceCrossings` 整理连线，交叉减少才保存。
  - 每次修改立即保存。名称输入框下方显示这张地图能不能玩（`PlayProblem()`），出错时红字提示。
- **关卡节点设置页面** `scenes/node_editor_scene`：关卡名称（输入框，旁边显示所在层，建好后不能改层）；关卡类型（只读文字，拖入时已确定）；随模板变化的下半部分：战斗类显示敌人列表，每行有「修改」「删除」，下面有「新增敌人」（最多 4 个），修改和新增都弹出图册列表让玩家选，列表只包含这种关卡能放的敌人（普通战斗只有杂鱼怪和普通怪，精英战斗再加精英怪，Boss 战斗再加 Boss怪且最多一个，规则在 `EnemyPlacementProblem`），每行敌人和弹出的图册列表都带标签；宝箱类显示 3 个宝箱模板按钮；商店显示「无需进一步设置」；特殊事件显示一个多行输入框（最多 80 字）。每次修改立即保存。
- **输入框** `ui/text_input`：基于引擎的 `TextFieldTTF`（使用游戏自己的字体，能显示中文）；点击框内开始输入，点击框外或按回车结束，结束时回调带出文字；限制最大字数、不接受换行。

所有会重建界面的页面都继承 `RebuildableScene`：按钮点击只改数据并 `RequestRebuild()`，下一帧再重画，避免在按钮自己的触摸回调里销毁它。

选牌与出牌的完整交互：

1. 玩家点手牌 → `GameScene` 记录 `selected_index_`（`std::optional<std::size_t>`），刷新手牌与所有目标区，不调用 `Battle`。
2. 再点同一张牌 → 取消选择；点另一张牌 → 改为选中它。
3. 玩家点目标区（英雄面板，或第 i 个敌人的面板，对应 `Target::OnHero()` / `Target::OnEnemy(i)`）→ `TryPlayCard(selected_index_, target)`：
   - `kOk`：清除选择，手牌与血条随 `on_changed` 刷新。
   - `kInvalidTarget` / `kNotEnoughEnergy`：保留选择、红字提示原因，玩家可以直接改点另一侧或换牌。
4. 没有选牌就点目标区 → 只提示「请先选择一张手牌」，不调用 `Battle`。
5. 打出疾走后 `TryPlayCard` 返回 `kAwaitingRedraw`：界面提示「请点击一张手牌重抽」，此时点任意手牌走 `Battle::ChooseRedraw(index)`，点目标区只提示先重抽，「结束回合」被禁用。
6. 结束回合或战斗结束时清除选择。

表现层要求：

- 选牌不需要额外确认弹窗；`TryPlayCard` 的无效结果必须给出可见反馈（中央红字，并保持选择），且不消耗能量、不弃牌。
- 场景初始化流程：取 `CurrentRun()->battle()`（由地图场景的 `EnterLevel` 创建），注册 `SetOnChanged` 回调，调用 `Start()`，然后手动刷新一次。当前没有处于战斗中的 `Run` 时场景创建失败（返回 `nullptr`）。
- 场景析构时清除 `Battle` 上的回调，因为 `Battle` 归 `Run` 所有，比场景活得久。
- 刷新一律经 `scheduleOnce(..., 0.0f, "game_scene_refresh")` 延迟执行，避免在手牌自己的触摸回调里销毁它。
- 战斗结束后「结束回合」按钮禁用，只保留返回主菜单的出口。
- 保留现有「返回主菜单」入口（放在界面角落，避免与战斗按钮混淆）。
