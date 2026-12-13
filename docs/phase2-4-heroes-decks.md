# 第二阶段代码说明（2.4）：五名英雄与扩展卡组

> 版本说明：本文是 2.4 的历史代码说明。2.7 已把五名英雄与旧卡池替换为四名英雄、19 张卡牌和新状态系统；当前规则见 `docs/phase2-7-cards-heroes.md`，代码文件仍在，但英雄数量、卡牌数值与部分接口已变化。
>
> 本文说明 2.4 小阶段的代码：谁是一个对象、对象内部封装什么数据与函数、函数用什么算法、类之间如何继承与多态协作。
> 2.1–2.3 已经建立了战斗轮次、多关卡流程与沙盒；本文只写 2.4 新增或改动的部分，以及它们与旧代码的衔接。战斗、地图、敌人图鉴的原有约定见 `docs/phase2-1-code-requirements.md`。
> 2.4 的目标：英雄栏位不再是五个相同的战士；五名英雄各有自己的生命、能量、定位和 10 张初始卡组；卡组真正由所选英雄决定并进入战斗。
> 2.6 后续扩展：力量、敏捷、虚弱、脆弱、再生、荆棘、一次性防御与全体攻击已接入战斗；文中“仍未建模”的描述是 2.4 当时的状态，最新规则见 `README.md` 与 `docs/glossary-and-mechanics.md`。
> 不涉及遗物、卡组构筑上限、联机。

---

## 1. 分层与总体思路

2.4 在原有分层上新增一个纯数据层 `gallery/`，并让 `run/` 成为「英雄模板 → 卡组编号 → 卡牌数据 → 战斗对象」的唯一装配者：

```
+---------------------------  表现层（依赖 cocos2d-x）  ---------------------------+
|  scenes/character_select_scene  选英雄：名称、生命、能量、定位、初始卡组         |
|  scenes/game_scene              战斗：能量、易伤、中毒、意图                      |
+----------------------------------+-----------------------------------------------+
                                   |  读取 Run / Battle 的只读状态
+----------------------------------v-----------------------------------------------+
|  run/hero_roster       （2.4）HeroTemplate：五名英雄的属性与 deck_id             |
|  run/run               （2.4 改）DeckRecipeForSlot：按英雄取预设卡组并造牌       |
|  gallery/card_catalog  （2.4 改）卡牌名称、展示文本与战斗数值                    |
|  gallery/deck_library  （2.4 用）五套预设卡组（id 1–5，各 10 张）                |
|  combat/card           （2.4 改）Card → AttackCard / DefendCard / EffectCard      |
|  combat/combatant      （2.4 改）生命、护盾、易伤、中毒                          |
|  combat/deck           （2.4 改）抽牌、出牌、随机弃牌                            |
|  combat/battle         （2.4 改）回合状态机中的状态结算                          |
+----------------------------------------------------------------------------------+
```

硬性约束在 2.4 继续有效：

1. `Classes/combat/`、`Classes/run/`、`Classes/sandbox/`、`Classes/gallery/` **不允许** `#include "cocos2d.h"`，也不使用 `cocos2d::` 任何符号。英雄与卡组可以在没有图形环境时单独测试。
2. 表现层只读数据、只转发操作；不计算伤害、不改能量、不改状态层数。
3. 所有随机行为（洗牌、随机弃牌）共用 `Deck` 里那个以构造参数 `seed` 初始化的 `std::mt19937`，同一种子结果一致。
4. 伤害只能通过 `Combatant::TakeDamage` 结算，状态层数只能通过 `AddVulnerable` / `AddPoison` / `TickPoison` / `TickVulnerable` 修改；不允许绕过这些函数直接改生命或层数。

装配链只有一条：

```
HeroForSlot(slot)
  → HeroTemplate{name, role, max_hp, base_energy, deck_id}
  → PresetDecks() 里 id == deck_id 的那套 10 个卡牌 id
  → CardCatalog::Find(id) + ToCardSpec(entry)
  → MakeCard(spec)
  → Deck（由 Run 持有）
  → Battle（借用 Hero 与 Deck）
```

---

## 2. 对象清单：每个类封装什么

### 2.1 `HeroTemplate`——英雄模板（`run/hero_roster.h/.cc`，2.4 改写）

`HeroTemplate` 是纯数据，描述「这个栏位是谁」，不持有任何战斗对象。它不直接存卡牌，只存 `deck_id`，因此英雄属性与卡牌数据可以各自维护。

