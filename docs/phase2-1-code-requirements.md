# 第二阶段代码说明

> 本文说明第二阶段两个小阶段的代码：谁是一个对象、对象内部封装什么数据与函数、函数用什么算法、类之间如何继承与多态协作。
> - 2.1 最小轮次模板：一个英雄 + 一个敌人 + 两种卡牌 + 一个回合循环。
> - 2.2 完整多关卡战斗流程：在 2.1 之上扩展为多敌人、多关卡（1 个起点 + 2 个分支），英雄生命与卡组跨关卡保留。
> - 2.3 沙盒系统：地图沙盒（新增、删除、编辑地图，地图是以「起点」为唯一源点的分层有向无环图，每个关卡可设置模板与敌人）、敌人图册，以及进入游戏后「先选英雄、再选地图」。
> 不涉及卡组构筑、遗物、联机。文中凡标注「（2.2）」「（2.3）」的是该阶段新增或改动的部分。
> 代码标准与命名遵循 `AGENTS.md` 指向的 Google C++ Style Guide（C++17）。所有新代码放在 `sts` 命名空间下，文件后缀 `.cc`/`.h`。

---

## 1. 分层与总体思路

战斗逻辑与界面严格分成两层，中间只通过一个 `Battle` 门面对象交互：

```
+---------------------------  表现层（依赖 cocos2d-x）  ---------------------------+
|  scenes/game_scene   战斗界面：血条、能量、手牌、意图、日志、结束回合按钮       |
|  ui/hp_bar          血条控件（含灰色护盾覆盖层）                                 |
|  ui/card_view       手牌卡片控件（含「已选择、未发出」状态）                    |
|  ui/target_zone     角色面板上的可点击目标区（合法/非法目标高亮）               |
|  scenes/level_map_scene  （2.2）关卡地图：显示流程、选择进入的关卡              |
|  scenes/sandbox_scene、map_editor_scene、node_editor_scene  （2.3）沙盒三级页面 |
|  scenes/enemy_gallery_scene、map_select_scene  （2.3）敌人图册、选图            |
|  ui/text_input      （2.3）可输入文字的输入框                                    |
+----------------------------------+-----------------------------------------------+
                                   |  调用 EnterLevel / Settle（跑局）
                                   |  调用 TryPlayCard / EndPlayerTurn
                                   |  读取 hero() / enemies() / deck() / phase()
+----------------------------------v-----------------------------------------------+
|  run/run             （2.2）一局游戏：持有英雄、卡组、地图副本与进度，结算每场战斗 |
|  run/hero_roster     （2.3）英雄栏位：5 个栏位，目前都是战士                    |
|  sandbox/map_def     （2.3）地图数据：分层的关卡、模板、有向无环的连接            |
|  sandbox/map_library （2.3）沙盒里的全部地图，及其文本存取                      |
|  sandbox/enemy_catalog （2.3）敌人图册：可用的敌人模板                          |
|  combat/battle       战斗门面：借用英雄与卡组，持有敌人，驱动回合状态机          |
|  combat/hero         英雄（能量、护盾继承自 Combatant）                          |
|  combat/enemy        敌人基类（意图）与具体敌人                                  |
|  combat/combatant    战斗单位抽象基类（生命、护盾、伤害结算）                    |
|  combat/card         卡牌抽象基类与攻击牌、防御牌，卡牌自己声明目标归属          |
|  combat/deck         抽牌堆、手牌、弃牌堆与洗牌、抽牌算法                        |
|  combat/battle_log   战斗日志（只追加的事件记录）                                |
+----------------------------------------------------------------------------------+
```

硬性约束：

1. `Classes/combat/`、`Classes/run/` 与 `Classes/sandbox/` 下的文件**不允许** `#include "cocos2d.h"`，也不使用 `cocos2d::` 任何符号。这样战斗规则可以脱离图形环境单独编译、单独测试（为后续加分项「可运行的单元测试」打基础）。
2. 表现层只做两件事：把玩家操作转成 `Battle` 的方法调用；在每次操作后调用一次刷新函数，把 `Battle` 的只读状态画到屏幕上。表现层不修改任何战斗数据。
3. 所有随机行为（洗牌）必须能注入种子，便于复现和测试。

---

## 2. 对象清单：每个类封装什么

### 2.1 `Combatant`——战斗单位抽象基类（`combat/combatant.h/.cc`）

把「会掉血、会有护盾、会死」的共性抽出来，英雄和敌人都继承它。这就是**继承**的第一层：两者共享同一套生命与护盾规则，不允许各写一份。

数据成员（全部 `private`，只能通过函数访问）：

| 成员 | 类型 | 含义 |
| --- | --- | --- |
| `max_hp_` | `int` | 基础生命值，构造后不变 |
| `hp_` | `int` | 当前生命值，取值 `[0, max_hp_]` |
| `block_` | `int` | 当前护盾，取值 `>= 0` |

公开接口：

```cpp
// 一次伤害结算的拆分结果，日志和界面都直接用它。
struct DamageResult {
  int blocked = 0;  // 被护盾吸收的量
  int hp_lost = 0;  // 实际扣掉的生命值
};

class Combatant {
 public:
  Combatant(const Combatant&) = delete;
  Combatant& operator=(const Combatant&) = delete;
  virtual ~Combatant() = default;

  const std::string& name() const;
  int max_hp() const;
  int hp() const;
  int block() const;
  bool IsAlive() const;            // hp_ > 0

  // 受到伤害：先扣护盾，剩余部分扣生命。
  DamageResult TakeDamage(int amount);
  void GainBlock(int amount);      // block_ += max(0, amount)
  void ClearBlock();               // block_ = 0，自己的回合开始时调用

  // 纯虚函数：子类必须回答「我的回合开始时做什么」。
  // 名字通过基类 name() 读取，不再单独设虚函数。
  virtual void OnTurnStart() = 0;

 protected:
  Combatant(std::string name, int max_hp);   // max_hp 至少为 1，初始满血
};
```

`TakeDamage` 的算法（必须写成一段可读的步骤，并在注释中说明）：

1. 把 `amount` 截断为非负：`amount = std::max(0, amount)`。
2. 护盾吸收：`blocked = std::min(block_, amount)`；`block_ -= blocked`；`amount -= blocked`。
3. 剩余伤害扣生命：`hp_ = std::max(0, hp_ - amount)`；`hp_lost = 扣血前的 hp_ - hp_`。
4. 返回 `DamageResult{blocked, hp_lost}`。护盾永远不变成负数，生命值不会低于 0，溢出伤害不会转移到任何其它目标。

**规则一致性要求（写进类注释）**：伤害先由护盾吸收，护盾不足才扣生命；护盾在该单位**自己的回合开始时**清空。2.1 阶段没有中毒、没有穿透护盾的效果，后续阶段若加入，必须在 `TakeDamage` 附近新增一个明确的入口，不允许绕过此函数直接改 `hp_`。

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

  void OnTurnStart() override;      // 清空护盾 + 回满能量
 private:
  int base_energy_;
  int energy_;
};
```

`OnTurnStart` 的算法：先 `ClearBlock()`，再 `RefillEnergy()`。能量是「每回合重置为上限」，不做跨回合累积。

### 2.3 `Intent` 与 `Enemy`——敌人基类与意图（`combat/enemy.h/.cc`）

敌人与英雄的差异在于：它在自己的回合之前就决定好下一步动作，并把意图暴露给界面。

先定义意图为被动数据结构（`struct`，字段公开、无行为）：

```cpp
enum class IntentKind { kAttack, kDefend, kUnknown };

