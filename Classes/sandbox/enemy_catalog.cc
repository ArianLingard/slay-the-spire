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
  // Allocated once and never freed, so no static destructor runs.
  static const EnemyCatalog* catalog = new EnemyCatalog({
      EnemyEntry{"slime", EnemySpec{EnemyKind::kSlime, "史莱姆", 15, 6, 0}},
      EnemyEntry{"small_slime",
                 EnemySpec{EnemyKind::kSlime, "小史莱姆", 8, 4, 0}},
      EnemyEntry{"shellback",
                 EnemySpec{EnemyKind::kShellback, "甲壳虫", 18, 8, 6}},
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
      return "每回合攻击，造成 " + std::to_string(spec.value) + " 点伤害";
    case combat::EnemyKind::kShellback:
      return "两回合一循环：先防御，获得 " + std::to_string(spec.block) +
             " 点护盾；再攻击，造成 " + std::to_string(spec.value) +
             " 点伤害";
  }
  return "";
}

}  // namespace sts::sandbox