```cpp
inline constexpr int kHeroSlotCount = 5;

struct HeroTemplate {
  std::string name;
  std::string role;       // 一行定位，显示在选择页
  int max_hp = 30;
  int base_energy = 3;
  int deck_id = 1;        // 对应 gallery::PresetDecks() 的 id
};

HeroTemplate HeroForSlot(int slot);   // 0 基；越界返回 0 号英雄
```

`HeroForSlot` 的算法就是一个 `switch`，从 0 到 4 返回五名英雄，`default` 返回 0 号「铁卫」。越界和负数都走 `default`，调用方不需要先做范围检查。

| 栏位 | 英雄 | 生命 | 能量 | 定位 | deck_id |
| --- | --- | --- | --- | --- | --- |
| 0 | 铁卫 | 80 | 3 | 力量 / 卖血 / 单段高伤 | 1 |
| 1 | 守誓者 | 90 | 3 | 护盾 / 荆棘 / 续航 | 2 |
| 2 | 游侠 | 70 | 3 | 多段 / 抽牌 / 节奏 | 3 |
| 3 | 咒术师 | 65 | 3 | 易伤 / 减益 / 爆发 | 4 |
| 4 | 影刃 | 60 | 3 | 中毒 / 弃牌 / 持续伤害 | 5 |

设计取舍：

- 生命与能量是「英雄模板」的字段，不是卡牌的字段；`Run` 构造时把它们交给 `Hero`。
- `role` 只用于显示，战斗逻辑不读取它。想改文案不必动数值。
- `deck_id` 把「是谁」和「带什么牌」解耦：以后换一套初始卡组，只改 `PresetDecks()` 的那一条，英雄代码不变。

### 2.2 `CardSpec` 与 `EffectCard`——数据驱动的卡牌（`combat/card.h/.cc`，2.4 扩展）

2.4 的初始卡组需要的效果不止「固定伤害」和「固定护盾」：多段、攻击兼格挡、易伤、中毒、抽牌、随机弃牌。为每一种组合写一个 `Card` 子类会产生大量只差几个常量的类，因此新增一个通用具体类 `EffectCard`，由 `CardSpec` 的数值决定行为。

```cpp
struct CardSpec {
  CardKind kind = CardKind::kAttack;
  std::string name;
  int cost = 1;
  int damage = 0;      // 每段伤害
  int hits = 1;        // 段数，至少 1
  int block = 0;       // 给英雄的护盾
  int vulnerable = 0;  // 给目标的易伤层数
  int poison = 0;      // 给目标的中毒层数
  int draw = 0;        // 结算后抽牌
  int discard = 0;     // 结算后随机弃牌
  CardCondition condition = CardCondition::kNone;  // 条件
  int bonus_damage = 0;  // 条件满足时的额外伤害（只加在第一段）
  int bonus_block = 0;   // 条件满足时的额外护盾
  int bonus_draw = 0;    // 条件满足时的额外抽牌
};

std::unique_ptr<Card> MakeCard(const CardSpec& spec);
```

`MakeCard` 的判定顺序（保证旧卡仍然是原来的具体类型）：

1. `hits = max(1, spec.hits)`。
2. 若 `kind == kAttack`、`hits == 1`、`block/vulnerable/poison/draw/discard` 全为 0，且没有条件与奖励字段，返回 `AttackCard`。
3. 否则若 `kind == kSkill`、`damage == 0`、`hits == 1`、其余附加效果全为 0，且没有条件与奖励字段，返回 `DefendCard`。
4. 其余情况返回 `EffectCard`。`MakeCard` 永远返回非空指针。

`EffectCard` 的构造参数与 `CardSpec` 一一对应；构造函数把所有数值截断为非负，`hits` 至少为 1，并根据 `kind` 固定目标归属：攻击牌指向敌人，技能牌指向英雄。

```cpp
class EffectCard final : public Card {
 public:
  EffectCard(std::string name, int cost, CardKind kind, int damage, int hits,
             int block, int vulnerable, int poison, int draw, int discard,
             CardCondition condition = CardCondition::kNone,
             int bonus_damage = 0, int bonus_block = 0, int bonus_draw = 0);

  void Play(Hero& hero, Combatant& target, Deck& deck, BattleLog& log,
            const CardPlayContext& context) const override;
  std::string Description() const override;

 private:
  int damage_;
  int hits_;
  int block_;
  int vulnerable_;
  int poison_;
  int draw_;
  int discard_;
  CardCondition condition_;
  int bonus_damage_;
  int bonus_block_;
  int bonus_draw_;
};
```

`Play` 的算法顺序（与卡面文字的先后一致）：