struct Intent {
  IntentKind kind = IntentKind::kUnknown;
  int value = 0;   // 攻击为伤害值，防御为护盾值
};
```

`Enemy` 是**抽象类**，封装「当前意图」和「回合执行」的通用流程，把「决定下一个意图」留给具体子类：

```cpp
class Enemy : public Combatant {
 public:
  const Intent& intent() const;         // 界面用：只读查看下一步
  void ChooseNextIntent(const Hero& hero);  // 调 ChooseIntent 写入 intent_
  // 模板方法：OnTurnStart（清护盾）-> 执行意图 -> 由子类记录日志
  void TakeTurn(Hero& hero, BattleLog& log);
  void OnTurnStart() override;          // ClearBlock()

 protected:
  Enemy(std::string name, int max_hp);

  // 纯虚函数：子类根据当前战斗状态决定下一步意图。
  virtual Intent ChooseIntent(const Hero& hero) const = 0;
  virtual void ExecuteIntent(Hero& hero, BattleLog& log) = 0;
  void SetIntent(Intent intent);        // 允许子类临时改写意图

 private:
  Intent intent_;
};
```

算法要点：

- `TakeTurn` 是**模板方法模式**：固定「清空自己的护盾 → 执行当前意图 → 记录日志」三步，子类只覆写执行细节。
- `ChooseNextIntent` 在战斗开始和每回合敌人回合结束后调用，保证玩家在自己回合中看到的始终是「下一次真正会执行」的意图。
- 如果某个敌人在玩家回合中因状态变化改写了意图（本阶段的敌人没有用到），必须调用 `SetIntent`，界面刷新时以 `intent()` 为准。

2.1 只实现一个具体敌人，但按「基类 + 子类」搭好结构：

```cpp
class Slime final : public Enemy {   // 名字可自拟，如「史莱姆」「训练木桩」
 public:
  explicit Slime(int max_hp = 44, int attack_damage = 6);
  int attack_damage() const;
 protected:
  Intent ChooseIntent(const Hero& hero) const override;  // 固定「攻击 6」
  void ExecuteIntent(Hero& hero, BattleLog& log) override;  // 扣血 + 写日志
 private:
  int attack_damage_;
};
```

2.1 的意图可以固定，但 `ChooseIntent` 必须是虚函数，增加「根据状态改变意图」的敌人时只新增子类，不动战斗流程与界面。

**（2.2）每个敌人有独立的属性与行动。** `Slime` 的构造函数多了一个名字参数（同一场战斗里两只史莱姆需要区分，如「史莱姆甲」「史莱姆乙」），并新增第二个具体敌人：

```cpp
// 交替「防御 → 攻击」，从防御开始；用自己的回合计数，互不影响。
class Shellback final : public Enemy {
 public:
  Shellback(int max_hp, int block, int attack_damage,
            std::string name = "甲壳虫");
 protected:
  Intent ChooseIntent(const Hero& hero) const override;  // attack_next_ ? 攻击 : 防御
  void ExecuteIntent(Hero& hero, BattleLog& log) override;  // 执行后翻转 attack_next_
 private:
  int block_;
  int attack_damage_;
  bool attack_next_ = false;
};
```

`Shellback` 的防御意图在它自己的回合执行：`GainBlock(block_)`。因为敌人护盾在**自己的回合开始时**才清空，所以这层护盾会一直保留到玩家出完牌、下一次敌人回合开始前，玩家的攻击要先打掉护盾。

关卡数据只描述「要哪些敌人」，由工厂函数按描述造出对象，关卡定义因此不依赖具体类：

```cpp
enum class EnemyKind { kSlime, kShellback };

struct EnemySpec {                // 纯数据
  EnemyKind kind = EnemyKind::kSlime;
  std::string name;
  int max_hp = 10;
  int value = 5;                  // 攻击伤害
  int block = 0;                  // 仅甲壳虫使用
};

std::unique_ptr<Enemy> MakeEnemy(const EnemySpec& spec);
```

### 2.4 `Card`——卡牌抽象基类（`combat/card.h/.cc`）

卡牌对外暴露「费用、名称、效果描述」，对内由子类实现「打出去以后发生什么」。

```cpp
enum class CardKind { kAttack, kSkill };
// 一张牌可以落在谁身上：攻击牌只能指向敌人，防御牌只能指向英雄。
enum class TargetSide { kHero, kEnemy };

// （2.2）玩家实际点中的目标：哪一侧，以及（敌方时）场上第几个敌人。
struct Target {
  TargetSide side = TargetSide::kEnemy;
  std::size_t enemy_index = 0;   // 仅 side == kEnemy 时有意义
  static Target OnHero();
  static Target OnEnemy(std::size_t index);
};

class Card {
 public:
  Card(const Card&) = delete;
  Card& operator=(const Card&) = delete;
  virtual ~Card() = default;

  int cost() const;
  const std::string& name() const;
  CardKind kind() const;
  TargetSide target() const;    // 由具体卡牌在构造时固定

  // 结算效果。调用前 Battle 已校验：玩家回合、索引、目标、能量。
  // （2.2）target 是 Battle 按玩家选择解析出的那个单位（敌人或英雄本身），
  // 卡牌不再知道「场上有几个敌人」。
  virtual void Play(Hero& hero, Combatant& target, BattleLog& log) const = 0;
  // 界面显示用的一行效果描述，例如「造成 6 点伤害」。
  virtual std::string Description() const = 0;

 protected:
  Card(std::string name, int cost, CardKind kind, TargetSide target);

 private:
  std::string name_;
  int cost_;
  CardKind kind_;
  TargetSide target_;
};
```

两种具体卡牌（**继承 + 多态**的核心演示）：

```cpp
class AttackCard final : public Card {
 public:
  AttackCard(std::string name, int cost, int damage);   // target = kEnemy
  void Play(Hero& hero, Combatant& target, BattleLog& log) const override;
  std::string Description() const override;   // "造成 6 点伤害"
 private:
  int damage_;
};

