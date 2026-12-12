// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_RUN_LEVEL_MAP_H_
#define STS_RUN_LEVEL_MAP_H_

#include <string>
#include <vector>

#include "combat/enemy.h"

namespace sts::run {

// One normal battle on the map.
struct LevelNode {
  int id = 0;
  std::string title;
  int depth = 0;  // Steps from the start node; used to lay the map out.
  std::vector<combat::EnemySpec> enemies;
  std::vector<int> next;  // Ids of the levels that can follow this one.
};

// A small directed map of levels. Read-only after construction.
class LevelMap {
 public:
  // The start level followed by two alternative branches:
  //
  //   [0 起点] --+--> [1 林间小径]
  //              |
  //              +--> [2 岩石洞窟]
  static LevelMap CreateDefault();

  explicit LevelMap(std::vector<LevelNode> nodes, int start_id);

  int start_id() const { return start_id_; }
  const std::vector<LevelNode>& nodes() const { return nodes_; }

  // Returns the node with `id`, or nullptr.
  const LevelNode* Find(int id) const;

 private:
  std::vector<LevelNode> nodes_;
  int start_id_;
};

}  // namespace sts::run

#endif  // STS_RUN_LEVEL_MAP_H_