0. **条件**：先按 `condition_` 判断本次是否满足条件；满足时把对应的 `bonus_*` 加到本次结算中，不满足则全部按 0。
1. **伤害**：若 `damage_` 或条件奖励大于 0 且目标还活着，循环最多 `hits_` 次；第一段带条件奖励，之后每段用基础伤害，逐段调用 `target.TakeDamage(...)`，累计 `damage / blocked / hp_lost`；目标中途死亡就提前停止。日志写总伤害、实际段数（多段时）、护盾吸收与损失生命。
2. **护盾**：若 `block_ + 条件奖励 > 0`，`hero.GainBlock(...)`，写日志。
3. **易伤**：若 `vulnerable_ > 0` 且目标还活着，`target.AddVulnerable(vulnerable_)`，写当前层数。目标已被这段伤害打死就不再施加。
4. **中毒**：同上，调用 `AddPoison`。
5. **抽牌**：若 `draw_ + 条件奖励 > 0`，`deck.Draw(...)`，日志写实际抽到的张数（抽牌堆与弃牌堆都空时可能是 0）。
6. **随机弃牌**：若 `discard_ > 0`，`deck.DiscardRandom(discard_)`，日志写被弃掉的牌名；手牌不够时只弃现有的。

注意 `Deck::PlayCard` 会先把打出的牌从手牌移走，再调用 `Play`，所以第 5、6 步看到的都是「打出这张牌之后」的手牌；这张牌本身不会被自己的随机弃牌选中。

`Description()` 按同样的顺序拼一句话，例如「造成 2 点伤害，2 次；抽 1 张牌」。它只读数值，不改状态，供卡面与预览使用。

为什么保留 `AttackCard` / `DefendCard`：它们是 2.1 就有的最小演示，代码路径最简单，测试也直接构造它们；`MakeCard` 只在确实需要额外效果时才升级到 `EffectCard`。

`Card::Play` 的签名在 2.4 多了 `Deck&`，后续条件效果又加了 `CardPlayContext&`：

```cpp
virtual void Play(Hero& hero, Combatant& target, Deck& deck,
                  BattleLog& log,
                  const CardPlayContext& context) const = 0;
```

`Deck&` 让抽牌 / 弃牌的牌能操作牌堆，而牌堆不属于 `Hero`，也不应该让卡牌持有 `Battle`。`CardPlayContext` 记录本回合此前成功打出的攻击牌与技能牌数量：`Battle` 在每个玩家回合开始时清零，出牌成功后累加；当前牌在条件判断时尚未计入，所以不会满足自己的「已打出过」条件。`kHandHasSkill` 直接检查 `Deck::hand()`，此时当前牌已经被移出手牌。

### 2.3 `Combatant` 的状态——易伤与中毒（`combat/combatant.h/.cc`，2.4 扩展）

状态放在 `Combatant` 而不是某张牌或 `Battle` 里：英雄和敌人共用同一套伤害规则，谁被施加状态就记在谁身上。

```cpp
struct DamageResult {
  int damage = 0;   // 易伤加成之后、护盾吸收之前的伤害
  int blocked = 0;  // 被护盾吸收的量
  int hp_lost = 0;  // 实际扣掉的生命值
};

class Combatant {
 public:
  int vulnerable() const;
  int poison() const;

  DamageResult TakeDamage(int amount);
  void AddVulnerable(int turns);   // 层数相加，负数按 0
  void AddPoison(int stacks);      // 层数相加，负数按 0
  int TickPoison();                // 返回实际损失的生命
  void TickVulnerable();           // 有层数就减 1
  void ClearStatuses();            // 战斗结束时清空

 private:
  int vulnerable_ = 0;
  int poison_ = 0;
};
```

`TakeDamage` 的完整算法：

1. `damage = max(0, amount)`。
2. 若 `vulnerable_ > 0`，`damage = damage * 3 / 2`。整数除法向下取整，所以 5 → 7、6 → 9、7 → 10。
3. `blocked = min(block_, damage)`；`block_ -= blocked`；`damage -= blocked`。
4. `hp_lost = min(hp_, damage)`；`hp_ -= hp_lost`。
5. 返回 `{damage, blocked, hp_lost}`。

顺序不能交换：易伤必须先把「即将受到的伤害」放大，护盾再按放大后的数值吸收；否则先扣护盾再乘倍率会少算伤害。

`TickPoison` 的算法：

1. `poison_ <= 0` 时返回 0。
2. `lost = min(poison_, hp_)`；`hp_ -= lost`；`--poison_`。
3. 返回 `lost`。

