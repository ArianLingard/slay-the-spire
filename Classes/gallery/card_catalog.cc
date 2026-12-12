// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "gallery/card_catalog.h"

#include <utility>

namespace sts::gallery {

namespace {

using combat::CardKind;

// The display text is kept short enough for the card face; the full wording
// lives in the detail text of the preview.
std::vector<CardEntry> BuildEntries() {
  return {
      {"strike", CardKind::kAttack, "打击", 1, "造成 6 点伤害。",
       "造成 6 点伤害。"},
      {"defend", CardKind::kSkill, "防御", 1, "获得 5 点格挡。",
       "获得 5 点格挡。"},
      {"heavy_blade", CardKind::kAttack, "重击", 2, "造成 14 点伤害。",
       "造成 14 点伤害。"},
      {"shield_bash", CardKind::kAttack, "盾击", 1,
       "造成 8 伤害，获得 5 格挡。", "造成 8 点伤害，并获得 5 点格挡。"},
      {"cleave", CardKind::kAttack, "劈砍", 1, "对所有敌人造成 9 伤害。",
       "对所有敌人造成 9 点伤害。"},
      {"iron_wall", CardKind::kSkill, "铁壁", 2, "获得 14 点格挡。",
       "获得 14 点格挡。"},
      {"thorn_armor", CardKind::kSkill, "荆棘甲", 1, "获得 4 格挡，反伤 4。",
       "获得 4 点格挡；本回合受到攻击时，对攻击者造成 4 点伤害。"},
      {"shield_wall", CardKind::kSkill, "盾墙", 1, "获得 8 格挡；技能后 +4。",
       "获得 8 点格挡；若本回合已打出过技能牌，额外获得 4 点格挡。"},
      {"vow_strike", CardKind::kAttack, "誓约斩", 1,
       "造成 7 伤害；目标血高 +3。",
       "造成 7 点伤害；若目标的生命值高于你，额外造成 3 点伤害。"},
      {"guard_stance", CardKind::kSkill, "守护姿态", 1,
       "获得 6 格挡；受伤 -2。",
       "获得 6 点格挡；本回合下一次受到的伤害减少 2 点。"},
      {"holy_shield", CardKind::kSkill, "圣盾", 2, "获得 16 点格挡。",
       "获得 16 点格挡。"},
      {"twin_shot", CardKind::kAttack, "双射", 1, "造成 4 点伤害，两次。",
       "造成 4 点伤害，两次。"},
      {"combo_shot", CardKind::kAttack, "连击", 1,
       "造成 5 伤害；攻击后 +3。",
       "造成 5 点伤害；若本回合已打出过攻击牌，再造成 3 点伤害。"},
      {"evasion", CardKind::kSkill, "闪避", 1, "获得 5 格挡；受击时翻倍。",
       "获得 5 点格挡；本回合下一次受到攻击时，格挡值翻倍。"},
      {"precise_shot", CardKind::kAttack, "精准", 2, "造成 16 点伤害。",
       "造成 16 点伤害。"},
      {"spark", CardKind::kAttack, "火花", 1, "造成 5 点伤害。",
       "造成 5 点伤害。"},
      {"fireball", CardKind::kAttack, "火球", 2, "造成 18 点伤害。",
       "造成 18 点伤害。"},
      {"ice_shield", CardKind::kSkill, "冰盾", 1,
       "获得 6 格挡；攻击者虚弱。", "获得 6 点格挡；对攻击者施加 1 层虚弱。"},
      {"arcane_blast", CardKind::kAttack, "奥术冲击", 1,
       "造成 8 伤害；有技能则抽 1。",
       "造成 8 点伤害；若手牌中还有技能牌，抽 1 张牌。"},
      {"poisoned_blade", CardKind::kAttack, "毒刃", 1,
       "造成 4 伤害；中毒 2 层。", "造成 4 点伤害；施加 2 层中毒。"},
      {"quick_step", CardKind::kSkill, "疾走", 1, "获得 7 格挡；抽 1 张牌。",
       "获得 7 点格挡；抽 1 张牌。"},
  };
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

}  // namespace sts::gallery
