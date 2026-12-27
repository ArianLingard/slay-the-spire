// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_ENEMY_H_
#define STS_COMBAT_ENEMY_H_

#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "combat/battle_log.h"
#include "combat/combatant.h"
#include "combat/hero.h"

namespace sts::coop { class ViewCodec; }

namespace sts::combat {

inline constexpr int kFireBurnTurns = 2;
inline constexpr int kShellbackCounterBonus = 2;

// The weight class of an enemy. It decides the gold a cleared level pays and
// which levels the enemy may appear in.
enum class EnemyTag { kMinion, kNormal, kElite, kBoss };

// The Chinese label of `tag`: 杂鱼怪, 普通怪, 精英怪 or Boss怪.
std::string TagName(EnemyTag tag);

// Gold paid for one defeated enemy of `tag`: 1, 2, 5 and 20.
int GoldForTag(EnemyTag tag);

// The behaviour template of an enemy. Several kinds can share one template:
// kBat and kSlimeKing attack every turn like kSlime, kShellback guards and
// attacks, kOrc cycles attack, guard and heavy attack, and kSporeling and
// kDragon mix a normal attack with a special one on a cooldown.
enum class EnemyKind {
  kSlime,
  kShellback,
  kBat,
  kSporeling,
  kOrc,
  kSlimeKing,
  kDragon,
};

// A plain description of an enemy, used by level definitions. `value` is the
// normal attack damage. `block` is used by kShellback and kOrc;
// `special_damage` by kOrc (heavy attack), kSporeling and kDragon (special
// attack).
struct EnemySpec {
  EnemyKind kind = EnemyKind::kSlime;
  std::string name;
  int max_hp = 10;
  int value = 5;
  int block = 0;
  int special_damage = 0;
  EnemyTag tag = EnemyTag::kNormal;
  // Extra tags. A flying enemy gains flying layers at the start of every
  // round: each attack against it is halved and uses one layer; when the
  // last layer is used the enemy is stunned and its current intent is
  // interrupted. A special attacker has an attack that shows in its intent
  // and cools down.
  bool flying = false;
  int flying_layers = 1;  // Layers gained each round (1 bat, 3 dragon).
  bool special_attacker = false;
  // What the special attack adds: poison turns on the hero (only when the hit
  // costs hp), stun turns on the hero, or fire (burns rattan armor).
  int special_poison = 0;
  int special_stun = 0;
  bool special_fire = false;
  // Enemies that take its place when it is defeated.
  std::vector<EnemySpec> on_death;
};

// The tag line of `spec`, e.g. "【普通怪】【飞行怪】".
std::string TagLine(const EnemySpec& spec);

enum class IntentKind { kUnknown, kAttack, kDefend };

// What an enemy will do on its next turn, shown to the player in advance.
struct Intent {
  IntentKind kind = IntentKind::kUnknown;
  int value = 0;  // Damage for kAttack, block for kDefend.
  // The name of a special attack ("毒攻", "火攻", "重击"); empty for an
  // ordinary action.
  std::string special;
};

// Abstract enemy. TakeTurn() is a template method: it fixes the order
// (clear own block, then execute the planned intent) and leaves the choice and
// the execution of the intent to subclasses.
class Enemy : public Combatant {
  friend class sts::coop::ViewCodec;

 public:
  // The action that the next TakeTurn() will perform.
  const Intent& intent() const { return intent_; }

  EnemyTag tag() const { return tag_; }
  void set_tag(EnemyTag tag) { tag_ = tag; }
  bool flying() const { return flying_; }
  void set_flying(bool flying) { flying_ = flying; }
  int flying_layers() const { return flying_layers_; }
  int flying_max() const { return flying_max_; }
  void set_flying_max(int layers) { flying_max_ = std::max(0, layers); }
  // Restores the flying layers at the start of each round.
  void RefillFlying() {
    if (flying_ && flying_max_ > 0 && IsAlive()) {
      flying_layers_ = flying_max_;
    }
  }
  // Clears the flying state at once (the hunting net): stuns the enemy and
  // cancels the intent it had planned for this turn. Breaking flying by
  // attacks only stuns and keeps the intent. Returns false when not flying.
  bool BreakFlying();
  // True while the enemy's next action is cancelled: frozen (skips its next
  // action) or knocked down by the hunting net. The UI shows "意图：已取消".
  bool intent_cancelled() const { return freeze() > 0 || flight_interrupted_; }
  // True when the hunting net knocked this enemy down and cancelled its intent.
  bool knocked_down() const { return flight_interrupted_; }
  bool special_attacker() const { return special_attacker_; }
  void set_special_attacker(bool special) { special_attacker_ = special; }
  // The enemies that appear when this one is defeated.
  const std::vector<EnemySpec>& on_death() const { return on_death_; }
  void set_on_death(std::vector<EnemySpec> specs) {
    on_death_ = std::move(specs);
  }