class DefendCard final : public Card {
 public:
  DefendCard(std::string name, int cost, int block);    // target = kHero
  void Play(Hero& hero, Combatant& target, BattleLog& log) const override;
  std::string Description() const override;   // "获得 5 点护盾"
 private:
  int block_;
};
```

实现要求：

- `AttackCard::Play`：调用 `target.TakeDamage(damage_)`，把「造成 X 伤害（护盾吸收 Y）」写入日志。目标归属由 `target()` 声明为 `kEnemy`，由 `Battle` 在出牌前校验。
- `DefendCard::Play`：调用 `hero.GainBlock(block_)`，写日志；`target()` 声明为 `kHero`。
- （2.2）卡牌同样有纯数据的描述和工厂函数，卡组可以用「配方」重建或扩充，调用方不必知道具体类：

  ```cpp
  struct CardSpec { CardKind kind; std::string name; int cost; int value; };
  std::unique_ptr<Card> MakeCard(const CardSpec& spec);   // kAttack→AttackCard，kSkill→DefendCard
  ```
- 界面不写「如果是攻击牌就指向敌人」的分支：它只读 `target()` 决定高亮哪一侧。新增卡牌类型时，只要在构造时声明目标，界面与 `Battle` 都不用改。
- 卡牌对象构造后不再改变（`Play` 为 `const`）。牌组里存放的是 `std::unique_ptr<Card>`，通过基类指针调用 `Play`，玩家不需要知道手里是哪一种牌——这就是运行时多态。

### 2.5 `Deck`——卡组与三个牌堆（`combat/deck.h/.cc`）

（2.2）`Deck` 的生命周期从「一场战斗」变成「一局游戏」：它由 `Run` 持有，`Battle` 只借用。每场战斗开始时 `Reset()` 把手牌与弃牌堆全部收回抽牌堆并重新洗牌，所以卡牌总数始终不变，英雄的牌组跨关卡保留。

把「抽牌堆 / 手牌 / 弃牌堆」和洗牌、抽牌、弃牌算法封装在一个类里，三堆数据对外只读。

```cpp
class Deck {
 public:
  static constexpr std::size_t kMaxHandSize = 10;
  Deck(std::vector<std::unique_ptr<Card>> starting_cards, std::uint32_t seed);

  // 把全部卡牌洗入抽牌堆，清空手牌与弃牌堆。战斗开始时调用一次。
  void Reset();

  // 抽 count 张。抽牌堆空时把弃牌堆洗回抽牌堆；两堆都空则提前结束。
  // 返回实际抽到的张数。
  int Draw(int count);

  // 打出第 index 张手牌：再次校验索引与费用，成功则扣能量、结算效果、
  // 把该牌移入弃牌堆并返回 true。
  bool PlayCard(std::size_t index, Hero& hero, Combatant& target,
                BattleLog& log);

  // 回合结束：整手牌进入弃牌堆。
  void DiscardHand();

  const std::vector<std::unique_ptr<Card>>& hand() const;
  int draw_pile_size() const;
  int discard_pile_size() const;
  int hand_size() const;
  int total_cards() const;                        // 三堆合计，恒定不变
  const Card* CardAt(std::size_t index) const;   // 只读，越界返回 nullptr

 private:
  void Shuffle(std::vector<std::unique_ptr<Card>>* pile);
  void ReshuffleDiscardIntoDraw();

  std::vector<std::unique_ptr<Card>> draw_pile_;
  std::vector<std::unique_ptr<Card>> hand_;
  std::vector<std::unique_ptr<Card>> discard_pile_;
  std::mt19937 rng_;   // 以构造参数 seed 初始化
};
```

算法要求：

- **洗牌**：使用 `std::shuffle(pile->begin(), pile->end(), rng_)`，`rng_` 为 `std::mt19937`，以构造参数 `seed` 初始化。禁止自己写 `rand() % n` 式的取模洗牌。
- **抽牌**（`Draw`）：循环 `count` 次，每次先检查 `draw_pile_` 是否为空；空则调用 `ReshuffleDiscardIntoDraw()`（把弃牌堆整体 `std::move` 到抽牌堆后洗牌）；仍为空则 `break`。非空时把 `draw_pile_.back()` 移入手牌，`pop_back`。手牌上限 10 张，满了停止抽牌并写日志。
- **打出**：先确认 `index` 合法，再取出 `hand_[index]`；`Battle` 负责校验回合、目标与能量，`Deck` 负责扣除能量、调用 `card->Play(...)`、把该 `unique_ptr` 移入 `discard_pile_`、写日志。失败时手牌、能量、牌堆一律不变。
- **抽牌数量不足与防重复**（2.2）：每张牌是一个 `unique_ptr`，始终只存在于三个容器中的一个，移动用 `std::move`，所以同一张牌不可能被抽两次；抽牌时两堆都空就提前结束，返回实际抽到的张数，调用方不用额外处理。
- **弃手牌**：`DiscardHand` 把整手牌按顺序移入弃牌堆（洗牌在下次抽牌时才发生）。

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
  kOk,
  kNotPlayerTurn,
  kBattleEnded,
  kInvalidHandIndex,
  kInvalidTarget,    // 目标与卡的 target() 不符
  kNotEnoughEnergy,
};

class Battle {
 public:
  // （2.2）借用英雄与卡组（由 Run 持有、跨战斗保留），自己持有一组敌人。
  Battle(Hero& hero, Deck& deck, std::vector<std::unique_ptr<Enemy>> enemies);

  void Start();                            // 初始化 -> 进入第一个英雄回合

  static constexpr int kCardsPerTurn = 5;

  // 把手牌的第 hand_index 张打到 target 上；target.side 必须与卡的 target()
  // 一致，打敌人时 target.enemy_index 必须是场上还存在的敌人。
  PlayResult TryPlayCard(std::size_t hand_index, Target target);
  void EndPlayerTurn();                    // 弃手牌 -> 敌人行动 -> 下一回合

  BattlePhase phase() const;
  bool IsOver() const;                     // kVictory 或 kDefeat
  int turn() const;
  const Hero& hero() const;
  // （2.2）只含还活着的敌人，按行动顺序排列；死亡的敌人已从中移除。
  const std::vector<std::unique_ptr<Enemy>>& enemies() const;
  const Deck& deck() const;
  const BattleLog& log() const;
  BattleSummary summary() const;           // （2.2）战斗结算用的统计
  const std::string& last_message() const; // 给界面显示的一句反馈

  // 状态变化回调；界面注册后每次操作结束会收到一次通知。
  void SetOnChanged(std::function<void()> on_changed);
};
```

`Battle` 持有 `Hero&` 与 `Deck&`（借用，不拥有）和 `std::vector<std::unique_ptr<Enemy>>`（通过基类指针持有敌人，换敌人类型不用改 `Battle`）。

```cpp
// 一场战斗的统计，用于结算界面。
struct BattleSummary {
  int turns = 0;
  int cards_played = 0;
  int enemies_defeated = 0;
  int hero_hp_at_start = 0;
  int hero_hp_lost = 0;      // 开战时生命 - 当前生命，不为负
};
```

初始牌组由 `run::DefaultDeckRecipe()` 给出：5 张「打击」（1 费，6 伤害）、4 张「防御」（1 费，5 护盾）、1 张「重击」（2 费，14 伤害）。英雄为「战士」30 血、3 能量。

### 2.8 `MapDef`——地图数据（`sandbox/map_def.h/.cc`，2.2 起，2.3 重写）

地图是一组分层的关卡（节点）加上它们之间的有向连接，形状像 AOV 网：

