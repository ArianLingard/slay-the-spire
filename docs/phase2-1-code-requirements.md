# 第二阶段 2.1「最小轮次模板」代码需求说明

> 本文把 2.1 的功能清单翻译成可直接照着写代码的规格：谁是一个对象、对象内部封装什么数据与函数、函数用什么算法、类之间如何继承与多态协作。
> 适用范围：只做「一个英雄 + 一个敌人 + 两种卡牌 + 一个回合循环」，不做卡组构筑、遗物、多敌人、联机。
> 代码标准与命名遵循 `AGENTS.md` 指向的 Google C++ Style Guide（C++17）。所有新代码放在 `sts` 命名空间下，文件后缀 `.cc`/`.h`。

---

## 1. 分层与总体思路

战斗逻辑与界面严格分成两层，中间只通过一个 `Battle` 门面对象交互：

```
+---------------------------  表现层（依赖 cocos2d-x）  ---------------------------+
|  scenes/game_scene   战斗界面：血条、能量、手牌、意图、日志、结束回合按钮       |
|  ui/hp_bar          血条控件                                                     |
|  ui/card_view       手牌卡片控件                                                 |
+----------------------------------+-----------------------------------------------+
                                   |  调用 TryPlayCard / EndPlayerTurn
                                   |  读取 hero() / enemy() / deck() / phase()
+----------------------------------v-----------------------------------------------+
|  combat/battle       战斗门面：持有英雄、敌人、卡组，驱动回合状态机              |
|  combat/hero         英雄（能量、护盾继承自 Combatant）                          |
|  combat/enemy        敌人基类（意图）与具体敌人                                  |
|  combat/combatant    战斗单位抽象基类（生命、护盾、伤害结算）                    |
|  combat/card         卡牌抽象基类与攻击牌、防御牌                                |
|  combat/deck         抽牌堆、手牌、弃牌堆与洗牌、抽牌算法                        |
|  combat/battle_log   战斗日志（只追加的事件记录）                                |
+----------------------------------------------------------------------------------+
```

硬性约束：

1. `Classes/combat/` 下的文件**不允许** `#include "cocos2d.h"`，也不使用 `cocos2d::` 任何符号。这样战斗规则可以脱离图形环境单独编译、单独测试（为后续加分项「可运行的单元测试」打基础）。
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
class Combatant {
 public:
  virtual ~Combatant() = default;

  int MaxHp() const;
  int Hp() const;
  int Block() const;
  bool IsAlive() const;            // hp_ > 0

  // 受到伤害：先扣护盾，剩余部分扣生命。返回实际扣掉的生命值。
  int TakeDamage(int amount);
  void GainBlock(int amount);      // block_ += max(0, amount)
  void ClearBlock();               // block_ = 0，回合开始时调用
  void Heal(int amount);           // 可选：hp_ = min(max_hp_, hp_ + amount)

  // 纯虚函数：子类必须回答「我叫什么」和「我的回合开始时做什么」。
  virtual const std::string& DisplayName() const = 0;
  virtual void OnTurnStart() {}

 protected:
  Combatant(std::string name, int max_hp);
  // 供子类在需要时使用（例如未来的中毒无视护盾直接扣血）：
  void SetHpDirectly(int hp);
};
```

`TakeDamage` 的算法（必须写成一段可读的步骤，并在注释中说明）：

1. 把 `amount` 截断为非负：`amount = std::max(0, amount)`。
2. 护盾吸收：`absorbed = std::min(block_, amount)`；`block_ -= absorbed`；`amount -= absorbed`。
3. 剩余伤害扣生命：`hp_ = std::max(0, hp_ - amount)`。
4. 返回 `absorbed` 之后真正扣掉的生命值。护盾永远不变成负数，生命值不会低于 0，溢出伤害不会转移到任何其它目标。

**规则一致性要求（写进类注释）**：伤害先由护盾吸收，护盾不足才扣生命；护盾在该单位**自己的回合开始时**清空。2.1 阶段没有中毒、没有穿透护盾的效果，后续阶段若加入，必须在 `TakeDamage` 附近新增一个明确的入口，不允许绕过此函数直接改 `hp_`。

### 2.2 `Hero`——英雄（`combat/hero.h/.cc`）

继承 `Combatant`，在共性之外增加能量。

```cpp
class Hero final : public Combatant {
 public:
  Hero(std::string name, int max_hp, int base_energy);

