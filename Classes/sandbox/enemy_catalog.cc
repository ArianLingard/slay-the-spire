// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "sandbox/enemy_catalog.h"

#include <string>
#include <utility>
#include <vector>

namespace sts::sandbox {

EnemyCatalog::EnemyCatalog(std::vector<EnemyEntry> entries)
    : entries_(std::move(entries)) {}

const EnemyCatalog& EnemyCatalog::Default() {
  using combat::EnemyKind;
  using combat::EnemySpec;
  // The first three are the small test-sized enemies of the built-in map.
  // The rest follow the first-act budget table: single 24-36 HP / 6-9
  // damage, pair 14-20 HP / 4-6 damage, elite 70-85 HP / 10-12 damage and
  // boss 130-150 HP / 12-14 damage.
  // Allocated once and never freed, so no static destructor runs.
  static const EnemyCatalog* catalog = new EnemyCatalog({
      EnemyEntry{"slime", EnemySpec{EnemyKind::kSlime, "史莱姆", 15, 6, 0}},
      EnemyEntry{"small_slime",
                 EnemySpec{EnemyKind::kSlime, "小史莱姆", 8, 4, 0}},
      EnemyEntry{"shellback",
                 EnemySpec{EnemyKind::kShellback, "甲壳虫", 18, 8, 6}},
      EnemyEntry{"bat", EnemySpec{EnemyKind::kBat, "洞穴蝙蝠", 30, 7, 0}},
      EnemyEntry{"sporeling",
                 EnemySpec{EnemyKind::kSporeling, "孢子怪", 16, 5, 0}},
      EnemyEntry{"stone_guard",
                 EnemySpec{EnemyKind::kStoneGuard, "石甲卫", 78, 10, 0, 14}},
      EnemyEntry{"slime_king",
                 EnemySpec{EnemyKind::kSlimeKing, "史莱姆之王", 140, 12, 0,
                           16}},
  });
  return *catalog;
}

const EnemyEntry* EnemyCatalog::Find(const std::string& id) const {
  for (const EnemyEntry& entry : entries_) {
    if (entry.id == id) {
      return &entry;
    }
  }
  return nullptr;
}

std::string DescribeAction(const combat::EnemySpec& spec) {
  switch (spec.kind) {
    case combat::EnemyKind::kSlime:
    case combat::EnemyKind::kBat:
    case combat::EnemyKind::kSporeling:
      return "每回合攻击，造成 " + std::to_string(spec.value) + " 点伤害";
    case combat::EnemyKind::kShellback:
      return "两回合一循环：先防御，获得 " + std::to_string(spec.block) +
             " 点护盾；再攻击，造成 " + std::to_string(spec.value) +
             " 点伤害";
    case combat::EnemyKind::kStoneGuard:
    case combat::EnemyKind::kSlimeKing:
      return "两回合一循环：先攻击，造成 " + std::to_string(spec.value) +
             " 点伤害；再重击，造成 " +
             std::to_string(spec.heavy_damage) + " 点伤害";
  }
  return "";
}

}  // namespace sts::sandbox