- **起点不是关卡。** 它是放在第 1 层之前的哨兵头结点，是整张图唯一的源点：第 1 层的每个关卡都由起点通向，所以第 1 层的关卡共享同一个前驱（起点）；起点本身不能有前驱，也不会出现在 `nodes()` 里，进入游戏的第一件事就是在第 1 层的分支里选一个。
- **每个关卡属于一层**（`layer`，1 到 `kMaxLayers`=10），界面里一层是一列。
- **一个关卡可以有多个前驱和多个后继**，但连接只能指向更靠后的层：不能连到同一层，也不能返回前面的层。这样不可能出现环，也就是说图始终是有向无环的。

```cpp
enum class LevelType {            // 关卡模板
  kNormalBattle, kEliteBattle, kBossBattle,   // 战斗类：可设置敌人
  kRest, kChest, kEvent                       // 休息点、宝箱、特殊事件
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
};

enum class EdgeResult { kOk, kMissingNode, kSameNode, kSameLayer,
                        kBackward, kDuplicate };

class MapDef {
 public:
  int AddNode(std::string title, int layer);   // 新增节点，编号不复用
  bool RemoveNode(int id);               // 同时删掉与它相连的所有连接
  EdgeResult AddEdge(int from, int to);
  bool RemoveEdge(int from, int to);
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
5. 这条连接还不存在，否则 `kDuplicate`。

因为每条连接都严格走向更大的层号，沿着连接走层号只增不减，所以无环由这条规则直接保证，不需要另做环检测。使用中的层号始终是 1 到 N 连续：删除关卡后若某层变空，后面的层号依次前移（`MapDef::CompactLayers`，`LayerCount()` 返回层数）；新增关卡的层号最多是 `LayerCount()+1`，不能跳层；读取文件时也会补齐空层。从起点到第 1 层关卡的连接是隐含的，不能新增也不能删除；第 1 层的关卡因此不可能有前驱（没有更小的层可连过来）。

`PlayProblem()` 判定一张地图能不能被选来玩，按顺序检查：至少有一个关卡；第 1 层不为空（否则起点无处可去）；第 2 层及以后的每个关卡都至少有一个前驱（否则走不到，等于多出一个源点）；每个战斗类关卡至少有一个敌人，且敌人 id 都在图册里。满足这几条，每个关卡都能沿前驱一路回溯到第 1 层，也就能从起点走到。非战斗类关卡不检查敌人。

**关卡模板的实现程度**：6 种模板都能在沙盒里选择和设置；战斗类（普通、精英、Boss）在游戏里按战斗处理；休息点、宝箱、特殊事件目前只是占位，游戏里到达后点击直接通过（见 2.11 的 `PassLevel`）。

### 2.9 `EnemyCatalog`——敌人图册（`sandbox/enemy_catalog.h/.cc`，2.3）

```cpp
struct EnemyEntry { std::string id; combat::EnemySpec spec; };

class EnemyCatalog {
 public:
  static const EnemyCatalog& Default();     // 只读，全局一份
  const std::vector<EnemyEntry>& entries() const;
  const EnemyEntry* Find(const std::string& id) const;
};
std::string DescribeAction(const combat::EnemySpec& spec);   // 行动模式文字
```

图册里目前有三种敌人，关卡只保存它们的 `id`，战斗开始时再由 `MakeEnemy(spec)` 造出对象：

| id | 名称 | 生命 | 行动模式 |
| --- | --- | --- | --- |
| `slime` | 史莱姆 | 15 | 每回合攻击，造成 6 点伤害 |
| `small_slime` | 小史莱姆 | 8 | 每回合攻击，造成 4 点伤害 |
| `shellback` | 甲壳虫 | 18 | 两回合一循环：先防御获得 6 点护盾，再攻击造成 8 点伤害 |

`DescribeAction` 按敌人种类（`EnemyKind`）生成文字，新增敌人种类时只在这里加一个分支，图册页面不用改。

### 2.10 `MapLibrary`——沙盒里的全部地图（`sandbox/map_library.h/.cc`，2.3）

```cpp
class MapLibrary {
 public:
  static MapLibrary CreateDefault();       // 只有「基础地图」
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
| 2 | 2 | 峡谷出口 | 史莱姆 | 0、1 | 无 |

**存取算法**：地图保存为按行的 `key=value` 文本（第一行 `STS-MAPS 2`），`map=` 开始一张地图，`node=` 开始一个关卡，其后的 `title/layer/type/chest/text/enemy/next` 属于当前关卡，`enemy` 和 `next` 可重复。值里的反斜杠和换行写成 `\\`、`\n`、`\r`，所以名称和事件描述里可以含任意字符。读取时先建好全部关卡，再用 `AddEdge` 逐条连接，因此文件里同层连接、返回前面层的连接、指向不存在关卡的连接都会被拒绝，整个读取失败且不改动原来的地图库（失败时回到基础地图）。未知的 key 被忽略，方便以后加字段。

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
};

class Run {
 public:
  // （2.3）hero_slot 是选中的英雄栏位；map 是沙盒地图的一份副本，游玩期间
  // 编辑沙盒不会影响这一局。
  Run(std::uint32_t seed, int hero_slot, sandbox::MapDef map);

  RunState state() const;
  const combat::Hero& hero() const;
  const combat::Deck& deck() const;
  const sandbox::MapDef& map() const;
  int hero_slot() const;
  const std::vector<int>& available_levels() const;  // 现在可选的关卡
  const std::vector<int>& cleared_levels() const;    // 已通过，按顺序

  // 只有 id 在 available_levels() 里、且是有敌人的战斗类关卡才成功：
  // 造出该关的 Battle（敌人由 id 经图册造出，重名的加「甲、乙」后缀），
  // 进入 kInBattle。
  combat::Battle* EnterLevel(int id);
  // （2.3）休息点、宝箱、特殊事件暂未实现：直接记为通过，开放后继关卡；
  // 没有后继则通关。对战斗类关卡或不可选的关卡返回 false。
  bool PassLevel(int id);
  combat::Battle* battle();
  int current_level() const;

  // 战斗结束后调用：记录结果、推进状态。战斗未结束返回 nullptr；重复调用
  // 返回同一份结算，不会重复推进。
  const Settlement* Settle();
};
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
3. 英雄**生命原样保留**，只清空护盾、回满能量（它们只属于单场战斗）。
4. 失败 → `kLost`，可选关卡清空；胜利 → 把本关加入 `cleared_levels_`，可选关卡设为本关的 `next`；`next` 为空则 `kWon`，否则回到 `kChoosingLevel`。

**持续状态如何保证：**

| 状态 | 保存在 | 跨关卡行为 |
| --- | --- | --- |
| 英雄生命 | `Run::hero_` | 不回血，下一关带着剩余生命进入 |
| 卡组 | `Run::deck_` | 同一个 `Deck`，下一场 `Reset()` 把手牌/弃牌堆收回抽牌堆再洗牌 |
| 手牌 | `Deck` | 回合结束整手弃掉；战斗结束后下一场开始前被收回，不会残留 |
| 能量 | `Hero` | 每个玩家回合开始回满，结算时也回满 |
| 护盾 | `Combatant` | 自己回合开始清零，结算时清零 |
| 敌人 | `Battle::enemies_` | 每场战斗按关卡配置新建，死亡即移除，不带入下一关 |