中毒是直接扣生命，**不经过护盾**，也不调用 `TakeDamage`，所以不会触发易伤倍率。生命最低为 0；层数即使溢出也只掉当前生命那么多。

`TickVulnerable`：`vulnerable_ > 0` 时减 1，否则不变。

`ClearStatuses`：把 `vulnerable_` 与 `poison_` 置 0。`Run::Settle` 在每场战斗结束后调用它，保证状态不跨关卡。

状态的计时点：

| 状态 | 施加者 | 结算 / 衰减时机 |
| --- | --- | --- |
| 易伤 | 卡牌（`EffectCard`） | 拥有者行动阶段结束时：敌人在 `Enemy::TakeTurn` 执行完意图后；英雄在 `Battle::EndPlayerTurn` 的敌人行动之后（本轮结束） |
| 中毒 | 卡牌（`EffectCard`） | 拥有者自己的回合开始时：英雄在 `Battle::BeginPlayerTurn` 抽牌前；敌人在 `Enemy::TakeTurn` 清护盾前 |

由此得到两条可验证的规则：

- 易伤在「被打」时生效，在拥有者行动阶段结束后才减层：玩家的易伤覆盖整轮敌人攻击；敌人的易伤覆盖本回合剩余的攻击。
- 中毒在「自己回合开始」时掉血，先于护盾清空，也先于敌人行动；毒死敌人会让它这一回合无法行动，毒死英雄则直接失败。

当前没有任何敌人会施加状态；这两条计时规则是为后续敌人准备的，卡牌侧已经实际使用。

### 2.4 `Deck`——随机弃牌（`combat/deck.h/.cc`，2.4 扩展）

```cpp
std::vector<std::string> DiscardRandom(int count);
```

算法：

1. 循环，直到弃够 `count` 张或手牌为空。
2. 用 `std::uniform_int_distribution<std::size_t>(0, hand_.size() - 1)` 和 `rng_` 选一个下标。
3. 先复制该牌的 `name()` 到返回值，再把 `unique_ptr` `std::move` 进弃牌堆，最后从手牌 `erase`。
4. 返回按弃牌顺序排列的牌名；手牌不足时返回实际弃掉的张数。

使用 `rng_` 而不是 `rand()`，与洗牌共用同一个种子序列：同一种子下，抽牌顺序和随机弃牌结果都可复现。每张牌仍然只存在于抽牌堆 / 手牌 / 弃牌堆之一。

`PlayCard` 的顺序也在 2.4 明确为：

1. 校验下标与能量；
2. 把牌从手牌移出（`std::move` + `erase`）；
3. 扣能量；
4. `card->Play(hero, target, *this, log)`；
5. 把这张牌移入弃牌堆。

先移出手牌，保证卡牌结算时看到的手牌不含自己，抽牌与随机弃牌不会出现「把自己抽回来 / 弃掉自己」的中间状态。

### 2.5 `CardCatalog` 与 `PresetDecks`——图鉴与预设卡组（`gallery/`，2.4 扩展）

`CardEntry` 在展示字段之外增加战斗数值，`ToCardSpec` 原样复制这些字段：

```cpp
struct CardEntry {
  std::string id;
  combat::CardKind kind = combat::CardKind::kAttack;
  std::string name;
  int cost = 1;
  std::string description;
  std::string detail;
  int damage = 0;
  int hits = 1;
  int block = 0;
  int vulnerable = 0;
  int poison = 0;
  int draw = 0;
  int discard = 0;
  combat::CardCondition condition = combat::CardCondition::kNone;
  int bonus_damage = 0;
  int bonus_block = 0;
  int bonus_draw = 0;
};

combat::CardSpec ToCardSpec(const CardEntry& entry);
```

五套预设卡组集中在 `PresetDecks()`，`id` 1–5 与英雄栏位一一对应，每套恰好 10 个卡牌 id（一张牌一份拷贝）：

| deck_id | 名称 | 10 张构成 |
| --- | --- | --- |
| 1 | 铁卫 | 打击 ×5、防御 ×4、重击 ×1 |
| 2 | 守誓者 | 打击 ×4、防御 ×5、盾击 ×1 |
| 3 | 游侠 | 打击 ×5、防御 ×4、双射 ×1 |
| 4 | 咒术师 | 打击 ×4、防御 ×4、火花 ×2 |
| 5 | 影刃 | 打击 ×5、防御 ×3、毒刃 ×1、疾走 ×1 |

