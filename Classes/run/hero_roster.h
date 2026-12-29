// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_RUN_HERO_ROSTER_H_
#define STS_RUN_HERO_ROSTER_H_

#include <memory>
#include <string>
#include <vector>

#include "combat/relic.h"
#include "gallery/card_catalog.h"
#include "gallery/deck_library.h"

namespace sts::run {

// Number of hero slots on the character select screen.
int HeroSlotCount();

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

// Builds the read-only deck gallery entries from the hero roster.
std::vector<gallery::DeckEntry> BuildPresetDecks();
// Returns an instance of the starter relic, or nullptr for a custom hero.
std::unique_ptr<combat::Relic> MakeStarterRelic(int slot);
// Returns the hero's reason for preferring this card, or an empty string.
const char* PresetRewardReason(int slot, const gallery::CardEntry& card);
// Checks whether a preset hero favors this category of relic drops.
bool PrefersRelic(int slot, combat::RelicCategory category);

}  // namespace sts::run

#endif  // STS_RUN_HERO_ROSTER_H_