### 2.12 `HeroTemplate`——英雄栏位（`run/hero_roster.h/.cc`，2.3）

```cpp
inline constexpr int kHeroSlotCount = 5;   // 角色选择页的栏位数

struct HeroTemplate { std::string name; int max_hp; int base_energy; };

HeroTemplate HeroForSlot(int slot);        // 栏位 -> 英雄配置
```

目前 5 个栏位全部返回「战士」（30 生命、3 能量），越界的栏位也返回战士。`Run` 的构造函数通过它造出英雄，以后给某个栏位换成别的英雄，只改 `HeroForSlot`，选择页与 `Run` 都不用动。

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

具体调用顺序（写代码时按此实现，并写进类注释）：

**`Start()`**

1. 记录开局英雄生命（供结算算损失），写日志「战斗开始：英雄 对阵 敌人们」。
2. `deck_.Reset()`：把全部卡牌收回抽牌堆并洗牌。
3. （2.2）对每个敌人调用 `ChooseNextIntent(hero)`：每个敌人各自决定第一个意图，供玩家查看。
4. 进入 `BeginPlayerTurn()`。

**`BeginPlayerTurn()`（私有）**

1. `phase_ = kPlayerTurn`，`++turn_`。
2. `hero_.OnTurnStart()`：清空英雄护盾、能量回满至 `base_energy`。
3. `deck_.Draw(kCardsPerTurn)`：抽 5 张（含洗牌逻辑），记录抽牌结果。
4. 触发 `on_changed`。

**`TryPlayCard(index, target)`**

校验顺序固定为「战斗是否结束 → 回合 → 索引 → 目标 → 能量」，前四步任一失败都**不扣能量、不弃牌、不改任何战斗数据**，只写 `last_message_` 供界面显示：

1. 战斗已结束 → 返回 `kBattleEnded`；`phase_ != kPlayerTurn` → 返回 `kNotPlayerTurn`。
2. `index` 越界（`CardAt(index) == nullptr`）→ 返回 `kInvalidHandIndex`。
3. `card->target() != target.side` → 返回 `kInvalidTarget`，消息形如「「打击」只能对敌人使用」「「防御」只能对自己使用」；（2.2）打敌人时 `target.enemy_index >= enemies_.size()` 也返回 `kInvalidTarget`，消息「这个敌人已经不在场上」。
4. `hero_.CanAfford(cost)` 为假 → 返回 `kNotEnoughEnergy`，消息写明「能量不足」。
5. 把 `target` 解析成具体单位（英雄，或 `enemies_[enemy_index]`），`deck_.PlayCard(index, hero_, 该单位, log_)` 扣能量并结算效果，该牌移入弃牌堆。
6. （2.2）`RemoveDeadEnemies()`：把 `hp <= 0` 的敌人从 `enemies_` 中移除（`std::stable_partition` 保持剩余敌人的顺序），逐个写「X 被击败」日志；若 `enemies_` 变空 → `phase_ = kVictory`。
7. 触发 `on_changed`，返回 `kOk`。

**`EndPlayerTurn()`**

1. 仅当 `phase_ == kPlayerTurn` 时才继续，否则忽略。
2. `deck_.DiscardHand()`。
3. `phase_ = kEnemyTurn`。
4. （2.2）按 `enemies_` 的顺序**依次**调用每个敌人的 `TakeTurn(hero_, log_)`：先清自己的护盾，再按自己的 `intent()` 行动。每个敌人行动后立即检查 `hero_.IsAlive()`：死亡 → `phase_ = kDefeat`，写日志，**后面的敌人不再行动**，直接结束。
5. 全部行动完且英雄存活，对每个敌人调用 `ChooseNextIntent(hero_)`：规划下一回合意图。
6. 进入 `BeginPlayerTurn()`（下一轮）。

**胜负判定**：任何一次伤害结算之后立即检查 `hp <= 0`；英雄死亡优先结束战斗，不再结算后续效果；每个敌人独立死亡并被移除，场上敌人全部死亡才算胜利，已死亡的敌人不会再行动。

**跑局流程**（2.2，由 `Run` 与场景配合完成）：

1. （2.3）主菜单点「开始单机游戏」→ 选英雄栏位 → 选地图（沙盒里可玩的地图）→ 新建 `Run(seed, 栏位, 地图副本)` → 关卡地图：起点是固定入口，不是关卡，一开始可选的是第 1 层的所有分支。
2. 点战斗类关卡 → `Run::EnterLevel(id)` → 进入战斗界面，`Battle::Start()`；点休息点 / 宝箱 / 特殊事件 → `Run::PassLevel(id)` 直接通过，回到地图。
3. 战斗结束 → 界面调用 `Run::Settle()` → 显示结算（用时回合数、打出牌数、击败敌人数、剩余/损失生命）。
4. 胜利且还有后继 →「选择下一关」回到地图，已通过的关卡变暗，只剩刚通过关卡的后继可点（汇合的关卡可以从任一前驱进入）；最后一关胜利显示「通关」；失败显示「失败」并可「重新开始」（用同一个英雄栏位和同一张地图新建 `Run`）；最后一关是非战斗关卡时，通过后直接在地图页显示「通关」。

---

## 4. 继承与多态：设计意图说明

| 基类 | 派生类 | 虚函数 | 为什么这样设计 |
| --- | --- | --- | --- |
| `Combatant`（抽象） | `Hero`、`Enemy` 及其子类 | `OnTurnStart`（纯虚） | 生命、护盾、伤害结算只实现一次，规则不可能在英雄和敌人之间漂移 |
| `Enemy`（抽象） | `Slime`、`Shellback`（2.2） | `ChooseIntent`、`ExecuteIntent`（均纯虚） | `Battle` 通过 `Enemy&` 驱动一组敌人，每个敌人有自己的意图与行动；新增敌人只写子类，意图展示与执行流程统一 |
| `Card`（抽象） | `AttackCard`、`DefendCard` | `Play`、`Description`（纯虚）、`target`（构造时固定的数据） | 牌堆只保管 `unique_ptr<Card>`，出牌时不写 `if (kind == attack)` 分支；新增卡牌类型不动 `Deck` 与 `Battle` |

写作要求：

- 覆写一律写 `override`，不写 `virtual`；基类析构函数声明为 `virtual ~X() = default;`。
- 基类构造函数 `protected`，禁止直接实例化抽象类。
- 派生类使用 `final`，表示 2.1 阶段不再往下派生。
- 不允许在基类里用 `typeid`、`dynamic_cast` 或自建类型标签来区分具体类型；需要区分「我方/敌方」时用基类指针的归属关系，需要区分目标归属时读 `Card::target()`，需要区分卡牌类型时用 `kind()` 只做界面配色，不做逻辑分支。

**要满足的 C++ 特性（答辩可写）**

