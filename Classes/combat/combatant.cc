// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/combatant.h"

#include <algorithm>
#include <string>
#include <utility>

namespace sts::combat {

Combatant::Combatant(std::string name, int max_hp)
    : name_(std::move(name)),
      max_hp_(std::max(1, max_hp)),
      hp_(max_hp_) {}

DamageResult Combatant::TakeDamage(int amount) {
  DamageResult result;
  amount = std::max(0, amount);
  result.blocked = std::min(block_, amount);
  block_ -= result.blocked;
  amount -= result.blocked;
  result.hp_lost = std::min(hp_, amount);
  hp_ -= result.hp_lost;
  return result;
}

void Combatant::GainBlock(int amount) { block_ += std::max(0, amount); }

}  // namespace sts::combat
