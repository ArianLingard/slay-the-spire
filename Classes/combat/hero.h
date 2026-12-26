// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_HERO_H_
#define STS_COMBAT_HERO_H_

#include <string>

#include "combat/combatant.h"

namespace sts::coop { class ViewCodec; }

namespace sts::combat {

// The player's character. Adds energy to the shared hp/block rules: energy
// is refilled to base_energy() at the start of every hero turn and does not
// carry over.
class Hero final : public Combatant {
  friend class sts::coop::ViewCodec;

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

  // Adds energy beyond the base amount (negative values count as 0).
  void GainEnergy(int amount) { energy_ += amount > 0 ? amount : 0; }

  // Clears block unless fortified, resets turn-only effects, marks the action phase, then refills
  // energy.
  void OnTurnStart() override;

 private:
  int base_energy_;
  int energy_;
};

}  // namespace sts::combat

#endif  // STS_COMBAT_HERO_H_