  FlightHit OnIncomingAttack(int* damage) override;

  void SeedRandom(std::uint32_t seed) { rng_.seed(seed); }

  // Plans the next intent from the current state of the fight. Call once at
  // the start of the battle and after each enemy turn.
  void ChooseNextIntent(const Hero& hero);

  // Performs the planned intent against `hero` and logs it.
  void TakeTurn(Hero& hero, BattleLog& log);
  // Same, against every hero of a party: attacks hit each of them.
  void TakeTurn(const std::vector<Hero*>& heroes, BattleLog& log);

  // Enemies clear their block and turn-only effects when their own turn
  // begins.
  void OnTurnStart() override {
    ClearBlock();
    ClearTurnEffects();
    BeginAction();
  }

 protected:
  Enemy(std::string name, int max_hp);

  // Decides the next intent. Subclasses may look at `hero` to adapt, and may
  // roll dice with Chance().
  virtual Intent ChooseIntent(const Hero& hero) = 0;

  // Carries out intent() against every hero in `heroes`, writing the
  // outcome to `log`.
  virtual void ExecuteIntent(const std::vector<Hero*>& heroes,
                             BattleLog& log) = 0;

  // Lets a subclass rewrite the planned intent mid-turn; callers of intent()
  // always see the latest value.
  void SetIntent(Intent intent) { intent_ = intent; }

  // True with the given probability in percent.
  bool Chance(int percent);

 private:
  Intent intent_;
  EnemyTag tag_ = EnemyTag::kNormal;
  bool flying_ = false;
  int flying_max_ = 0;
  int flying_layers_ = 0;
  bool flight_interrupted_ = false;
  bool special_attacker_ = false;
  std::vector<EnemySpec> on_death_;
  std::mt19937 rng_{12345u};
};

// Attacks for a fixed amount every turn.
class Slime final : public Enemy {
 public:
  explicit Slime(int max_hp = 44, int attack_damage = 6,
                 std::string name = "史莱姆");

  int attack_damage() const { return attack_damage_; }

 protected:
  Intent ChooseIntent(const Hero& hero) override;
  void ExecuteIntent(const std::vector<Hero*>& heroes,
                     BattleLog& log) override;

 private:
  int attack_damage_;
};

// 常态先防后攻，规划意图时若生命不超过一半则改为反扑
class Shellback final : public Enemy {
 public:
  Shellback(int max_hp, int block, int attack_damage,
            std::string name = "甲壳虫");

 protected:
  Intent ChooseIntent(const Hero& hero) override;
  void ExecuteIntent(const std::vector<Hero*>& heroes,
                     BattleLog& log) override;

 private:
  int block_;
  int attack_damage_;
  bool attack_next_ = false;
};

// A three-turn cycle: attack, guard, then a heavy attack that stuns the hero
// for `heavy_stun` turns. The first-act elite uses it.
class Orc final : public Enemy {
 public:
  Orc(int max_hp, int attack_damage, int block, int heavy_damage,
      int heavy_stun, std::string name = "半兽人");

 protected:
  Intent ChooseIntent(const Hero& hero) override;
  void ExecuteIntent(const std::vector<Hero*>& heroes,
                     BattleLog& log) override;

 private:
  int attack_damage_;
  int block_;
  int heavy_damage_;
  int heavy_stun_;
  int step_ = 0;  // 0 attacks, 1 guards, 2 heavy attack.
};

// Attacks every turn, either normally or with a special attack. After a
// special attack it can only attack normally for kCooldownTurns turns; then
// the special attack comes back with a 50% chance each turn.
class SpecialAttacker final : public Enemy {
 public:
  static constexpr int kCooldownTurns = 2;
  static constexpr int kSpecialPercent = 50;

  struct Special {
    std::string name;  // Shown in the intent, e.g. "毒攻".
    int damage = 0;
    int poison = 0;    // Poison turns when the hit costs hp.
    bool fire = false;
  };

  SpecialAttacker(int max_hp, int attack_damage, Special special,
                  std::string name);

 protected:
  Intent ChooseIntent(const Hero& hero) override;
  void ExecuteIntent(const std::vector<Hero*>& heroes,
                     BattleLog& log) override;

 private:
  int attack_damage_;
  Special special_;
  int cooldown_ = 0;
};

// Builds the enemy described by `spec`. `seed` drives its dice.
std::unique_ptr<Enemy> MakeEnemy(const EnemySpec& spec,
                                 std::uint32_t seed = 12345u);

}  // namespace sts::combat

#endif  // STS_COMBAT_ENEMY_H_
