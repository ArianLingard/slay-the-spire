// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_HERO_H_
#define STS_COMBAT_HERO_H_

#include <string>

#include "combat/combatant.h"

namespace sts::combat {

// The player's character. Adds energy to the shared hp/block rules: energy
// is refilled to base_energy() at the start of every hero turn and does not
// carry over.
class Hero final : public Combatant {
 public:
  // `base_energy` is raised to at least 0.
  Hero(std::string name, int max_hp, int base_energy);

  int base_energy() const { return base_energy_; }
  int energy() const { return energy_; }

  bool CanAfford(int cost) const { return energy_ >= cost; }

  // Spends `cost` energy and returns true if the hero can afford it. Returns
  // false and changes nothing otherwise.
  bool SpendEnergy(int cost);

  void RefillEnergy() { energy_ = base_energy_; }

  // Clears block and turn-only effects, marks the action phase, then refills
  // energy.
  void OnTurnStart() override;

  // Set by Battle while the enemy phase follows a turn the hero lost to
  // poison. Enemy attacks do not poison the hero again in that phase, so a
  // poisonous enemy cannot keep the hero from ever acting.
  bool poison_immune() const { return poison_immune_; }
  void set_poison_immune(bool immune) { poison_immune_ = immune; }

 private:
  bool poison_immune_ = false;
  int base_energy_;
  int energy_;
};

}  // namespace sts::combat

#endif  // STS_COMBAT_HERO_H_