1. **类与继承、多态**：`Combatant → Hero/Enemy → Slime/Shellback`、`Card → AttackCard/DefendCard`，严格按上表。
2. **STL 容器与智能指针**：`std::vector<std::unique_ptr<Card>>` 管理三个牌堆，所有权单一且随 `Deck` 析构自动释放；`std::vector<std::string>` 保存日志。
3. **函数对象**：`Battle::SetOnChanged(std::function<void()>)` 用于状态变化通知，界面不必继承 `Battle`。
4. **枚举类**：`BattlePhase`、`PlayResult`、`CardKind`、`IntentKind`、`TargetSide` 全部用 `enum class`，避免裸 `int` 状态码。
5. **工厂函数与描述结构**（2.2）：`MakeCard(CardSpec)`、`MakeEnemy(EnemySpec)` 让关卡和卡组配方只写数据，不依赖具体类。
6. **模板/算法库**：`std::shuffle`、`std::min/max`、`std::move` 与 `std::mt19937` 完成可复现的洗牌；`std::optional<std::size_t>` 表示「当前没有选中的牌」。

---

## 5. 表现层改造（`scenes/game_scene` 与 `ui/`）

`GameScene` 从占位页改造成战斗界面，持有一个 `std::unique_ptr<combat::Battle>`。

界面元素与刷新规则：

| 区域 | 内容 | 刷新时机 |
| --- | --- | --- |
| 左侧英雄面板 | 名称、血条（含灰色护盾层与「（护盾 N）」）、「能量 当前/上限」 | 每次 `on_changed` |
| 右侧敌人面板 | （2.2）每个活着的敌人一个面板，按数量整体居中：名称、血条（同上）、各自的意图文字「意图：攻击 6」或「意图：防御 5」；死亡的敌人不再有面板。（2.3 修订）敌人一行最宽 860 像素：每个面板占 280 像素，敌人多到放不下时（如 4 个）所有面板按 `槽宽 / 280` 等比缩小，保证不超出页面 | 每次 `on_changed` |
| 底部手牌区 | 每张牌一个 `CardView`：名称、费用角标、效果描述；能量不足时变灰；选中的牌金色双框并上抬 | 每次 `on_changed` |
| 右下角 | 「结束回合」按钮 | 每次 `on_changed`；非玩家回合或战斗结束时禁用 |
| 左上方日志区 | `BattleLog::Last(4)` | 每次 `on_changed` |
| 屏幕中部 | 一句反馈：最近一次操作结果，或「已选择「X」，请点击…」的提示；拒绝用红字 | 每次 `on_changed` |
| 右上角 | （2.2）「关卡：标题」与「返回主菜单」 | 进入战斗时 |
| 战斗结束 | 覆盖层显示「胜利 / 失败 / 通关」与结算数据；按钮：胜利有后继→「选择下一关」；通关或失败→「重新开始」；另有「返回主菜单」 | 进入 `kVictory`/`kDefeat` 时调用一次 `Run::Settle()` |

战斗界面采用左右对称布局：英雄与敌人在同一水平线上（名称、血条、状态三行对齐），「结束回合」固定在页面右下角。

新增控件：

- `ui/hp_bar.h/.cc`：`class HpBar : public cocos2d::Node`，构造时给定尺寸；`SetValue(int current, int max, int block)` 用 `DrawNode` 画底槽、填充条和**覆盖在血条之上的灰色护盾层**（宽度 `block / max`，封顶满条），文字显示「当前/上限」，有护盾时追加「（护盾 N）」。血条颜色随比例变化（>50% 绿色、>25% 橙色、其余红色）。
- `ui/card_view.h/.cc`：`class CardView : public cocos2d::Node`，`Create(card, affordable, selected, on_click)` 封装一张牌的名称、费用、描述与「已选择、未发出」状态（`selected` 为真时画金色双框）。未选中时点击 → `GameScene::OnCardClicked(index)`，只改变选择状态，不调用 `Battle`。
- `ui/target_zone.h/.cc`：`class TargetZone : public cocos2d::Node`，覆盖在角色面板上的透明点击区，`Mode` 为 `kIdle`（不显示边框）、`kValidTarget`（金色框）、`kInvalidTarget`（红色框）三态。有牌被选中时，与 `card->target()` 一致的一侧亮金框，另一侧亮红框；点击时回调 `GameScene::OnTargetClicked(side)`，由它调用 `Battle::TryPlayCard`。

**（2.2）关卡地图场景** `scenes/level_map_scene.h/.cc`：

- 左边是「起点」框（不可点，它不是关卡），向第 1 层的每个关卡连线；其后每一层一列、同列竖向排开，连线带箭头圆点。每个关卡只显示名字和类型（如「普通战斗」），不显示敌人，已通过的在类型后加「（已通过）」。
- 只有 `Run::available_levels()` 里的关卡按钮可点，其余（未解锁、已通过）变暗；点击调用 `Run::EnterLevel(id)`，成功才切换到战斗场景；非战斗关卡走 `Run::PassLevel`。
- 顶部显示英雄当前/最大生命与牌组张数，用来看到生命是否被带入下一关。
- **缩放与平移**（2.3 再次修订）：地图放进 `ui/map_viewport` 的 `MapViewport`（裁剪窗口）。地图按自然大小排好后，用户可以用鼠标滚轮以光标为中心放大缩小（0.15 到 3 倍），用拖动空白处、鼠标中键或右键拖动、方向键横向和纵向平移，也可以点右上角的「－」「＋」「适应」（适应=整张显示，最大 1 倍）。用户没有操作过时自动适应；缩放和平移状态存在 `MapViewState`，场景重建后保留。地图小于窗口时居中，大于窗口时限制平移范围。`MenuButton` 对窗口外的部分不响应点击和悬停（`MapViewport::IsClippedOut`）。地图页面（沙盒）使用同一套 `LayoutMap` + `MapViewport`。

**场景之间共享状态：** `scene_manager` 提供 `StartNewRun(英雄栏位, 地图)` 与 `CurrentRun()`，当前 `Run` 是 `std::shared_ptr<run::Run>`，由它持有一份。战斗场景和关卡地图场景各自再持有一份：「重新开始」会在旧战斗场景还在淡出时就换掉当前的 `Run`，场景自己持有引用才保证旧 `Run` 和它的 `Battle` 不会被提前释放；`Battle` 的回调用「场景还活着」标记保护，场景销毁后回调什么也不做。

**（2.3）页面流转：**

```
主菜单 ─开始单机游戏─> 选英雄 ─选栏位─> 选地图 ─选可玩的地图─> 关卡地图 ─> 战斗
  ├────地图沙盒───────> 沙盒（地图列表）─点地图─> 地图页面 ─查看节点─> 关卡节点设置页面
  └────敌人图册───────> 图册（敌人列表 + 详情）
各页面左下或底部有返回按钮；地图页面返回沙盒，节点设置页面返回地图页面。
```

