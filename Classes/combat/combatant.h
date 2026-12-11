// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_COMBATANT_H_
#define STS_COMBAT_COMBATANT_H_

#include <string>

namespace sts::combat {

// Result of one TakeDamage() call.
struct DamageResult {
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

  // Applies `amount` damage (negative values count as 0). The block absorbs
  // as much as it can, and the rest lowers hp down to a minimum of 0.
  DamageResult TakeDamage(int amount);

  // Adds `amount` block (negative values count as 0).
  void GainBlock(int amount);

  void ClearBlock() { block_ = 0; }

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
};

}  // namespace sts::combat

#endif  // STS_COMBAT_COMBATANT_H_
