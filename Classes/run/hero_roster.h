// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_RUN_HERO_ROSTER_H_
#define STS_RUN_HERO_ROSTER_H_

#include <string>

namespace sts::run {

// Number of hero slots on the character select screen.
inline constexpr int kHeroSlotCount = 5;

// What a hero is built from.
struct HeroTemplate {
  std::string name;
  int max_hp = 30;
  int base_energy = 3;
};

// The hero in slot `slot` (0-based). Every slot is the warrior for now; an
// out-of-range slot also gives the warrior.
HeroTemplate HeroForSlot(int slot);

}  // namespace sts::run

#endif  // STS_RUN_HERO_ROSTER_H_
