// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_GALLERY_CARD_CATALOG_H_
#define STS_GALLERY_CARD_CATALOG_H_

#include <string>
#include <vector>

#include "combat/card.h"

namespace sts::gallery {

// One card as the gallery shows it. `id` is stable and saved by custom
// decks; `description` is the short text drawn on the card, `detail` is the
// full effect shown in the enlarged preview.
struct CardEntry {
  std::string id;
  combat::CardKind kind = combat::CardKind::kActive;
  std::string name;
  int cost = 1;
  std::string description;
  std::string detail;
  // Values used to build the battle card. Zero means the card has no such
  // effect; `hits` is at least 1 for a card that deals damage.
  int damage = 0;
  int hits = 1;
  int block = 0;
  int vulnerable = 0;
  int poison = 0;
  int draw = 0;
  int discard = 0;
  // Conditional bonus, applied when `condition` holds.
  combat::CardCondition condition = combat::CardCondition::kNone;
  int bonus_damage = 0;
  int bonus_block = 0;
  int bonus_draw = 0;
  // Target scope and turn-only defensive effects.
  combat::TargetScope scope = combat::TargetScope::kSingle;
  int turn_thorns = 0;
  int damage_reduction = 0;
  int evasion = 0;
  int weak_retaliation = 0;
  // Status and utility effects used by the current card set.
  int burn = 0;
  int freeze = 0;
  int stun = 0;
  int fortify = 0;
  int focus = 0;
  bool flow = false;
  int heal = 0;
  int self_damage = 0;
  int thorn_armor = 0;
  bool purify = false;
  bool refill_energy = false;
  bool refresh_hand = false;
  bool redraw_choice = false;
  bool fire = false;
  bool break_flying = false;
  // Energy gained when played, and invincibility until the next turn.
  int energy_gain = 0;
  bool invincible = false;
  // 可对队友英雄使用的牌（防御、急救、重整旗鼓）。
  bool ally_target = false;
  // 打出后本回合必须仍有能量留存（自在极意）。
  bool requires_spare_energy = false;
  combat::CardScaling scaling = combat::CardScaling::kNone;
};

// Converts a catalog entry to the plain data the combat layer needs.
combat::CardSpec ToCardSpec(const CardEntry& entry);

// Every card of the design, in display order. Read-only.
class CardCatalog {
 public:
  // The built-in catalog. It is never empty.
  static const CardCatalog& Default();

  const std::vector<CardEntry>& entries() const { return entries_; }

  // Returns the entry with `id`, or nullptr.
  const CardEntry* Find(const std::string& id) const;

 private:
  explicit CardCatalog(std::vector<CardEntry> entries);

  std::vector<CardEntry> entries_;
};

}  // namespace sts::gallery

#endif  // STS_GALLERY_CARD_CATALOG_H_
