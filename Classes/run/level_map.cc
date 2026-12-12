// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "run/level_map.h"

#include <utility>
#include <vector>

namespace sts::run {

namespace {

using combat::EnemyKind;
using combat::EnemySpec;

EnemySpec SlimeSpec(const char* name, int max_hp, int attack) {
  return EnemySpec{EnemyKind::kSlime, name, max_hp, attack, 0};
}

EnemySpec ShellbackSpec(const char* name, int max_hp, int block, int attack) {
  return EnemySpec{EnemyKind::kShellback, name, max_hp, attack, block};
}

}  // namespace

LevelMap::LevelMap(std::vector<LevelNode> nodes, int start_id)
    : nodes_(std::move(nodes)), start_id_(start_id) {}

const LevelNode* LevelMap::Find(int id) const {
  for (const LevelNode& node : nodes_) {
    if (node.id == id) {
      return &node;
    }
  }
  return nullptr;
}

LevelMap LevelMap::CreateDefault() {
  std::vector<LevelNode> nodes;

  LevelNode start;
  start.id = 0;
  start.title = "起点：训练场";
  start.depth = 0;
  start.enemies = {SlimeSpec("史莱姆", 15, 6)};
  start.next = {1, 2};
  nodes.push_back(std::move(start));

  LevelNode forest;
  forest.id = 1;
  forest.title = "林间小径";
  forest.depth = 1;
  forest.enemies = {SlimeSpec("史莱姆甲", 10, 4), SlimeSpec("史莱姆乙", 10, 4)};
  nodes.push_back(std::move(forest));

  LevelNode cave;
  cave.id = 2;
  cave.title = "岩石洞窟";
  cave.depth = 1;
  cave.enemies = {ShellbackSpec("甲壳虫", 18, 6, 8),
                  SlimeSpec("小史莱姆", 8, 4)};
  nodes.push_back(std::move(cave));

  return LevelMap(std::move(nodes), 0);
}

}  // namespace sts::run
