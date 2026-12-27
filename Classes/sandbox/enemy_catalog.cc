// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "sandbox/enemy_catalog.h"

#include <string>
#include <utility>
#include <vector>

namespace sts::sandbox {

EnemyCatalog::EnemyCatalog(std::vector<EnemyEntry> entries)
    : entries_(std::move(entries)) {}

namespace {

using combat::EnemyKind;
using combat::EnemySpec;
using combat::EnemyTag;

EnemySpec Basic(EnemyKind kind, const std::string& name, int max_hp,
                int attack, EnemyTag tag) {
  EnemySpec spec;
  spec.kind = kind;
  spec.name = name;
  spec.max_hp = max_hp;
  spec.value = attack;
  spec.tag = tag;
  return spec;
}

std::vector<EnemyEntry> BuildEntries() {
  // The ids never change, so saved maps keep working when a name does.
  EnemySpec slime = Basic(EnemyKind::kSlime, "史莱姆", 15, 6,
                          EnemyTag::kNormal);
  EnemySpec small_slime = Basic(EnemyKind::kSlime, "小史莱姆", 8, 4,
                                EnemyTag::kMinion);
  EnemySpec shellback = Basic(EnemyKind::kShellback, "甲壳虫", 18, 4,
                              EnemyTag::kNormal);
  shellback.block = 6;
  EnemySpec bat = Basic(EnemyKind::kBat, "洞穴蝙蝠", 15, 7,
                        EnemyTag::kNormal);
  bat.flying = true;
  bat.flying_layers = 1;
  // 孢子花: 5 damage normally, or a 5 damage poisonous attack.
  EnemySpec sporeling = Basic(EnemyKind::kSporeling, "孢子花", 12, 5,
                              EnemyTag::kNormal);
  sporeling.special_attacker = true;
  sporeling.special_damage = 5;
  sporeling.special_poison = 2;
  // 半兽人 (id stone_guard): attack 8, guard 5, heavy attack 12 with stun.
  EnemySpec orc = Basic(EnemyKind::kOrc, "半兽人", 40, 8, EnemyTag::kElite);
  orc.block = 5;
  orc.special_damage = 12;
  orc.special_stun = 1;
  // 史莱姆之王: attacks for 8 and splits into two slimes when defeated.
  EnemySpec king = Basic(EnemyKind::kSlimeKing, "史莱姆之王", 50, 8,
                         EnemyTag::kElite);
  EnemySpec half_a = slime;
  half_a.name = "史莱姆甲";
  EnemySpec half_b = slime;
  half_b.name = "史莱姆乙";
  king.on_death = {half_a, half_b};
  // 火龙: 15 damage normally, or a 15 damage fire attack.
  EnemySpec dragon = Basic(EnemyKind::kDragon, "火龙", 70, 15,
                           EnemyTag::kBoss);
  dragon.flying = true;
  dragon.flying_layers = 3;
  dragon.special_attacker = true;
  dragon.special_damage = 15;

  return {
      EnemyEntry{"slime", slime},
      EnemyEntry{"small_slime", small_slime},
      EnemyEntry{"shellback", shellback},
      EnemyEntry{"bat", bat},
      EnemyEntry{"sporeling", sporeling},
      EnemyEntry{"stone_guard", orc},
      EnemyEntry{"slime_king", king},
      EnemyEntry{"fire_dragon", dragon},
  };
}

}  // namespace

const EnemyCatalog& EnemyCatalog::Default() {
  // Allocated once and never freed, so no static destructor runs.
  static const EnemyCatalog* catalog = new EnemyCatalog(BuildEntries());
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
      return "普通战斗至少需要 1 个普通怪或杂鱼怪，仅限这两类";
    case LevelType::kEliteBattle:
      return "精英战斗至少需要 1 个精英怪，可搭配普通怪和杂鱼怪";
    case LevelType::kBossBattle:
      return "Boss 战必须有 1 个 Boss 怪，可搭配其他类型的敌人";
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

std::string EnemyLineupProblem(LevelType type, const std::vector<std::string>& ids) {
  if (!IsBattleType(type)) return "";
  if (ids.size() > 4) return "最多可放置 4 个敌人";
  std::vector<std::string> checked;
  bool required = false;
  for (const auto& id : ids) {
    const auto* entry = EnemyCatalog::Default().Find(id);
    if (!entry) return "含有图册里没有的敌人";
    const auto problem = EnemyPlacementProblem(type, checked, *entry);
    if (!problem.empty()) return problem + "：" + entry->spec.name;
    checked.push_back(id);
    const auto tag = entry->spec.tag;
    if (type == LevelType::kNormalBattle ||
        (type == LevelType::kEliteBattle && tag == combat::EnemyTag::kElite) ||
        (type == LevelType::kBossBattle && tag == combat::EnemyTag::kBoss)) {
      required = true;
    }
  }
  if (required) return "";
  if (type == LevelType::kEliteBattle) return "至少需要 1 个精英怪";
  if (type == LevelType::kBossBattle) return "至少需要 1 个 Boss 怪";
  return "至少需要 1 个普通怪或杂鱼怪";
}

std::string DescribeAction(const combat::EnemySpec& spec) {
  const std::string attack = std::to_string(spec.value);
  const std::string special = std::to_string(spec.special_damage);
  std::string text;
  switch (spec.kind) {
    case combat::EnemyKind::kSlime:
    case combat::EnemyKind::kBat:
      text = "每回合攻击，造成 " + attack + " 点伤害";
      break;
    case combat::EnemyKind::kSlimeKing:
      text = "每回合攻击，造成 " + attack +
             " 点伤害；被击败后分裂成 " +
             std::to_string(spec.on_death.size()) + " 个普通史莱姆";
      break;
    case combat::EnemyKind::kShellback:
      text = "先获得 " + std::to_string(spec.block) + " 点护盾，再攻击 " +
             attack + " 点，交替行动。规划时生命不超过一半，改为反扑 " +
             std::to_string(spec.value + combat::kShellbackCounterBonus) +
             " 点。本轮已公布的意图不变。";
      break;
    case combat::EnemyKind::kOrc:
      text = "三回合一循环：攻击，造成 " + attack + " 点伤害；防御，获得 " +
             std::to_string(spec.block) + " 点护盾；重击，造成 " + special +
             " 点伤害" + (spec.special_stun > 0 ? "，扣血时使英雄眩晕" : "");
      break;
    case combat::EnemyKind::kSporeling:
      text = "每回合攻击，造成 " + attack + " 点伤害；也可能毒攻，造成 " +
             special + " 点伤害，打掉生命时使英雄中毒（2 回合攻击 -2）";
      break;
    case combat::EnemyKind::kDragon:
      text = "每回合攻击，造成 " + attack + " 点伤害；也可能火攻，造成 " +
             special + " 点伤害，扣血时烧毁藤甲并施加 " +
             std::to_string(combat::kFireBurnTurns) + " 回合灼烧";
      break;
  }
  if (spec.special_attacker && spec.kind != combat::EnemyKind::kOrc) {
    text += "。特殊攻击在意图里单独标出，用后冷却 2 回合，之后每回合 50% "
            "概率再次出现";
  }
  if (spec.flying) {
    text += "。飞行：每回合开局获得 " + std::to_string(spec.flying_layers) +
            " 层，每次受到攻击伤害减半并消耗 1 层；层数归零时飞行取消并"
            "眩晕（意图保留），只有猎网能清除飞行并取消意图";
  }
  return text;
}

}  // namespace sts::sandbox
