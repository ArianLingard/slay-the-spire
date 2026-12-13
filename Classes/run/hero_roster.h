// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_RUN_HERO_ROSTER_H_
#define STS_RUN_HERO_ROSTER_H_

#include <string>
#include <vector>

namespace sts::run {

// Number of hero slots on the character select screen.
inline constexpr int kHeroSlotCount = 4;

// What a hero is built from. `role` is a short playstyle line. `deck_id`
// points into gallery::PresetDecks(); a custom hero can instead fill
// `card_ids` with the cards of any deck (preset or custom), which takes
// precedence over `deck_id`.
struct HeroTemplate {
  std::string name;
  std::string role;
  int max_hp = 30;
  int base_energy = 3;
  int deck_id = 1;
  std::vector<std::string> card_ids;
};

// The hero in slot `slot` (0-based). An out-of-range slot gives the first
// hero.
HeroTemplate HeroForSlot(int slot);

}  // namespace sts::run

#endif  // STS_RUN_HERO_ROSTER_H_