- **敌人图册** `scenes/enemy_gallery_scene`：左侧列出图册里的敌人，被选中的用「【】」标出；右侧显示名称、满血的血条（直接复用 `HpBar`）、生命值上限和「行动模式」文字（`DescribeAction`）。
- **选英雄** `scenes/character_select_scene`：并排 5 个栏位，每个显示栏位号、英雄名与生命、能量；点击记下栏位（`SetSelectedHeroSlot`）并进入选地图。
- **选地图** `scenes/map_select_scene`：列出沙盒里的地图，每页 5 个；`PlayProblem()` 不为空的地图变暗并在旁边显示原因；点击可玩的地图 → `StartNewRun(栏位, 地图)` → 关卡地图。
- **地图沙盒** `scenes/sandbox_scene`：地图列表（每页 5 个）；点名字进入地图页面；「删除」要点两次（第二次按钮变为「确认删除？」）；「新增地图」建一张新地图，里面有一个第 1 层关卡，建好即可游玩。
- **地图页面** `scenes/map_editor_scene`：用 `LayoutMap` 画出「起点」和各层关卡，一层一列（列顶标「第 N 层」），同列内按前驱的平均高度排序以减少连线交叉，连线带箭头圆点，放在可缩放、可平移的 `MapViewport` 中；点关卡选中（金色框），点「起点」只会提示它是固定入口。顶部「新增节点所在层」用「－」「＋」选层（1 到 10），之后「新增节点」就加到那一层。底部工具栏：新增节点、删除节点、查看节点（进入节点设置页面）、新增连接、删除连接。「新增连接」「删除连接」先选起始关卡，再点按钮进入对应模式，再点目标关卡；连接被规则拒绝时（连自己、同一层、返回前面的层、重复）在状态行用红字说明原因，地图不变。状态行下面一行显示这张地图能不能玩（例如某关没有前驱时说明是哪一关）。顶部的地图名称是输入框。
- **关卡节点设置页面** `scenes/node_editor_scene`：关卡名称（输入框，旁边显示所在层，建好后不能改层）；关卡模板（6 个按钮，选中的用「【】」标出）；随模板变化的下半部分：战斗类显示敌人列表，每行有「修改」「删除」，下面有「新增敌人」（最多 4 个），修改和新增都弹出图册列表让玩家选；宝箱类显示 3 个宝箱模板按钮；休息点显示「无需进一步设置」；特殊事件显示一个多行输入框（最多 80 字）。每次修改立即保存。
- **输入框** `ui/text_input`：基于引擎的 `TextFieldTTF`（使用游戏自己的字体，能显示中文）；点击框内开始输入，点击框外或按回车结束，结束时回调带出文字；限制最大字数、不接受换行。

所有会重建界面的页面都继承 `RebuildableScene`：按钮点击只改数据并 `RequestRebuild()`，下一帧再重画，避免在按钮自己的触摸回调里销毁它。

选牌与出牌的完整交互：

1. 玩家点手牌 → `GameScene` 记录 `selected_index_`（`std::optional<std::size_t>`），刷新手牌与所有目标区，不调用 `Battle`。
2. 再点同一张牌 → 取消选择；点另一张牌 → 改为选中它。
3. 玩家点目标区（英雄面板，或第 i 个敌人的面板，对应 `Target::OnHero()` / `Target::OnEnemy(i)`）→ `TryPlayCard(selected_index_, target)`：
   - `kOk`：清除选择，手牌与血条随 `on_changed` 刷新。
   - `kInvalidTarget` / `kNotEnoughEnergy`：保留选择、红字提示原因，玩家可以直接改点另一侧或换牌。
4. 没有选牌就点目标区 → 只提示「请先选择一张手牌」，不调用 `Battle`。
5. 结束回合或战斗结束时清除选择。

表现层要求：

- 选牌不需要额外确认弹窗；`TryPlayCard` 的无效结果必须给出可见反馈（中央红字，并保持选择），且不消耗能量、不弃牌。
- 场景初始化流程：取 `CurrentRun()->battle()`（由地图场景的 `EnterLevel` 创建），注册 `SetOnChanged` 回调，调用 `Start()`，然后手动刷新一次。当前没有处于战斗中的 `Run` 时场景创建失败（返回 `nullptr`）。
- 场景析构时清除 `Battle` 上的回调，因为 `Battle` 归 `Run` 所有，比场景活得久。
- 刷新一律经 `scheduleOnce(..., 0.0f, "game_scene_refresh")` 延迟执行，避免在手牌自己的触摸回调里销毁它。
- 战斗结束后「结束回合」按钮禁用，只保留返回主菜单的出口。
- 保留现有「返回主菜单」入口（放在界面角落，避免与战斗按钮混淆）。

---

## 8. 验收清单

### 2.1 验收清单

| 2.1 功能项 | 实现位置 | 判定方式 |
| --- | --- | --- |
| 英雄基础/当前生命 | `Combatant`、`Hero` 构造参数 | 界面显示 `30/30` |
| 英雄基础/当前能量 | `Hero::base_energy_`、`Energy()` | 回合开始显示 `3/3` |
| 英雄护盾 | `Combatant::block_`、`GainBlock`、`HpBar` 灰色覆盖层 | 打防御牌后灰色层出现，下回合开始清零 |
| 英雄死亡判定 | `Combatant::IsAlive`、`Battle` | 敌人攻击后生命归零 → 失败覆盖层 |
| 敌人基础/当前生命 | `Combatant`；`Slime` 构造 | 界面显示 `15/15`，随攻击下降 |
| 敌人基础攻击力 | `Slime::attack_damage_` | 意图显示「意图：攻击 6」 |
| 敌人行动 | `Slime::ExecuteIntent` | 结束回合后英雄掉血 |
| 敌人死亡判定 | `Battle::TryPlayCard` | 生命归零立即胜利 |
| 初始化牌组 | `Battle` 构造 + `Deck::Reset` | 抽牌堆显示初始张数 |
| 抽牌堆/手牌/弃牌堆 | `Deck` 三个私有容器 | 界面显示三堆数量 |
| 抽取卡牌 | `Deck::Draw` | 回合开始抽 5 张 |
| 选牌 | `GameScene::selected_index_`、`CardView` 选中态 | 点牌后金框、上抬，未调用 `Battle` |
| 指定目标 | `Card::target`、`TargetZone`、`Battle::TryPlayCard(index, target)` | 攻击牌点英雄被拒；点敌人生效 |
| 错误目标 | `PlayResult::kInvalidTarget` | 红字提示且牌保持选中，能量不变 |
| 卡牌费用 | `Card::Cost`、`Hero::SpendEnergy` | 费用角标、能量扣减 |
| 使用后进弃牌堆 | `Deck::PlayCard` | 弃牌堆数量 +1 |
| 攻击牌固定伤害 | `AttackCard::Play` | 敌人掉 6 点（无护盾时） |
| 防御牌加护盾 | `DefendCard::Play` | 英雄护盾 +5 |
| 最小战斗流程 1–10 | `Battle::Start` / `TryPlayCard` / `EndPlayerTurn` | 连续点击、观察日志与血条 |

### 2.2 验收清单