  int BaseEnergy() const;
  int Energy() const;
  bool CanAfford(int cost) const;   // Energy() >= cost
  bool SpendEnergy(int cost);       // 够则扣除并返回 true，不够返回 false 且不变
  void RefillEnergy();              // energy_ = base_energy_

  const std::string& DisplayName() const override;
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
  const Intent& CurrentIntent() const;  // 界面用：只读查看下一步
  void TakeTurn(Hero& hero);            // 模板方法：清护盾 -> 执行意图 -> 记录日志
  void ChooseNextIntent();              // 调 ChooseIntent，写入 current_intent_

  const std::string& DisplayName() const override;

 protected:
  Enemy(std::string name, int max_hp);

  // 纯虚函数：子类根据当前战斗状态决定下一步意图。
  virtual Intent ChooseIntent(const Hero& hero) const = 0;
  virtual void ExecuteIntent(Hero& hero) = 0;
  void SetIntent(Intent intent);        // 允许子类临时改写意图

 private:
  Intent current_intent_;
};
```

算法要点：

- `TakeTurn` 是**模板方法模式**：固定「清空自己的护盾 → 执行当前意图 → 记录日志」三步，子类只覆写执行细节。
- `ChooseNextIntent` 在战斗开始和每回合敌人回合结束后调用，保证玩家在自己回合中看到的始终是「下一次真正会执行」的意图。
- 如果某个敌人在玩家回合中因状态变化改写了意图（2.2 再实现），必须调用 `SetIntent`，界面刷新时以 `CurrentIntent()` 为准。

2.1 只实现一个具体敌人，但按「基类 + 子类」搭好结构：

```cpp
class JawWorm final : public Enemy {   // 名字可自拟，如「史莱姆」「训练木桩」
 public:
  explicit JawWorm(int max_hp = 44, int attack_damage = 6);
 protected:
  Intent ChooseIntent(const Hero& hero) const override;  // 固定「攻击 6」
  void ExecuteIntent(Hero& hero) override;               // hero.TakeDamage(6)
 private:
  int attack_damage_;
};
```

2.1 的意图可以固定，但 `ChooseIntent` 必须是虚函数，2.2 增加「根据状态改变意图」的敌人时只新增子类，不动战斗流程与界面。

### 2.4 `Card`——卡牌抽象基类（`combat/card.h/.cc`）

卡牌对外暴露「费用、名称、效果描述」，对内由子类实现「打出去以后发生什么」。

```cpp
enum class CardKind { kAttack, kSkill };

class Card {
 public:
  virtual ~Card() = default;

  int Cost() const;
  const std::string& Name() const;
  CardKind Kind() const;

  // 能否在当前局面打出（默认只看费用之外的额外条件）。
  virtual bool CanPlay(const Battle& battle) const;
  // 结算效果。调用前 Battle 已校验：玩家回合、能量足够、目标存活。
  virtual void Play(Hero& hero, Enemy& enemy, BattleLog& log) const = 0;
  // 界面显示用的一行效果描述，例如「造成 6 点伤害」。
  virtual std::string Description() const = 0;

 protected:
  Card(std::string name, int cost, CardKind kind);

 private:
  std::string name_;
  int cost_;
  CardKind kind_;
};
```

两种具体卡牌（**继承 + 多态**的核心演示）：

```cpp
class AttackCard final : public Card {
 public:
  AttackCard(std::string name, int cost, int damage);
  void Play(Hero& hero, Enemy& enemy, BattleLog& log) const override;
  std::string Description() const override;   // "造成 6 点伤害"
 private:
  int damage_;
};

