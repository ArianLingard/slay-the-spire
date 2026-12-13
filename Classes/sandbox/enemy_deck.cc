// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "sandbox/enemy_deck.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "sandbox/enemy_catalog.h"

namespace sts::sandbox {

EnemyDeckCatalog::EnemyDeckCatalog(std::vector<EnemyDeckEntry> entries)
    : entries_(std::move(entries)) {}

const EnemyDeckCatalog& EnemyDeckCatalog::Default() {
  // Allocated once and never freed, so no static destructor runs.
  static const EnemyDeckCatalog* catalog = new EnemyDeckCatalog({
      {"small_slimes", "双小史莱姆",
       "两只小史莱姆，适合作为第一层的入门战。",
       {"small_slime", "small_slime"}},
      {"shell_guards", "甲壳双卫",
       "两只甲壳虫轮流举盾，考验破盾的节奏。",
       {"shellback", "shellback"}},
      {"slime_pack", "史莱姆群",
       "一大两小，生命和输出都更均衡。",
       {"slime", "small_slime", "small_slime"}},
      {"mixed_squad", "满编小队",
       "甲壳虫在前掩护，史莱姆在后输出。",
       {"shellback", "slime", "small_slime", "small_slime"}},
      {"lonely_slime", "独行史莱姆",
       "单只史莱姆，适合作为精英战前的热身。",
       {"slime"}},
      {"stone_post", "石卫哨卡",
       "石甲卫守着路口，孢子怪在旁骚扰。",
       {"stone_guard", "sporeling"}},
      {"slime_court", "史莱姆王庭",
       "史莱姆之王带着两只小史莱姆。",
       {"slime_king", "small_slime", "small_slime"}},
  });
  return *catalog;
}

const EnemyDeckEntry* EnemyDeckCatalog::Find(const std::string& id) const {
  for (const EnemyDeckEntry& entry : entries_) {
    if (entry.id == id) {
      return &entry;
    }
  }
  return nullptr;
}

std::string DescribeEnemyDeck(const EnemyDeckEntry& deck) {
  std::vector<std::string> names;
  std::vector<int> counts;
  const EnemyCatalog& catalog = EnemyCatalog::Default();
  for (const std::string& enemy_id : deck.enemy_ids) {
    const EnemyEntry* entry = catalog.Find(enemy_id);
    if (entry == nullptr) {
      continue;
    }
    bool found = false;
    for (std::size_t i = 0; i < names.size(); ++i) {
      if (names[i] == entry->spec.name) {
        ++counts[i];
        found = true;
        break;
      }
    }
    if (!found) {
      names.push_back(entry->spec.name);
      counts.push_back(1);
    }
  }
  if (names.empty()) {
    return "（没有可用敌人）";
  }
  std::string out;
  for (std::size_t i = 0; i < names.size(); ++i) {
    if (i > 0) {
      out += "、";
    }
    out += names[i];
    if (counts[i] > 1) {
      out += "×" + std::to_string(counts[i]);
    }
  }
  return out;
}

}  // namespace sts::sandbox
