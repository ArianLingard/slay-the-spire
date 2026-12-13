// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SANDBOX_ENEMY_DECK_H_
#define STS_SANDBOX_ENEMY_DECK_H_

#include <string>
#include <vector>

namespace sts::sandbox {

// One named lineup of enemies from the EnemyCatalog. Ids are catalog ids; a
// deck has at most four members, matching the level editor's limit.
struct EnemyDeckEntry {
  std::string id;
  std::string name;
  std::string description;
  std::vector<std::string> enemy_ids;
};

// The enemy lineups the level editor can apply. All of them are built from
// the enemies already in the catalog. Read-only.
class EnemyDeckCatalog {
 public:
  static const EnemyDeckCatalog& Default();

  const std::vector<EnemyDeckEntry>& entries() const { return entries_; }

  // Returns the entry with `id`, or nullptr.
  const EnemyDeckEntry* Find(const std::string& id) const;

 private:
  explicit EnemyDeckCatalog(std::vector<EnemyDeckEntry> entries);

  std::vector<EnemyDeckEntry> entries_;
};

// The members as one line, with duplicates counted, e.g.
// "甲壳虫、小史莱姆×2". Unknown ids are skipped.
std::string DescribeEnemyDeck(const EnemyDeckEntry& deck);

}  // namespace sts::sandbox

#endif  // STS_SANDBOX_ENEMY_DECK_H_