初始卡组会实际进入战斗的 8 种牌，其数值与效果如下：

| id | 名称 | 费用 | 伤害 | 段数 | 护盾 | 易伤 | 中毒 | 抽牌 | 弃牌 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `strike` | 打击 | 1 | 6 | 1 | 0 | 0 | 0 | 0 | 0 |
| `defend` | 防御 | 1 | 0 | 1 | 5 | 0 | 0 | 0 | 0 |
| `heavy_blade` | 重击 | 2 | 8 | 1 | 0 | 2 | 0 | 0 | 0 |
| `shield_bash` | 盾击 | 1 | 4 | 1 | 4 | 0 | 0 | 0 | 0 |
| `twin_shot` | 双射 | 1 | 2 | 2 | 0 | 0 | 0 | 1 | 0 |
| `spark` | 火花 | 1 | 4 | 1 | 0 | 1 | 0 | 0 | 0 |
| `poisoned_blade` | 毒刃 | 1 | 3 | 1 | 0 | 0 | 2 | 0 | 0 |
| `quick_step` | 疾走 | 0 | 0 | 1 | 0 | 0 | 0 | 1 | 1 |

图鉴里另外 13 张牌保留展示文本和基础数值，但不在五套初始卡组中，2.4 的战斗暂时不会出现。2.4 时已用 `CardCondition` 与 `bonus_damage / bonus_block / bonus_draw` 接入盾墙、誓约斩、连击、奥术冲击的条件追加；2.6 又用 `TargetScope` 与 `turn_thorns / damage_reduction / evasion / weak_retaliation` 补齐了劈砍、荆棘甲、守护姿态、闪避、冰盾的全体与触发效果，21 张图鉴牌现在都能按描述结算。

### 2.6 `Run`——按英雄构建初始卡组（`run/run.h/.cc`，2.4 改造）

2.4 删除了写死的 `DefaultDeckRecipe()`，改为：

```cpp
std::vector<combat::CardSpec> DeckRecipeForSlot(int hero_slot);
```

算法：

1. `HeroForSlot(hero_slot)` 取得英雄模板。
2. 遍历 `gallery::PresetDecks()`，找到 `deck.id == hero.deck_id` 的那一套。
3. 对其中每个卡牌 id，在 `CardCatalog::Default()` 里 `Find`；找到就 `ToCardSpec` 追加，找不到就跳过。
4. 若结果非空，返回它。
5. 若预设缺失（理论上不会），返回兜底卡组：5 张打击（1 费 6 伤害）、4 张防御（1 费 5 护盾）、1 张重击（2 费 8 伤害 + 2 易伤）。

`Run` 的构造函数用这个配方造牌：

```cpp
Run::Run(std::uint32_t seed, int hero_slot, sandbox::MapDef map)
    : hero_slot_(hero_slot),
      hero_(HeroForSlot(hero_slot).name, HeroForSlot(hero_slot).max_hp,
            HeroForSlot(hero_slot).base_energy),
      deck_(BuildStarterCards(hero_slot), seed),
      map_(std::move(map)) { ... }
```

`BuildStarterCards` 对每个 `CardSpec` 调用 `combat::MakeCard`，把非空结果 `std::move` 进 `std::vector<std::unique_ptr<Card>>`，再交给 `Deck`。

职责边界不变：

- `Run` 拥有英雄与卡组，它们跨关卡保留；`Battle` 只借用 `Hero&` 与 `Deck&`。
- 每场战斗 `Battle::Start` 调 `Deck::Reset()`：三堆全部收回抽牌堆并重新洗牌，所以 10 张牌的总数始终不变。
- `Run::Settle` 保留英雄当前生命，清空护盾、能量回满、清空状态；生命不回满，卡组不删牌。

### 2.7 `Battle`——状态进入回合流程（`combat/battle.cc`，2.4 改动）

`Battle` 的结构与接口不变，只在两个回合边界插入状态结算：

```cpp
void Battle::BeginPlayerTurn() {
  phase_ = BattlePhase::kPlayerTurn;
  ++turn_;
  const int poison_damage = hero_.TickPoison();
  if (poison_damage > 0) {
    log_.Add(...);                  // 记录掉血与剩余层数
    if (!hero_.IsAlive()) {         // 毒死英雄：直接失败，不抽牌
      phase_ = BattlePhase::kDefeat;
      last_message_ = "战斗失败……";
      Notify();
      return;
    }
  }
  hero_.OnTurnStart();              // 清护盾 + 回满能量
  const int drawn = deck_.Draw(kCardsPerTurn);
  ...
}

void Battle::EndPlayerTurn() {
  if (phase_ != BattlePhase::kPlayerTurn) return;
  deck_.DiscardHand();
  phase_ = BattlePhase::kEnemyTurn;
  ...                               // 敌人依次行动
  if (enemies_.empty()) { ... return; }
  hero_.TickVulnerable();           // 本轮结束：英雄的易伤减 1 层
  for (auto& enemy : enemies_) enemy->ChooseNextIntent(hero_);
  BeginPlayerTurn();
}
```