| 2.2 功能项 | 实现位置 | 判定方式 |
| --- | --- | --- |
| 英雄生命跨关卡保留 | `Run::hero_` | 通过第一关后进入地图，顶部生命与结算一致；进入下一关开局生命相同（`TestHeroHpAndDeckCarryOver`） |
| 抽牌堆和弃牌堆持续更新 | `Deck`（由 `Run` 持有） | 下一场战斗开始时手牌 + 抽牌堆 = 10，弃牌堆 = 0 |
| 手牌跨阶段正确管理 | `Deck::DiscardHand`、`Deck::Reset` | 回合结束手牌清空；新战斗不残留旧手牌 |
| 能量按回合规则刷新 | `Hero::OnTurnStart` | 每个玩家回合开始都是 3/3 |
| 死亡敌人从战场移除 | `Battle::RemoveDeadEnemies` | 杀死一个敌人后面板消失，另一个居中，且不再行动 |
| 正式战斗前的关卡流程展示 | `LevelMapScene` | 进入游戏后先看到地图：起点连向第 1 层的两个分支，之后汇合到第 2 层；每个关卡只显示名字和类型 |
| 玩家选择起点进入 | `Run::EnterLevel`、`available_levels()` | 开始时可点的是第 1 层的所有分支；第 2 层的关卡点了没有反应（`TestRunStartsWithTheFirstLayer`） |
| 胜负判断 | `Battle::TryPlayCard`、`EndPlayerTurn` | 全部敌人死亡胜利；英雄生命为 0 失败 |
| 战斗结束后的数据结算 | `Battle::summary`、`Run::Settle`、结算覆盖层 | 显示回合数、出牌数、击败数、剩余/损失生命 |
| 下一个关卡选择 | `Run::available_levels()`、`LevelMapScene` | 通过一个分支后，可选的是它的后继（汇合关卡）；走过的关卡变暗并标「已通过」 |
| 抽牌堆为空时洗混弃牌堆 | `Deck::Draw` | `TestDrawReshufflesDiscard` |
| 弃牌堆也为空时停止抽牌 | `Deck::Draw` | `TestDrawStopsWhenBothPilesEmpty` |
| 正确处理抽牌数量不足 | `Deck::Draw` 返回实际张数 | 同上，返回 3 而不是 5 |
| 防止重复抽取同一张卡牌 | 每张牌只存在于一个容器 | `TestNoCardIsDrawnTwice` |
| 支持多个敌人 | `Battle::enemies_` | 「林间小径」「岩石洞窟」各有两个敌人 |
| 每个敌人拥有独立属性 | `Combatant` 各自的生命与护盾 | 打击小史莱姆不影响甲壳虫（`TestAttackHurtsOnlyTheChosenEnemy`） |
| 每个敌人有自己的行动 | `Slime` / `Shellback` 的 `ExecuteIntent` | 甲壳虫显示防御，小史莱姆显示攻击（`TestEnemiesHaveOwnIntents`） |
| 每个敌人可以独立死亡 | `RemoveDeadEnemies` | `TestDeadEnemyIsRemovedAndBattleContinues` |
| 敌人依次执行行动 | `EndPlayerTurn` 的循环 | 日志里先甲后乙（`TestEnemiesActInOrder`）；英雄倒下后后面的敌人不行动（`TestDefeatStopsRemainingEnemies`） |
| 只能使用自己拥有的手牌 | `Deck::CardAt` | 越界索引返回 `kInvalidHandIndex` |
| 费用足够才能使用 | `Battle::TryPlayCard` | `kNotEnoughEnergy`，能量与牌堆不变 |
| 必须处于正确的回合 | `phase_` | 敌方回合或战斗结束时返回 `kNotPlayerTurn` / `kBattleEnded` |
| 目标必须合法 | `Target`、`kInvalidTarget` | 攻击牌点英雄、防御牌点敌人、点已死亡敌人都被拒绝 |
| 非法操作不改变游戏状态 | 校验在结算前完成 | 各 `Test*Rejected` 检查能量、手牌、弃牌堆、生命都不变 |

### 2.3 验收清单

| 2.3 功能项 | 实现位置 | 判定方式 |
| --- | --- | --- |
| 菜单页面有地图沙盒、敌人图册入口 | `MainMenuScene` | 主菜单出现「地图沙盒」「敌人图册」 |
| 敌人图册里有史莱姆、小史莱姆、甲壳虫 | `EnemyCatalog::Default` | `TestEnemyCatalog`；图册页面左侧三项 |
| 点击敌人看血条和行动模式 | `EnemyGalleryScene`、`DescribeAction` | 右侧显示血条和行动模式文字 |
| 进入游戏先选英雄（5 个空位，都是战士） | `CharacterSelectScene`、`HeroForSlot` | 选英雄页并排 5 个「战士」栏位 |
| 再选地图（沙盒里的地图，预留基础地图） | `MapSelectScene`、`MapLibrary::CreateDefault` | 选地图页有「基础地图」，点击后进入关卡地图 |
| 沙盒页面有若干地图 | `SandboxScene` | 列表显示地图名和关卡数 |
| 新增、删除、查看地图 | `MapLibrary::AddMap/RemoveMap`、`SandboxScene` | `TestLibraryAddAndRemove`；「新增地图」「删除」（二次确认）、点名字进入地图页面 |
| 地图是以起点为唯一源点的有向无环图（AOV 形式） | `MapDef::AddEdge`、`PlayProblem` | `TestEdgeRules`：连自己、连同层、返回前面的层、重复都被拒绝；多个前驱允许；`TestPlayProblems`：第 2 层以后没有前驱即不可玩 |
| 起点是哨兵，不是关卡，且不能有前驱 | `MapDef::FirstLayer`、`Run` 构造 | 起点不在 `nodes()` 里；第 1 层的关卡都由起点通向，且无法再被连入（`TestDefaultMapShape`） |
| 旧版保存文件仍能读 | `MapLibrary::Parse` | `TestOldTreeFormatGainsLayers` |
| 新增、删除、查看节点 | `MapDef::AddNode/RemoveNode`、`MapEditorScene` | `TestRemoveNodeDropsItsEdges`；工具栏三个按钮，「查看节点」进入设置页面 |
| 节点之间新增、删除有向连接 | `AddEdge/RemoveEdge`、连接模式 | 地图页面「新增连接」「删除连接」，被拒绝时红字说明 |
| 关卡名称（填写类） | `NodeEditorScene` + `TextInput` | 输入后保存，地图页面上节点名同步变化 |
| 关卡模板（选择类） | `LevelType`、6 个按钮 | 点击切换，选中的有「【】」 |
| 战斗类可新增、删除、修改敌人（来自图册） | `BuildBattlePanel`、`ShowEnemyPicker` | 弹出图册列表选择；最多 4 个；没有敌人时地图显示「不可游玩」 |
| 宝箱类有宝箱模板（选择类） | `ChestTemplate`、`BuildChestPanel` | 3 个宝箱按钮 |
| 休息类无需填写 | `NodeEditorScene` | 只显示一行说明 |
| 特殊事件有文本框描述（填写类） | `BuildEventPanel` | 多行输入框，最多 80 字 |
| 关卡类型模板预留且仅展示 | `LevelType`、`Run::PassLevel` | 6 种类型都能选；非战斗类在游戏里直接通过（`TestNonBattleLevelsArePassedThrough`） |
| 地图保存与读取 | `MapLibrary::Serialize/Parse` | `TestLibraryRoundTrip`、`TestLibraryRejectsBadText` |
