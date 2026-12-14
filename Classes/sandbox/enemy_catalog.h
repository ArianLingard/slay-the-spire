// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SANDBOX_ENEMY_CATALOG_H_
#define STS_SANDBOX_ENEMY_CATALOG_H_

#include <string>
#include <vector>

#include "combat/enemy.h"
#include "sandbox/map_def.h"

namespace sts::sandbox {

// One enemy template: a stable id (used by saved maps) and the spec the
// battle builds the enemy from.
struct EnemyEntry {
  std::string id;
  combat::EnemySpec spec;
};

// The enemies a level can use. The gallery shows it and the level editor
// picks from it. Read-only.
class EnemyCatalog {
 public:
  // The built-in catalog: every enemy a level can use.
  static const EnemyCatalog& Default();

  const std::vector<EnemyEntry>& entries() const { return entries_; }

  // Returns the entry with `id`, or nullptr.
  const EnemyEntry* Find(const std::string& id) const;

 private:
  explicit EnemyCatalog(std::vector<EnemyEntry> entries);

  std::vector<EnemyEntry> entries_;
};

// Why `entry` cannot be added to a level of `type` that already holds the
// enemies `current_ids`; empty when it can. A normal battle takes minions and
// normal enemies, an elite battle also elites, and a boss battle also bosses,
// at most one.
std::string EnemyPlacementProblem(LevelType type,
                                  const std::vector<std::string>& current_ids,
                                  const EnemyEntry& entry);

// One line naming the enemy tags a level of `type` accepts.
std::string AllowedEnemyHint(LevelType type);

// Complete lineup validation, also used when filling the final slot.
std::string EnemyLineupProblem(LevelType type, const std::vector<std::string>& ids);

// A one-line description of how the enemy acts, e.g. "每回合攻击，造成 6 点
// 伤害".
std::string DescribeAction(const combat::EnemySpec& spec);

}  // namespace sts::sandbox

#endif  // STS_SANDBOX_ENEMY_CATALOG_H_