class DefendCard final : public Card {
 public:
  DefendCard(std::string name, int cost, int block);
  void Play(Hero& hero, Enemy& enemy, BattleLog& log) const override;
  std::string Description() const override;   // "获得 5 点护盾"
 private:
  int block_;
};
```

实现要求：

- `AttackCard::Play`：调用 `enemy.TakeDamage(damage_)`，把「造成 X 伤害（护盾吸收 Y）」写入日志。目标固定为当前唯一敌人；2.2 引入多目标时再扩展，不在 2.1 预留指针参数。
- `DefendCard::Play`：调用 `hero.GainBlock(block_)`，写日志。
- 卡牌对象构造后不再改变（`Play` 为 `const`）。牌组里存放的是 `std::unique_ptr<Card>`，通过基类指针调用 `Play`，玩家不需要知道手里是哪一种牌——这就是运行时多态。

### 2.5 `Deck`——卡组与三个牌堆（`combat/deck.h/.cc`）

把「抽牌堆 / 手牌 / 弃牌堆」和洗牌、抽牌、弃牌算法封装在一个类里，三堆数据对外只读。

```cpp
class Deck {
 public:
  Deck(std::vector<std::unique_ptr<Card>> starting_cards, std::uint32_t seed);

  // 把全部卡牌洗入抽牌堆，清空手牌与弃牌堆。战斗开始时调用一次。
  void Reset();

  // 抽 count 张。抽牌堆空时把弃牌堆洗回抽牌堆；两堆都空则提前结束。
  // 返回实际抽到的张数。
  int Draw(int count);

  // 打出第 index 张手牌：再次校验费用，成功则从手牌移入弃牌堆并返回 true。
  bool PlayCard(std::size_t index, Hero& hero, Enemy& enemy, BattleLog& log);

  // 回合结束：整手牌进入弃牌堆。
  void DiscardHand();

  const std::vector<std::unique_ptr<Card>>& Hand() const;
  int DrawPileSize() const;
  int DiscardPileSize() const;
  bool IsHandIndexValid(std::size_t index) const;
  const Card* CardAt(std::size_t index) const;   // 只读，越界返回 nullptr

 private:
  void Shuffle(std::vector<std::unique_ptr<Card>>* pile);
  void ReshuffleDiscardIntoDraw();

  std::vector<std::unique_ptr<Card>> draw_pile_;
  std::vector<std::unique_ptr<Card>> hand_;
  std::vector<std::unique_ptr<Card>> discard_pile_;
  std::mt19937 rng_;
  std::uint32_t seed_;
};
```

算法要求：

- **洗牌**：使用 `std::shuffle(pile->begin(), pile->end(), rng_)`，`rng_` 为 `std::mt19937`，以构造参数 `seed` 初始化。禁止自己写 `rand() % n` 式的取模洗牌。
- **抽牌**（`Draw`）：循环 `count` 次，每次先检查 `draw_pile_` 是否为空；空则调用 `ReshuffleDiscardIntoDraw()`（把弃牌堆整体 `std::move` 到抽牌堆后洗牌）；仍为空则 `break`。非空时把 `draw_pile_.back()` 移入手牌，`pop_back`。手牌上限 10 张，满了停止抽牌并写日志。
- **打出**：先确认 `index` 合法，再取出 `hand_[index]`；`Battle` 负责校验回合与能量，`Deck` 负责扣除能量、调用 `card->Play(...)`、把该 `unique_ptr` 移入 `discard_pile_`、写日志。失败时手牌、能量、牌堆一律不变。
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
  kNotEnoughEnergy,
};

class Battle {
 public:
  // takes ownership of hero/enemy；seed 用于洗牌，便于复现。
  Battle(std::unique_ptr<Hero> hero, std::unique_ptr<Enemy> enemy,
         std::vector<std::unique_ptr<Card>> starting_deck, std::uint32_t seed);

  void Start();                            // 初始化 -> 进入第一个英雄回合

  PlayResult TryPlayCard(std::size_t hand_index);
  void EndPlayerTurn();                    // 弃手牌 -> 敌人行动 -> 下一回合

  BattlePhase phase() const;
  bool IsOver() const;                     // kVictory 或 kDefeat
  const Hero& hero() const;
  const Enemy& enemy() const;
  const Deck& deck() const;
  const BattleLog& log() const;
  const std::string& LastMessage() const;  // 给界面显示的一句反馈

  // 状态变化回调；界面注册后每次操作结束会收到一次通知。
  void SetOnChanged(std::function<void()> on_changed);
};
```

