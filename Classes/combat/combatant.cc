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
  int damage = std::max(0, amount);
  if (vulnerable_ > 0) {
    damage = damage * 3 / 2;
  }
  result.damage = damage;
  result.blocked = std::min(block_, damage);
  block_ -= result.blocked;
  damage -= result.blocked;
  result.hp_lost = std::min(hp_, damage);
  hp_ -= result.hp_lost;
  return result;
}

void Combatant::GainBlock(int amount) { block_ += std::max(0, amount); }

void Combatant::AddVulnerable(int turns) {
  vulnerable_ += std::max(0, turns);
}

void Combatant::AddPoison(int stacks) { poison_ += std::max(0, stacks); }

int Combatant::TickPoison() {
  if (poison_ <= 0) {
    return 0;
  }
  const int lost = std::min(poison_, hp_);
  hp_ -= lost;
  --poison_;
  return lost;
}

void Combatant::TickVulnerable() {
  if (vulnerable_ > 0) {
    --vulnerable_;
  }
}

void Combatant::ClearStatuses() {
  vulnerable_ = 0;
  poison_ = 0;
}

}  // namespace sts::combat
