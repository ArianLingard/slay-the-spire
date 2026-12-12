// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SANDBOX_ENEMY_CATALOG_H_
#define STS_SANDBOX_ENEMY_CATALOG_H_

#include <string>
#include <vector>

#include "combat/enemy.h"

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
  // The built-in catalog: slime, small slime and shellback.
  static const EnemyCatalog& Default();

  const std::vector<EnemyEntry>& entries() const { return entries_; }

  // Returns the entry with `id`, or nullptr.
  const EnemyEntry* Find(const std::string& id) const;

 private:
  explicit EnemyCatalog(std::vector<EnemyEntry> entries);

  std::vector<EnemyEntry> entries_;
};

// A one-line description of how the enemy acts, e.g. "每回合攻击，造成 6 点
// 伤害".
std::string DescribeAction(const combat::EnemySpec& spec);

}  // namespace sts::sandbox

#endif  // STS_SANDBOX_ENEMY_CATALOG_H_
