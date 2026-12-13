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
  using combat::EnemyTag;
  // The first three are the small test-sized enemies of the built-in map.
  // The rest follow the first-act budget table: single 24-36 HP / 6-9
  // damage, pair 14-20 HP / 4-6 damage, elite 70-85 HP / 10-12 damage and
  // boss 130-150 HP / 12-14 damage.
  // Allocated once and never freed, so no static destructor runs.
  static const EnemyCatalog* catalog = new EnemyCatalog({
      EnemyEntry{"slime",
                 EnemySpec{EnemyKind::kSlime, "史莱姆", 15, 6, 0, 0,
                           EnemyTag::kNormal}},
      EnemyEntry{"small_slime",
                 EnemySpec{EnemyKind::kSlime, "小史莱姆", 8, 4, 0, 0,
                           EnemyTag::kMinion}},
      EnemyEntry{"shellback",
                 EnemySpec{EnemyKind::kShellback, "甲壳虫", 18, 4, 6, 0,
                           EnemyTag::kNormal}},
      EnemyEntry{"bat",
                 EnemySpec{EnemyKind::kBat, "洞穴蝙蝠", 15, 7, 0, 0,
                           EnemyTag::kNormal}},
      EnemyEntry{"sporeling",
                 EnemySpec{EnemyKind::kSporeling, "孢子花", 12, 5, 0, 0,
                           EnemyTag::kNormal, 1}},
      EnemyEntry{"stone_guard",
                 EnemySpec{EnemyKind::kStoneGuard, "石甲卫", 78, 10, 5, 0,
                           EnemyTag::kElite}},
      EnemyEntry{"slime_king",
                 EnemySpec{EnemyKind::kSlimeKing, "史莱姆之王", 140, 12, 0,
                           16, EnemyTag::kBoss, 0, 1}},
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

std::string AllowedEnemyHint(LevelType type) {
  switch (type) {
    case LevelType::kNormalBattle:
      return "普通战斗只能添加杂鱼怪和普通怪";
    case LevelType::kEliteBattle:
      return "精英战斗可以添加杂鱼怪、普通怪和精英怪";
    case LevelType::kBossBattle:
      return "Boss 战斗可以添加所有敌人，其中 Boss怪最多一个";
    case LevelType::kShop:
    case LevelType::kChest:
    case LevelType::kEvent:
      break;
  }
  return "这种关卡没有敌人";
}

std::string EnemyPlacementProblem(LevelType type,
                                  const std::vector<std::string>& current_ids,
                                  const EnemyEntry& entry) {
  const combat::EnemyTag tag = entry.spec.tag;
  const std::string name = combat::TagName(tag);
  switch (type) {
    case LevelType::kNormalBattle:
      if (tag == combat::EnemyTag::kElite || tag == combat::EnemyTag::kBoss) {
        return "普通战斗不能添加" + name;
      }
      return "";
    case LevelType::kEliteBattle:
      if (tag == combat::EnemyTag::kBoss) {
        return "精英战斗不能添加" + name;
      }
      return "";
    case LevelType::kBossBattle:
      if (tag == combat::EnemyTag::kBoss) {
        const EnemyCatalog& catalog = EnemyCatalog::Default();
        for (const std::string& id : current_ids) {
          const EnemyEntry* held = catalog.Find(id);
          if (held != nullptr && held->spec.tag == combat::EnemyTag::kBoss) {
            return "Boss 战斗最多只能有一个Boss怪";
          }
        }
      }
      return "";
    case LevelType::kShop:
    case LevelType::kChest:
    case LevelType::kEvent:
      break;
  }
  return "这种关卡没有敌人";
}

std::string DescribeAction(const combat::EnemySpec& spec) {
  switch (spec.kind) {
    case combat::EnemyKind::kSlime:
    case combat::EnemyKind::kBat:
    case combat::EnemyKind::kSporeling: {
      std::string text =
          "每回合攻击，造成 " + std::to_string(spec.value) + " 点伤害";
      if (spec.poison_on_hit > 0) {
        text += "，并使英雄中毒";
      }
      return text;
    }
    case combat::EnemyKind::kShellback:
      return "两回合一循环：先防御，获得 " + std::to_string(spec.block) +
             " 点护盾；再攻击，造成 " + std::to_string(spec.value) +
             " 点伤害";
    case combat::EnemyKind::kStoneGuard:
      return "三回合一循环：防御，获得 " + std::to_string(spec.block) +
             " 点护盾；再防御一次；然后攻击，造成 " +
             std::to_string(spec.value) + " 点伤害";
    case combat::EnemyKind::kSlimeKing:
      return "两回合一循环：先攻击，造成 " + std::to_string(spec.value) +
             " 点伤害；再重击，造成 " +
             std::to_string(spec.heavy_damage) + " 点伤害" +
             (spec.heavy_stun > 0 ? "，并使英雄眩晕" : "");
  }
  return "";
}

}  // namespace sts::sandbox