`Enemy::TakeTurn` 的顺序（2.4 在开头加入中毒）：

1. `TickPoison()`；掉血则写日志；毒死则写「被毒倒」并直接返回，不执行意图。
2. `OnTurnStart()` 清空自己的护盾。
3. `ExecuteIntent(hero, log)`。
4. `TickVulnerable()`。

`Battle::EndPlayerTurn` 在敌人行动后检查：

- 英雄死亡 → 立即失败，后面的敌人不再行动；
- 敌人被毒死 → 立即从 `enemies_` 移除、计入 `enemies_defeated_`，不执行意图；
- 所有敌人为空 → 立即胜利，不需要等到英雄回合。

这些分支与 2.2 的「死亡立即移除、胜利立即结束」一致，只是多了中毒这个可以在敌人回合内造成死亡来源。

---

## 3. 回合状态机与算法顺序（2.4 相关部分）

```
选择英雄（slot）
  → Run(seed, slot, map)
      hero_ = HeroForSlot(slot) 的生命/能量
      deck_ = DeckRecipeForSlot(slot) → MakeCard
  → EnterLevel(id) → Battle(hero_, deck_, enemies)
  → Battle::Start()
      deck_.Reset()                     全部 10 张洗回抽牌堆
      enemy->ChooseNextIntent(hero_)
      BeginPlayerTurn()
```

一个英雄回合：

```
BeginPlayerTurn
  1. turn += 1
  2. 英雄中毒结算（无视护盾；死亡 → 失败）
  3. 英雄 OnTurnStart：清空护盾、能量回满
  4. 抽 5 张（抽牌堆空则弃牌堆洗回；手牌上限 10）
出牌（可多次）
  校验回合 / 下标 / 目标侧 / 敌人下标 / 能量
  → Deck::PlayCard：移出手牌 → 扣能量 → Card::Play → 进弃牌堆
  → 移除死亡敌人；敌人全空 → 胜利
EndPlayerTurn
  1. 弃掉整手牌
  2. 敌人按顺序 TakeTurn：
       中毒结算（死亡 → 移除，可能直接胜利）
       → 清空自己的护盾
       → 执行意图
       → 易伤减 1 层
  3. 英雄死亡 → 失败；敌人全空 → 胜利
  4. 英雄易伤减 1 层（本轮结束）
  5. 敌人重新选择意图
  6. 回到 BeginPlayerTurn
```

这个顺序直接决定了三条用户体验：

- 玩家在敌人身上留下的易伤，至少能覆盖本回合剩余的攻击；敌人行动完才减层。
- 中毒在敌人行动前结算，所以「毒死」能阻止该敌人本回合的攻击；多敌人时只移除被毒死的那个，后面的敌人继续行动。
- 敌人给英雄留下的易伤覆盖整轮敌人攻击，敌人全部行动完才减层。

---

## 4. 继承与多态：2.4 的增量

| 基类 | 具体类 | 2.4 的变化 | 多态点 |
| --- | --- | --- | --- |
| `Combatant` | `Hero`、`Enemy`（→ `Slime` / `Shellback` / `Brute`） | 易伤、中毒与 `DamageResult::damage` 上移到基类 | `TakeDamage`、`OnTurnStart` |
| `Card` | `AttackCard`、`DefendCard`、`EffectCard` | 新增通用效果牌；`Play` 增加 `Deck&` 与 `CardPlayContext&` 参数 | `Play`、`Description` |
| `Enemy` | `Slime`、`Shellback`、`Brute` | 无结构变化；`TakeTurn` 增加中毒与易伤计时 | `ChooseIntent`、`ExecuteIntent` |
| `MapDef` / `MapLibrary` / `EnemyCatalog` | — | 无变化 | — |

设计意图：