`Battle` 内部固定持有 `std::unique_ptr<Hero>`、`std::unique_ptr<Enemy>`（通过基类指针持有敌人，2.2 换敌人类型不用改 `Battle`），以及一个 `Deck`。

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
                             │  敌人 TakeTurn 完成、检查死亡
                             │
                             +──────> kPlayerTurn（开始下一轮）
                             │
  任意时刻任一方 hp <= 0 ────┴──────> kVictory / kDefeat
```

具体调用顺序（写代码时按此实现，并写进类注释）：

**`Start()`**

1. 记录「战斗开始」。
2. `deck_.Reset()`：把全部初始卡牌洗入抽牌堆。
3. `enemy_.ChooseNextIntent()`：决定第一个意图，供玩家查看。
4. 进入 `BeginPlayerTurn()`。

**`BeginPlayerTurn()`（私有）**

1. `phase_ = kPlayerTurn`。
2. `hero_.OnTurnStart()`：清空英雄护盾、能量回满至 `base_energy`。
3. `deck_.Draw(5)`：抽 5 张（含洗牌逻辑），记录抽牌结果。
4. 触发 `on_changed`。

**`TryPlayCard(index)`**

1. `phase_ != kPlayerTurn` → 返回 `kNotPlayerTurn`（战斗已结束时返回 `kBattleEnded`），不改任何状态。
2. `index` 越界 → 返回 `kInvalidHandIndex`。
3. 取卡的费用，`hero_.CanAfford(cost)` 为假 → 返回 `kNotEnoughEnergy`，**不扣能量、不弃牌**，`LastMessage` 写明「能量不足」。
4. `hero_.SpendEnergy(cost)`，调用卡牌的 `Play(hero, enemy, log)`。
5. 该牌从手牌移入弃牌堆。
6. 检查 `enemy_.IsAlive()`：若已死亡 → `phase_ = kVictory`，写日志。
7. 触发 `on_changed`，返回 `kOk`。

**`EndPlayerTurn()`**

1. 仅当 `phase_ == kPlayerTurn` 时才继续，否则忽略。
2. `deck_.DiscardHand()`。
3. `phase_ = kEnemyTurn`；`enemy_.OnTurnStart()`（清空敌人护盾，2.1 无实际影响）。
4. `enemy_.TakeTurn(hero_)`：按 `CurrentIntent()` 执行，攻击即 `hero_.TakeDamage(value)`。
5. 检查 `hero_.IsAlive()`：死亡 → `phase_ = kDefeat`，写日志，结束。
6. `enemy_.ChooseNextIntent()`：规划下一回合意图。
7. 进入 `BeginPlayerTurn()`（下一轮）。
8. 任一步骤后如果战斗已结束，不再进入下一回合。

**胜负判定**：任何一次伤害结算之后立即检查 `hp <= 0`；英雄死亡优先结束战斗，不再结算后续效果；敌人死亡立即胜利，敌人不再执行本回合行动。

---

## 4. 继承与多态：设计意图说明

| 基类 | 派生类 | 虚函数 | 为什么这样设计 |
| --- | --- | --- | --- |
| `Combatant`（抽象） | `Hero`、`Enemy` 及其子类 | `DisplayName`（纯虚）、`OnTurnStart` | 生命、护盾、伤害结算只实现一次，规则不可能在英雄和敌人之间漂移 |
| `Enemy`（抽象） | `JawWorm`（2.2 起再加更多） | `ChooseIntent`、`ExecuteIntent`（均纯虚） | `Battle` 通过 `Enemy&` 驱动敌人，新增敌人只写子类；意图展示与执行流程统一 |
| `Card`（抽象） | `AttackCard`、`DefendCard` | `Play`、`Description`（纯虚）、`CanPlay` | 牌堆只保管 `unique_ptr<Card>`，出牌时不写 `if (kind == attack)` 分支；新增卡牌类型不动 `Deck` 与 `Battle` |

写作要求：

- 覆写一律写 `override`，不写 `virtual`；基类析构函数声明为 `virtual ~X() = default;`。
- 基类构造函数 `protected`，禁止直接实例化抽象类。
- 派生类使用 `final`，表示 2.1 阶段不再往下派生。
- 不允许在基类里用 `typeid`、`dynamic_cast` 或自建类型标签来区分具体类型；需要区分「我方/敌方」时用基类指针的归属关系，需要区分卡牌类型时用 `Kind()` 只做界面配色，不做逻辑分支。

**要满足的 C++ 特性（答辩可写）**

1. **类与继承、多态**：`Combatant → Hero/Enemy → JawWorm`、`Card → AttackCard/DefendCard`，严格按上表。
2. **STL 容器与智能指针**：`std::vector<std::unique_ptr<Card>>` 管理三个牌堆，所有权单一且随 `Deck` 析构自动释放；`std::vector<std::string>` 保存日志。
3. **函数对象**：`Battle::SetOnChanged(std::function<void()>)` 用于状态变化通知，界面不必继承 `Battle`。
4. **枚举类**：`BattlePhase`、`PlayResult`、`CardKind`、`IntentKind` 全部用 `enum class`，避免裸 `int` 状态码。
5. **模板/算法库**：`std::shuffle`、`std::min/max`、`std::move` 与 `std::mt19937` 完成可复现的洗牌。

---

## 5. 表现层改造（`scenes/game_scene` 与 `ui/`）

`GameScene` 从占位页改造成战斗界面，持有一个 `std::unique_ptr<combat::Battle>`。

界面元素与刷新规则：

| 区域 | 内容 | 刷新时机 |
| --- | --- | --- |
| 左下方英雄面板 | 名称、`HP 当前/上限` 血条、护盾数值、「能量 当前/上限」 | 每次 `on_changed` |
| 右上方敌人面板 | 名称、`HP 当前/上限` 血条、意图文字「攻击 6」或「防御 5」 | 每次 `on_changed` |
| 底部手牌区 | 每张牌一个 `CardView`：名称、费用角标、效果描述；能量不足时变灰 | 每次 `on_changed` |
| 右下角 | 「结束回合」按钮 | 每次 `on_changed`；非玩家回合或战斗结束时禁用 |
| 顶部/侧面日志区 | `BattleLog::Last(5)` | 每次 `on_changed` |
| 战斗结束 | 覆盖层显示「胜利 / 失败」与「返回主菜单」按钮 | 进入 `kVictory`/`kDefeat` |

新增控件：

- `ui/hp_bar.h/.cc`：`class HpBar : public cocos2d::Node`，构造时给定宽度、高度；`SetValue(int current, int max)` 用 `DrawNode` 画底槽和填充条，`SetBlock(int block)` 显示护盾数字。血条颜色随比例变化（>50% 绿色、>25% 橙色、其余红色）。
- `ui/card_view.h/.cc`：`class CardView : public cocos2d::Node`，封装一张牌的名称、费用、描述显示与点击回调；`SetEnabled(bool)` 控制可用/变灰。点击时调用 `Battle::TryPlayCard(index)`，根据 `PlayResult` 决定是否刷新；`kNotEnoughEnergy` 时在日志区提示，不做任何状态修改。

表现层要求：

- 点击手牌与「结束回合」之间不需要模态确认；`TryPlayCard` 的无效结果必须给出可见反馈（日志文字 + 按钮短暂变红皆可），且不消耗能量、不弃牌。
- 场景初始化流程：创建 `Battle`（英雄 80 血、3 能量；敌人 44 血、攻击 6；初始牌组 5 张「打击」+ 4 张「防御」+ 1 张「打击+」可选），调用 `Start()`，注册刷新回调，然后手动刷新一次。
- 战斗结束后「结束回合」按钮禁用，只保留返回主菜单的出口。
- 保留现有「返回主菜单」入口（放在界面角落，避免与战斗按钮混淆）。

---

## 6. 文件与构建

新增文件：

```
Classes/combat/combatant.h/.cc
Classes/combat/hero.h/.cc
Classes/combat/enemy.h/.cc        （Intent + Enemy + JawWorm）
Classes/combat/card.h/.cc         （Card + AttackCard + DefendCard）
Classes/combat/deck.h/.cc
Classes/combat/battle_log.h/.cc
Classes/combat/battle.h/.cc
Classes/ui/hp_bar.h/.cc
Classes/ui/card_view.h/.cc
```

修改文件：

- `CMakeLists.txt`：把上述 `.cc` 加入 `GAME_SOURCE`。
- `Classes/scenes/game_scene.h/.cc`：改为战斗界面。
- `Classes/ui/ui_theme.h`：补充血条、卡牌、意图需要的颜色与字号常量（保持现有「颜色用函数返回」的写法）。

编译要求：`./scripts/build.sh` 一次通过，无新增警告（`-Wall` 视为目标）。

---

## 7. 可测试性要求

- `combat/` 不依赖 cocos2d，可以单独用 `g++` 编译成测试程序。
- 建议新增 `tests/combat_test.cc`（简单的 `assert` 风格 `main` 即可，2.2 再换 gtest），至少覆盖：
  1. 护盾吸收：英雄 5 护盾受到 6 伤害 → 生命 -1、护盾 0。
  2. 抽牌洗回：抽牌堆空、弃牌堆 5 张时抽 3 张 → 抽牌堆剩 2、手牌 3，且总张数不变。
  3. 能量不足：1 能量打出 2 费牌 → 返回 `kNotEnoughEnergy`，手牌数、能量、牌堆均不变。
  4. 出牌进弃牌堆：打出攻击牌后手牌 -1、弃牌堆 +1、敌人生命减少 6。
  5. 死亡判定：敌人生命降到 0 → `phase == kVictory`；英雄生命降到 0 → `phase == kDefeat`。
- 同一种子构造两场战斗，洗牌顺序必须完全一致（可复现）。

---

## 8. 验收清单（对应 2.1 功能项）

| 2.1 功能项 | 实现位置 | 判定方式 |
| --- | --- | --- |
| 英雄基础/当前生命 | `Combatant`、`Hero` 构造参数 | 界面显示 `80/80` |
| 英雄基础/当前能量 | `Hero::base_energy_`、`Energy()` | 回合开始显示 `3/3` |
| 英雄护盾 | `Combatant::block_`、`GainBlock` | 打防御牌后数值增加，下回合开始清零 |
| 英雄死亡判定 | `Combatant::IsAlive`、`Battle` | 敌人攻击后生命归零 → 失败覆盖层 |
| 敌人基础/当前生命 | `Combatant`；`JawWorm` 构造 | 血条随攻击下降 |
| 敌人基础攻击力 | `JawWorm::attack_damage_` | 意图显示「攻击 6」 |
| 敌人行动 | `JawWorm::ExecuteIntent` | 结束回合后英雄掉血 |
| 敌人死亡判定 | `Battle::TryPlayCard` | 生命归零立即胜利 |
| 初始化牌组 | `Battle` 构造 + `Deck::Reset` | 抽牌堆显示初始张数 |
| 抽牌堆/手牌/弃牌堆 | `Deck` 三个私有容器 | 界面显示三堆数量 |
| 抽取卡牌 | `Deck::Draw` | 回合开始抽 5 张 |
| 使用卡牌 | `Battle::TryPlayCard` → `Card::Play` | 点击手牌生效 |
| 卡牌费用 | `Card::Cost`、`Hero::SpendEnergy` | 费用角标、能量扣减 |
| 使用后进弃牌堆 | `Deck::PlayCard` | 弃牌堆数量 +1 |
| 攻击牌固定伤害 | `AttackCard::Play` | 敌人掉 6 点（无护盾时） |
| 防御牌加护盾 | `DefendCard::Play` | 英雄护盾 +5 |
| 最小战斗流程 1–10 | `Battle::Start` / `TryPlayCard` / `EndPlayerTurn` | 连续点击、观察日志与血条 |

---

## 9. 与后续阶段的衔接（不在 2.1 实现，但结构上要能扩展）

- 更多敌人：新增 `Enemy` 子类，`Battle` 不改。
- 更多卡牌效果：新增 `Card` 子类；中毒、消耗、多段伤害通过新的类或 `Card` 状态字段实现。
- 遗物：新增 `Relic` 抽象类与 `Battle` 中的触发点（战斗开始、出牌、回合结束）。
- 联机：`Battle` 只接受「出牌请求」「结束回合」两类操作，未来可直接由网络消息驱动，界面无需改动。

本文所有类名、函数名以上述签名为准；实现时若要调整签名，先更新本文档，保证文档与代码一致。

---

## 10. 实现与本文档的差异（以代码为准）

| 文档写法 | 实际实现 | 原因 |
| --- | --- | --- |
| 访问器 `MaxHp()`、`Hp()`、`Block()` | `max_hp()`、`hp()`、`block()` | Google 风格允许简单访问器用 `snake_case` |
| `Combatant::DisplayName()` 纯虚 | `name()` 非虚，基类保存名称；抽象性来自纯虚 `OnTurnStart()` | 英雄与敌人各写一个返回名称的虚函数没有意义 |
| `TakeDamage` 返回「实际扣除的生命」 | 返回 `DamageResult{blocked, hp_lost}` | 日志需要同时显示护盾吸收量与生命损失 |
| `Card::CanPlay(const Battle&)` | 未实现 | 2.1 没有额外出牌条件（YAGNI），费用与回合校验在 `Battle` 中完成 |
| `Enemy::ChooseNextIntent()` 无参数；`TakeTurn(Hero&)` | `ChooseNextIntent(const Hero&)`；`TakeTurn(Hero&, BattleLog&)` | 子类选择意图时可以读取英雄状态；敌人行动需要写日志 |
| `Battle` 调 `enemy.OnTurnStart()` 再 `TakeTurn` | `TakeTurn` 内部先调 `OnTurnStart()` | 模板方法固定「清护盾 → 执行意图」顺序 |
| 敌人 `JawWorm` | `Slime`（史莱姆，44 生命，攻击 6） | 使用原创名称 |
| 初始牌组 | 5×打击(1 费 6 伤害) + 4×防御(1 费 5 护盾) + 1×重击(2 费 14 伤害) | 重击用于演示费用差异 |
| 可选的 `PlayCard` 返回 `bool` 之外的信息 | `Deck::PlayCard` 只返回 `bool`，拒绝原因由 `Battle::TryPlayCard` 返回 `PlayResult` | 校验顺序（回合、下标、能量）属于战斗流程，不属于牌堆 |
| `Battle` 工厂 | 自由函数 `CreateStarterBattle(seed)`，定义在 `battle.cc` | 界面与测试共用同一套初始配置 |
| C++ 标准 | C++17 | cocos2d-x 3.17 头文件在 C++20 下无法编译 |

测试：`./scripts/run_tests.sh`，15 个用例、70 个断言，覆盖本文第 7 节列出的全部场景，另含非法下标/错误回合、护盾保护、日志顺序、同种子洗牌一致。
