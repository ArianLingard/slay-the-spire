// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_ENEMY_H_
#define STS_COMBAT_ENEMY_H_

#include <memory>
#include <string>

#include "combat/battle_log.h"
#include "combat/combatant.h"
#include "combat/hero.h"

namespace sts::combat {

enum class IntentKind { kUnknown, kAttack, kDefend };

// What an enemy will do on its next turn, shown to the player in advance.
struct Intent {
  IntentKind kind = IntentKind::kUnknown;
  int value = 0;  // Damage for kAttack, block for kDefend.
};

// Abstract enemy. TakeTurn() is a template method: it fixes the order
// (clear own block, then execute the planned intent) and leaves the choice and
// the execution of the intent to subclasses.
class Enemy : public Combatant {
 public:
  // The action that the next TakeTurn() will perform.
  const Intent& intent() const { return intent_; }

  // Plans the next intent from the current state of the fight. Call once at
  // the start of the battle and after each enemy turn.
  void ChooseNextIntent(const Hero& hero);

  // Performs the planned intent against `hero` and logs it.
  void TakeTurn(Hero& hero, BattleLog& log);

  // Enemies clear their block and turn-only effects when their own turn
  // begins.
  void OnTurnStart() override {
    ClearBlock();
    ClearTurnEffects();
    BeginAction();
  }

 protected:
  Enemy(std::string name, int max_hp);

  // Decides the next intent. Subclasses may look at `hero` to adapt.
  virtual Intent ChooseIntent(const Hero& hero) const = 0;

  // Carries out intent() against `hero`, writing the outcome to `log`.
  virtual void ExecuteIntent(Hero& hero, BattleLog& log) = 0;

  // Lets a subclass rewrite the planned intent mid-turn; callers of intent()
  // always see the latest value.
  void SetIntent(Intent intent) { intent_ = intent; }

 private:
  Intent intent_;
};

// Attacks for a fixed amount every turn.
class Slime final : public Enemy {
 public:
  explicit Slime(int max_hp = 44, int attack_damage = 6,
                 std::string name = "史莱姆");

  int attack_damage() const { return attack_damage_; }

 protected:
  Intent ChooseIntent(const Hero& hero) const override;
  void ExecuteIntent(Hero& hero, BattleLog& log) override;

 private:
  int attack_damage_;
};

// Alternates between guarding and attacking, starting with a guard turn. It
// keeps its own turn counter, so two of them need not act in step.
class Shellback final : public Enemy {
 public:
  Shellback(int max_hp, int block, int attack_damage,
            std::string name = "甲壳虫");

 protected:
  Intent ChooseIntent(const Hero& hero) const override;
  void ExecuteIntent(Hero& hero, BattleLog& log) override;

 private:
  int block_;
  int attack_damage_;
  bool attack_next_ = false;
};

// Alternates a normal attack and a heavy attack, starting with the normal
// one. The first-act elite and boss use it.
class Brute final : public Enemy {
 public:
  Brute(int max_hp, int attack_damage, int heavy_damage,
        std::string name = "重击者");

 protected:
  Intent ChooseIntent(const Hero& hero) const override;
  void ExecuteIntent(Hero& hero, BattleLog& log) override;

 private:
  int attack_damage_;
  int heavy_damage_;
  bool heavy_next_ = false;
};

// The behaviour template of an enemy. Several kinds can share one template:
// kBat and kSporeling attack every turn like kSlime, kShellback still guards
// and attacks, and kStoneGuard and kSlimeKing alternate normal and heavy
// attacks.
enum class EnemyKind {
  kSlime,
  kShellback,
  kBat,
  kSporeling,
  kStoneGuard,
  kSlimeKing,
};

// A plain description of an enemy, used by level definitions. `value` is the
// normal attack damage; `block` is used by kShellback and `heavy_damage` by
// kStoneGuard and kSlimeKing.
struct EnemySpec {
  EnemyKind kind = EnemyKind::kSlime;
  std::string name;
  int max_hp = 10;
  int value = 5;
  int block = 0;
  int heavy_damage = 0;
};

// Builds the enemy described by `spec`.
std::unique_ptr<Enemy> MakeEnemy(const EnemySpec& spec);

}  // namespace sts::combat

#endif  // STS_COMBAT_ENEMY_H_