1. **状态属于战斗单位，不属于卡牌。** 卡牌只调用 `AddVulnerable` / `AddPoison`；层数存在被施加者身上，所以英雄和敌人自动共享同一套结算。新增一种状态时，先扩展 `Combatant`，再让卡牌调用它，而不是在每张牌里各写一份。
2. **效果牌是组合，不是继承树。** 6 种正交效果（伤害段数、护盾、易伤、中毒、抽牌、弃牌）用数值组合，避免为「重击」「盾击」「双射」「火花」「毒刃」「疾走」各写一个类。`EffectCard` 仍然是 `Card` 的子类，`Deck` 仍然只通过基类指针调用 `Play`，运行时多态没有改变。
3. **目标解析仍由 `Battle` 负责。** 卡牌不知道场上有几个敌人，只拿到 `Battle` 解析好的 `Combatant&`；`EffectCard` 也不判断目标侧，`target()` 在构造时已经固定。界面只读 `target()` 决定高亮哪一侧。
4. **`AttackCard` / `DefendCard` 保留。** 它们让 2.1 的测试与最小示例继续成立，也让「普通攻击/普通防御」不必经过效果牌的多个分支。

新增卡牌的判定规则：如果一张牌能用现有数值字段表达，只加图鉴数据；条件追加已由 `CardCondition` 与 `bonus_*` 字段支持；全体攻击用 `TargetScope::kAllEnemies`，反伤、减伤、闪避与弱化反调用 `turn_thorns / damage_reduction / evasion / weak_retaliation` 表达（2.6 已实现）；只有出现无法用这些字段组合的新机制时，才扩展 `CardSpec` / `EffectCard` 或新增 `Card` 子类，不在表现层写分支。

---

## 5. 表现层改造

### 5.1 `CharacterSelectScene`——选英雄页（`scenes/character_select_scene.cc`）

页面仍然是一行五个栏位，但每个栏位显示四行信息：

- `栏位 N`（小字，y = 560）；
- 英雄名称按钮（210 × 110，中心 y = 460），点击后记录栏位并进入选地图；
- `生命 X  能量 Y`（y = 385）；
- 定位（y = 337，金色，最多 200 宽，自动换行）；
- `卡组：<名称>（10 张）`（y = 292，灰色）。

卡组名称与张数来自 `gallery::PresetDecks()`：

```cpp
std::string DeckLabel(int deck_id) {
  for (const gallery::DeckEntry& deck : gallery::PresetDecks()) {
    if (deck.id == deck_id) {
      return "卡组：" + deck.name + "（" +
             std::to_string(deck.card_ids.size()) + " 张）";
    }
  }
  return "";
}
```

页面只读 `HeroForSlot` 与 `PresetDecks`，不构造 `Run`，也不改任何战斗数据。

### 5.2 `GameScene`——战斗界面的状态显示（`scenes/game_scene.cc`）

新增一个只读的文本辅助函数：

```cpp
std::string StatusText(const combat::Combatant& unit) {
  std::string text;
  if (unit.vulnerable() > 0) {
    text += "易伤 " + std::to_string(unit.vulnerable());
  }
  if (unit.poison() > 0) {
    if (!text.empty()) text += "    ";
    text += "中毒 " + std::to_string(unit.poison());
  }
  return text;
}
```

- 英雄状态行：`能量 X/Y`，有状态时追加 `    易伤 A    中毒 B`；标签最大宽度 320，必要时换行，避免压到右侧敌人面板。
- 敌人意图标签：第一行 `意图：攻击 N` / `意图：防御 N`，有状态时第二行 `易伤 A    中毒 B`；字号 22，最大宽度等于敌人面板宽度 266。
- 战斗结束后意图不再显示，状态行也随之清空。

界面仍然不判断卡牌效果，不计算伤害，只在每次 `Battle` 通知后整体重画。

---

## 6. 验收清单

### 6.1 英雄与选择

- [ ] 五个栏位的名称、生命、定位互不相同：铁卫 80、守誓者 90、游侠 70、咒术师 65、影刃 60；能量都是 3。
- [ ] 选英雄页显示名称、生命、能量、定位与卡组名称；点击任一栏位都能进入选地图。
- [ ] 进入战斗后，英雄名称、最大生命与能量上限与所选栏位一致。
- [ ] 英雄生命跨关卡保留；护盾、能量、易伤、中毒不跨关卡。

### 6.2 卡组

- [ ] 每个栏位的初始卡组都是 10 张，构成与 2.5 的表一致。
- [ ] 卡组由 `HeroTemplate.deck_id` 找到 `PresetDecks()`，再经 `CardCatalog` 与 `MakeCard` 构建，没有第二份写死的配方。
- [ ] 每场战斗开始时 10 张牌全部收回抽牌堆并重新洗牌；抽牌堆 + 手牌 + 弃牌堆始终等于 10。
- [ ] 同一 `seed`、同一英雄、同一地图的抽牌顺序一致。

