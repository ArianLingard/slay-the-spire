// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_COMBATANT_H_
#define STS_COMBAT_COMBATANT_H_

#include <string>

namespace sts::combat {

// Result of one TakeDamage() call.
struct DamageResult {
  int damage = 0;   // Damage after vulnerable, before block.
  int blocked = 0;  // Damage absorbed by block.
  int hp_lost = 0;  // Damage that reduced hit points.
};

// Abstract base of everything that fights: it owns hit points and block, and
// is the only place where damage is resolved, so the hero and enemies always
// follow the same rules.
//
// Rules (kept consistent across the game):
//  - Damage is absorbed by block first; only the remainder reduces hp.
//  - Block never goes negative, hp stays within [0, max_hp()].
//  - Block is cleared at the start of its owner's own turn (OnTurnStart()).
//  - Vulnerable raises incoming damage by 50% (rounded down); it loses one
//    turn after the owner's action phase (for the hero, after the enemies
//    have acted). Poison deals its stacks as hp loss that ignores block, then
//    loses one stack at the start of the owner's turn.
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
  int vulnerable() const { return vulnerable_; }
  int poison() const { return poison_; }

  // Applies `amount` damage (negative values count as 0). Vulnerable is
  // applied first, then the block absorbs as much as it can, and the rest
  // lowers hp down to a minimum of 0.
  DamageResult TakeDamage(int amount);

  // Adds `amount` block (negative values count as 0).
  void GainBlock(int amount);

  void ClearBlock() { block_ = 0; }

  // Adds status stacks. Negative values count as 0.
  void AddVulnerable(int turns);
  void AddPoison(int stacks);

  // Deals the current poison stacks as hp loss that ignores block, then
  // removes one stack. Returns the hp actually lost.
  int TickPoison();

  // Removes one turn of vulnerable after the owner's action phase.
  void TickVulnerable();

  // Drops all status stacks, e.g. when a battle ends.
  void ClearStatuses();

  // Called when this combatant's turn begins.
  virtual void OnTurnStart() = 0;

 protected:
  // `max_hp` is raised to at least 1. The combatant starts at full hp.
  Combatant(std::string name, int max_hp);

 private:
  std::string name_;
  int max_hp_;
  int hp_;
  int block_ = 0;
  int vulnerable_ = 0;
  int poison_ = 0;
};

}  // namespace sts::combat

#endif  // STS_COMBAT_COMBATANT_H_
