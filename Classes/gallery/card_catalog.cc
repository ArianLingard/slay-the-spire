// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "gallery/card_catalog.h"

#include <utility>

namespace sts::gallery {

namespace {

using combat::CardCondition;
using combat::CardKind;
using combat::TargetScope;

// The display text is kept short enough for the card face; the full wording
// lives in the detail text of the preview.
std::vector<CardEntry> BuildEntries() {
  // id, kind, name, cost, description, detail, damage, hits, block,
  // vulnerable, poison, draw, discard, condition, bonus damage, bonus block,
  // bonus draw.
  std::vector<CardEntry> entries = {
      {"strike", CardKind::kAttack, "打击", 1, "造成 6 点伤害。",
       "造成 6 点伤害。", 6, 1, 0, 0, 0, 0, 0},
      {"defend", CardKind::kSkill, "防御", 1, "获得 5 点格挡。",
       "获得 5 点格挡。", 0, 1, 5, 0, 0, 0, 0},
      {"heavy_blade", CardKind::kAttack, "重击", 2, "造成 8 伤害；2 层易伤。",
       "造成 8 点伤害；施加 2 层易伤。", 8, 1, 0, 2, 0, 0, 0},
      {"shield_bash", CardKind::kAttack, "盾击", 1,
       "造成 4 伤害，获得 4 格挡。", "造成 4 点伤害，并获得 4 点格挡。", 4,
       1, 4, 0, 0, 0, 0},
      {"cleave", CardKind::kAttack, "劈砍", 1, "对所有敌人造成 9 伤害。",
       "对所有敌人造成 9 点伤害。", 9, 1, 0, 0, 0, 0, 0},
      {"iron_wall", CardKind::kSkill, "铁壁", 2, "获得 14 点格挡。",
       "获得 14 点格挡。", 0, 1, 14, 0, 0, 0, 0},
      {"thorn_armor", CardKind::kSkill, "荆棘甲", 1, "获得 4 格挡，反伤 4。",
       "获得 4 点格挡；本回合受到攻击时，对攻击者造成 4 点伤害。", 0, 1, 4,
       0, 0, 0, 0},
      {"shield_wall", CardKind::kSkill, "盾墙", 1, "获得 8 格挡；技能后 +4。",
       "获得 8 点格挡；若本回合已打出过技能牌，额外获得 4 点格挡。", 0, 1,
       8, 0, 0, 0, 0, CardCondition::kSkillPlayedThisTurn, 0, 4, 0},
      {"vow_strike", CardKind::kAttack, "誓约斩", 1,
       "造成 7 伤害；目标血高 +3。",
       "造成 7 点伤害；若目标的生命值高于你，额外造成 3 点伤害。", 7, 1, 0,
       0, 0, 0, 0, CardCondition::kTargetHpAboveHero, 3, 0, 0},
      {"guard_stance", CardKind::kSkill, "守护姿态", 1,
       "获得 6 格挡；受伤 -2。",
       "获得 6 点格挡；本回合下一次受到的伤害减少 2 点。", 0, 1, 6, 0, 0, 0,
       0},
      {"holy_shield", CardKind::kSkill, "圣盾", 2, "获得 16 点格挡。",
       "获得 16 点格挡。", 0, 1, 16, 0, 0, 0, 0},
      {"twin_shot", CardKind::kAttack, "双射", 1, "造成 2 伤害两次；抽 1。",
       "造成 2 点伤害，两次；抽 1 张牌。", 2, 2, 0, 0, 0, 1, 0},
      {"combo_shot", CardKind::kAttack, "连击", 1,
       "造成 5 伤害；攻击后 +3。",
       "造成 5 点伤害；若本回合已打出过攻击牌，再造成 3 点伤害。", 5, 1, 0,
       0, 0, 0, 0, CardCondition::kAttackPlayedThisTurn, 3, 0, 0},
      {"evasion", CardKind::kSkill, "闪避", 1, "获得 5 格挡；受击时翻倍。",
       "获得 5 点格挡；本回合下一次受到攻击时，格挡值翻倍。", 0, 1, 5, 0, 0,
       0, 0},
      {"precise_shot", CardKind::kAttack, "精准", 2, "造成 16 点伤害。",
       "造成 16 点伤害。", 16, 1, 0, 0, 0, 0, 0},
      {"spark", CardKind::kAttack, "火花", 1, "造成 4 伤害；1 层易伤。",
       "造成 4 点伤害；施加 1 层易伤。", 4, 1, 0, 1, 0, 0, 0},
      {"fireball", CardKind::kAttack, "火球", 2, "造成 18 点伤害。",
       "造成 18 点伤害。", 18, 1, 0, 0, 0, 0, 0},
      {"ice_shield", CardKind::kSkill, "冰盾", 1,
       "获得 6 格挡；攻击者虚弱。", "获得 6 点格挡；对攻击者施加 1 层虚弱。", 0,
       1, 6, 0, 0, 0, 0},
      {"arcane_blast", CardKind::kAttack, "奥术冲击", 1,
       "造成 8 伤害；有技能则抽 1。",
       "造成 8 点伤害；若手牌中还有技能牌，抽 1 张牌。", 8, 1, 0, 0, 0, 0,
       0, CardCondition::kHandHasSkill, 0, 0, 1},
      {"poisoned_blade", CardKind::kAttack, "毒刃", 1,
       "造成 3 伤害；中毒 2 层。", "造成 3 点伤害；施加 2 层中毒。", 3, 1, 0,
       0, 2, 0, 0},
      {"quick_step", CardKind::kSkill, "疾走", 0, "抽 1 张牌，随机弃 1 张。",
       "抽 1 张牌，然后随机弃 1 张牌。", 0, 1, 0, 0, 0, 1, 1},
  };
  // Effects that do not fit the numeric columns above are attached by id,
  // which keeps the table readable.
  for (CardEntry& entry : entries) {
    if (entry.id == "cleave") {
      entry.scope = TargetScope::kAllEnemies;
    } else if (entry.id == "thorn_armor") {
      entry.turn_thorns = 4;
    } else if (entry.id == "guard_stance") {
      entry.damage_reduction = 2;
    } else if (entry.id == "evasion") {
      entry.evasion = 1;
    } else if (entry.id == "ice_shield") {
      entry.weak_retaliation = 1;
    }
  }
  return entries;
}

}  // namespace

CardCatalog::CardCatalog(std::vector<CardEntry> entries)
    : entries_(std::move(entries)) {}

const CardCatalog& CardCatalog::Default() {
  // Allocated once and never freed, so no static destructor runs.
  static const CardCatalog* catalog = new CardCatalog(BuildEntries());
  return *catalog;
}

const CardEntry* CardCatalog::Find(const std::string& id) const {
  for (const CardEntry& entry : entries_) {
    if (entry.id == id) {
      return &entry;
    }
  }
  return nullptr;
}

combat::CardSpec ToCardSpec(const CardEntry& entry) {
  combat::CardSpec spec;
  spec.kind = entry.kind;
  spec.name = entry.name;
  spec.cost = entry.cost;
  spec.damage = entry.damage;
  spec.hits = entry.hits;
  spec.block = entry.block;
  spec.vulnerable = entry.vulnerable;
  spec.poison = entry.poison;
  spec.draw = entry.draw;
  spec.discard = entry.discard;
  spec.condition = entry.condition;
  spec.bonus_damage = entry.bonus_damage;
  spec.bonus_block = entry.bonus_block;
  spec.bonus_draw = entry.bonus_draw;
  spec.scope = entry.scope;
  spec.turn_thorns = entry.turn_thorns;
  spec.damage_reduction = entry.damage_reduction;
  spec.evasion = entry.evasion;
  spec.weak_retaliation = entry.weak_retaliation;
  return spec;
}

}  // namespace sts::gallery