### 6.3 卡牌效果

- [ ] 重击：2 费，造成 8 伤害并施加 2 层易伤。
- [ ] 盾击：1 费，造成 4 伤害并获得 4 护盾。
- [ ] 双射：1 费，造成 2 伤害两次，然后抽 1 张。
- [ ] 火花：1 费，造成 4 伤害并施加 1 层易伤。
- [ ] 毒刃：1 费，造成 3 伤害并施加 2 层中毒。
- [ ] 疾走：0 费，抽 1 张，然后随机弃 1 张；能量不变。
- [ ] 能量不足、目标侧不符、敌人下标无效时，出牌被拒绝，手牌/能量/牌堆/状态都不变。

### 6.4 状态

- [ ] 易伤在拥有者行动阶段结束时减 1 层：敌人行动完减层，英雄在敌人全部行动后减层；敌人施加给英雄的易伤能提高该轮敌人攻击的伤害。
- [ ] 易伤使受到的伤害变为 `floor(伤害 × 1.5)`，先乘倍率再扣护盾；多段攻击的每一段都吃当前倍率。
- [ ] 中毒在拥有者自己的回合开始时按层数掉血，无视护盾，随后层数减 1。
- [ ] 中毒可以杀死敌人：该敌人立即移除、不执行意图、计入击败数；全部敌人被毒死时立即胜利。
- [ ] 中毒可以杀死英雄：`BeginPlayerTurn` 直接失败，不抽牌、不回能量。
- [ ] 战斗界面显示双方的易伤/中毒层数；战斗结束后英雄状态清零。

### 6.5 回归与代码标准

- [ ] 2.1–2.3 的验收项仍然成立：护盾先吸收、护盾在自身回合开始清空、能量每回合回满、死亡立即移除、地图规则与沙盒存取不变。
- [ ] `combat/`、`run/`、`sandbox/`、`gallery/` 不包含 cocos2d 头文件，不引用 `cocos2d::`。
- [ ] 新增代码遵循 Google C++ Style（C++17、`sts` 命名空间、成员尾下划线、`static_cast`、`const`）。
- [ ] 洗牌与随机弃牌使用同一个带种子的 `std::mt19937`，没有 `rand() % n`。

### 6.6 已知边界（2.4 不做）

- 自定义卡组（`DeckLibrary`）还没有接入 `Run`；2.4 只使用五套预设卡组。
- 图鉴里不在初始卡组中的 13 张牌在 2.4 时只有展示与基础数值；2.6 已补齐盾墙、誓约斩、连击、奥术冲击的条件追加，以及劈砍的全体攻击和荆棘甲、守护姿态、闪避、冰盾的触发效果。
- 没有遗物、卡牌升级、商店、事件奖励；没有敌人主动施加易伤或中毒。
- 英雄栏位固定五个，没有解锁或存档。

---

## 7. 改动文件

| 文件 | 改动 |
| --- | --- |
| `Classes/run/hero_roster.h/.cc` | `HeroTemplate` 增加 `role`、`deck_id`；五名英雄 |
| `Classes/gallery/deck_library.h/.cc` | 五套预设卡组（2.4 起被战斗使用） |
| `Classes/gallery/card_catalog.h/.cc` | `CardEntry` 增加战斗数值；`ToCardSpec` |
| `Classes/combat/card.h/.cc` | `CardSpec` 扩展；`EffectCard`；`Play` 增加 `Deck&` |
| `Classes/combat/combatant.h/.cc` | 易伤、中毒、`DamageResult::damage`、`ClearStatuses` |
| `Classes/combat/deck.h/.cc` | `DiscardRandom`；出牌顺序说明 |
| `Classes/combat/battle.cc` | 英雄中毒/易伤计时；中毒死亡与胜利分支 |
| `Classes/combat/enemy.cc` | 敌人中毒结算先于清护盾与行动 |
| `Classes/run/run.h/.cc` | `DeckRecipeForSlot`；按栏位构建卡组；结算清状态 |
| `Classes/scenes/character_select_scene.h/.cc` | 五名英雄的属性、定位、卡组展示 |
| `Classes/scenes/game_scene.cc` | 英雄与敌人的状态显示 |
| `README.md` | 2.4 进度说明 |
| `tests/combat_test.cc` | 英雄、卡组、效果牌、状态与中毒死亡测试 |
| `docs/phase2-4-heroes-decks.md` | 本文 |
