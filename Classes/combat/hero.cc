// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/hero.h"

#include <algorithm>
#include <string>
#include <utility>

namespace sts::combat {

Hero::Hero(std::string name, int max_hp, int base_energy)
    : Combatant(std::move(name), max_hp),
      base_energy_(std::max(0, base_energy)),
      energy_(base_energy_) {}

bool Hero::SpendEnergy(int cost) {
  if (cost < 0 || !CanAfford(cost)) {
    return false;
  }
  energy_ -= cost;
  return true;
}

void Hero::OnTurnStart() {
  if (fortify() == 0) ClearBlock();
  ClearTurnEffects();
  BeginAction();
  RefillEnergy();
}

}  // namespace sts::combat
