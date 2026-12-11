// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_ENEMY_H_
#define STS_COMBAT_ENEMY_H_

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

  // Enemies clear their block when their own turn begins.
  void OnTurnStart() override { ClearBlock(); }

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

// The only enemy of the minimal round: attacks for a fixed amount each turn.
class Slime final : public Enemy {
 public:
  explicit Slime(int max_hp = 44, int attack_damage = 6);

  int attack_damage() const { return attack_damage_; }

 protected:
  Intent ChooseIntent(const Hero& hero) const override;
  void ExecuteIntent(Hero& hero, BattleLog& log) override;

 private:
  int attack_damage_;
};

}  // namespace sts::combat

#endif  // STS_COMBAT_ENEMY_H_
