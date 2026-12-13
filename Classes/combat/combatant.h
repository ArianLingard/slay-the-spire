// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_COMBATANT_H_
#define STS_COMBAT_COMBATANT_H_

#include <string>

namespace sts::combat {

// Result of one damage call.
struct DamageResult {
  int damage = 0;   // Damage after modifiers, before block.
  int blocked = 0;  // Damage absorbed by block.
  int hp_lost = 0;  // Damage that reduced hit points.
  // Retaliation caused by the victim's thorns, resolved against the attacker.
  int thorns = 0;           // Retaliation damage before the attacker's block.
  int thorns_blocked = 0;   // Retaliation absorbed by the attacker's block.
  int thorns_hp_lost = 0;   // Retaliation that reduced the attacker's hp.
  int weak_applied = 0;     // Weak stacks applied to the attacker.
};

// Abstract base of everything that fights: it owns hit points, block and the
// battle statuses, and is the only place where damage and block are resolved,
// so the hero and enemies always follow the same rules.
//
// Rules (kept consistent across the game):
//  - Attack damage = (base + attacker strength) reduced by attacker weak, then
//    raised by the target's vulnerable, then reduced by damage reduction.
//  - Block = (card block + dexterity) reduced by frail.
//  - Block is absorbed before hp; the remainder lowers hp, never below 0.
//  - Evasion doubles block for one incoming attack.
//  - Thorns damage the attacker whenever it lands an attack, even when the
//    attack is fully blocked. Retaliation itself never triggers thorns again.
//  - Block is cleared at the start of its owner's own turn (OnTurnStart()).
//  - Vulnerable, weak and frail lose one stack at the end of the owner's
//    action phase. Stacks applied during that same action phase (for example
//    weak applied by a retaliation during the owner's own attack) are skipped
//    so they get to affect the next turn.
//  - Regeneration heals at the end of the owner's turn, then loses one stack.
//  - Poison deals its stacks as hp loss that ignores block, then loses one
//    stack at the start of the owner's turn.
class Combatant {
 public:
  Combatant(const Combatant&) = delete;
  Combatant& operator=(const Combatant&) = delete;
  virtual ~Combatant() = default;

  const std::string& name() const { return name_; }
  int max_hp() const { return max_hp_; }
  int hp() const { return hp_; }
  int block() const { return block_; }
  bool IsAlive() const { return hp_ > 0; }
  int strength() const { return strength_; }
  int dexterity() const { return dexterity_; }
  int vulnerable() const { return vulnerable_; }
  int weak() const { return weak_; }
  int frail() const { return frail_; }
  int poison() const { return poison_; }
  int regeneration() const { return regeneration_; }
  int thorns() const { return thorns_ + turn_thorns_; }
  int damage_reduction() const { return damage_reduction_; }
  int evasion() const { return evasion_; }
  int weak_retaliation() const { return weak_retaliation_; }

  // Applies `amount` damage from a non-attack source (negative values count
  // as 0). Vulnerable is applied first, then block absorbs as much as it can,
  // and the rest lowers hp down to a minimum of 0. Strength, weak, thorns and
  // evasion do not apply to this path.
  DamageResult TakeDamage(int amount);

  // Applies `amount` damage from an attack made by `attacker`. The full
  // pipeline is: strength and weak of the attacker, vulnerable and damage
  // reduction of the target, evasion, block, hp, then thorns and weak
  // retaliation against the attacker.
  DamageResult TakeAttackDamage(int amount, Combatant& attacker);

  // Adds block after dexterity, then applies frail (negative values count as
  // 0).
  void GainBlock(int amount);

  void ClearBlock() { block_ = 0; }

  // Adds status stacks. Negative values count as 0.
  void AddStrength(int stacks);
  void AddDexterity(int stacks);
  void AddVulnerable(int turns);
  void AddWeak(int turns);
  void AddFrail(int turns);
  void AddPoison(int stacks);
  void AddRegeneration(int stacks);
  // Permanent thorns, kept for the whole battle.
  void AddThorns(int stacks);
  // Thorns that expire at the start of the owner's next turn.
  void AddTurnThorns(int stacks);
  // Reduces the next incoming attack by `points`, then expires.
  void AddDamageReduction(int points);
  // Doubles block for the next incoming attack that has block to double.
  void EnableEvasion();
  // Applies `stacks` weak to every attacker until the owner's next turn.
  void AddWeakRetaliation(int stacks);

  // Deals the current poison stacks as hp loss that ignores block, then
  // removes one stack. Returns the hp actually lost.
  int TickPoison();

  // Removes one turn of vulnerable after the owner's action phase.
  void TickVulnerable();
  // Removes one turn of weak after the owner's action phase.
  void TickWeak();
  // Removes one turn of frail after the owner's action phase.
  void TickFrail();
  // Ticks vulnerable, weak and frail together, at the end of an enemy turn.
  void TickTurnStatuses();

  // Heals the current regeneration stacks (capped by max hp), then removes
  // one stack. Returns the hp actually healed.
  int TickRegeneration();

  // Marks the start of the owner's action phase. Statuses applied after this
  // point do not lose a stack at the end of the same phase; the counters are
  // reset again on the next BeginAction().
  void BeginAction();

  // Marks the start of the phase in which the owner is attacked (the enemy
  // phase for the hero). Vulnerable applied from now on does not lose a stack
  // at the end of this phase, while vulnerable applied during the owner's own
  // earlier action still ticks normally.
  void BeginDefensePhase();

  // Drops effects that only last until the owner's next turn.
  void ClearTurnEffects();

  // Drops all status stacks, e.g. when a battle ends.
  void ClearStatuses();

  // Called when this combatant's turn begins.
  virtual void OnTurnStart() = 0;

 protected:
  // `max_hp` is raised to at least 1. The combatant starts at full hp.
  Combatant(std::string name, int max_hp);

 private:
  void ResolveDamage(int amount, Combatant* attacker, DamageResult* result);

  std::string name_;
  int max_hp_;
  int hp_;
  int block_ = 0;
  int strength_ = 0;
  int dexterity_ = 0;
  int vulnerable_ = 0;
  int weak_ = 0;
  int frail_ = 0;
  int poison_ = 0;
  int regeneration_ = 0;
  int thorns_ = 0;
  int turn_thorns_ = 0;
  int damage_reduction_ = 0;
  int evasion_ = 0;
  int weak_retaliation_ = 0;
  bool in_action_ = false;
  int vulnerable_added_in_action_ = 0;
  int weak_added_in_action_ = 0;
  int frail_added_in_action_ = 0;
};

}  // namespace sts::combat

#endif  // STS_COMBAT_COMBATANT_H_
