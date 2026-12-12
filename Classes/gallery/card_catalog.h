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
  combat::CardKind kind = combat::CardKind::kAttack;
  std::string name;
  int cost = 1;
  std::string description;
  std::string detail;
};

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
