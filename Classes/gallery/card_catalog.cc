// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "gallery/card_catalog.h"

#include <utility>

namespace sts::gallery {

namespace {

using combat::CardCondition;
using combat::CardKind;
using combat::TargetScope;

// The card face keeps a short line such as "4伤 冰冻"; the detail text adds
// the parenthetical explanation shown in the enlarged gallery preview.
std::vector<CardEntry> BuildEntries() {
  // id, kind, name, cost, short text, detail, damage, hits, block,
  // vulnerable, poison, draw, discard.
  std::vector<CardEntry> entries = {
      {"quick_step", CardKind::kSkill, "疾走", 0, "重抽 1 张牌",
       "重抽 1 张牌（选择一张手牌弃掉，再抽 1 张）"},
      {"frenzy", CardKind::kSkill, "狂袭", 1, "重抽所有手牌",
       "重抽所有手牌（弃掉当前手牌，再抽同样张数）"},
      {"strike", CardKind::kActive, "打击", 1, "6伤",
       "6伤（造成 6 点伤害）", 6},
      {"defend", CardKind::kPassive, "防御", 1, "5防",
       "5防（获得 5 点格挡；可对队友使用）", 0, 1, 5},
      {"frost", CardKind::kActive, "冰霜", 1, "4伤 冰冻",
       "4伤 冰冻（被打击的对象下一回合无法行动）", 4},
      {"spark", CardKind::kActive, "火花", 1, "4伤 灼烧",
       "4伤 灼烧（被打击的对象从下一回合开始，每回合自动扣 2 血，持续 2 "
       "回合）",
       4},
      {"poisoned_blade", CardKind::kActive, "巫毒", 1, "2伤×n 中毒",
       "2伤×n 中毒（对所有敌人各造成 2 点伤害，并使他们中毒：每回合攻击"
       "伤害 -2，持续 2 回合）", 2},
      {"first_aid", CardKind::kSkill, "急救", 1, "回4血",
       "回4血（恢复 4 点生命；可对队友使用）"},
      {"heavy_blade", CardKind::kActive, "重击", 2, "8伤 眩晕",
       "8伤 眩晕（被打击对象下一回合若被打击，每次多扣 2 血）", 8},
      {"cleave", CardKind::kActive, "劈砍", 2, "6伤×2",
       "6伤×2（同时击打被选中的对象，以及其身后的一个对象）", 6},
      {"shield_bash", CardKind::kActive, "盾击", 2, "8防 4伤",
       "8防 4伤（获得 8 点格挡，并造成 4 点伤害）", 4, 1, 8},
      {"lightning", CardKind::kActive, "雷击", 2, "4伤×n",
       "4伤×n（同时击打所有对象）", 4},
      {"seven_wounds", CardKind::kActive, "七伤拳", 2, "12伤 自伤4",
       "12伤 自伤4（造成 12 点伤害，自身失去 4 点生命）", 12},
      {"iron_wall", CardKind::kPassive, "铜墙铁壁", 3, "20防 固守",
       "20防 固守（获得 20 点格挡，下回合保留剩余格挡，仅禁用红色主动牌）", 0, 1, 20},
      {"regroup", CardKind::kSkill, "重整旗鼓", 1, "清除负面状态",
       "清除负面状态（取消目标所有负面状态；可对队友使用）"},
      {"focus", CardKind::kActive, "全神贯注", 3, "9伤 专注",
       "9伤 专注（造成 9 点伤害；接下来 2 回合伤害 +3）", 9},
      {"ultra_instinct", CardKind::kPassive, "自在极意", 2, "5防 心流",
       "5防 心流（需要本回合还有能量留存：打出后至少剩 1 点能量；获得 5 点"
       "格挡；若此回合不再行动，则下一回合 100% 闪避第一次攻击）",
       0, 1, 5},
      {"rattan_armor", CardKind::kConsumable, "藤甲", 2, "10防 荆棘",
       "10防 荆棘（获得 10 点格挡；被击打时对攻击者造成 2 点伤害；遇到火属性"
       "攻击并扣血时脱落；使用后消耗）",
       0, 1, 10},
      {"adrenaline", CardKind::kConsumable, "肾上腺素", 0, "回满能量",
       "回满能量（能量恢复到上限；使用后消耗）"},
      {"hunting_net", CardKind::kConsumable, "猎网", 1, "清除飞行状态",
       "清除飞行状态（清空所有飞行怪的飞行层数，使它们眩晕并打断当前意图；"
       "使用后消耗）"},
      {"blood_feast", CardKind::kActive, "茹毛饮血", 2, "4伤 回4血 回1能量",
       "4伤 回4血 回1能量（造成 4 点伤害，恢复 4 点生命，获得 1 点能量）",
       4},
      {"golden_bell", CardKind::kConsumable, "金钟罩", 3, "无敌",
       "无敌（下一回合内无视所有伤害；使用后消耗）"},
      {"impact", CardKind::kActive, "冲击", 1, "手牌数×2伤",
       "对选定敌人造成出牌前手牌数 × 2 点伤害，包含本牌。", 2},
      {"last_stand", CardKind::kActive, "背水一战", 1, "6伤 低血12伤",
       "对选定敌人造成 6 点伤害。生命低于上限的 20% 时改为 12 点。", 6},
      {"revenge", CardKind::kActive, "复仇", 2, "上轮失血转伤",
       "对选定敌人造成等于上回合实际失血总量的伤害。首回合为 0。"},
      {"blood_pact", CardKind::kConsumable, "血之契约", 2, "回复上轮失血",
       "恢复上回合实际失去的全部生命，不超过生命上限。首回合为 0，使用后消耗。"},
  };
  // Effects that do not fit the numeric columns above are attached by id,
  // which keeps the table readable.
  for (CardEntry& entry : entries) {
    if (entry.id == "impact") {
      entry.scaling = combat::CardScaling::kHandSize;
    } else if (entry.id == "last_stand") {
      entry.scaling = combat::CardScaling::kLowHp;
    } else if (entry.id == "revenge" || entry.id == "blood_pact") {
      entry.scaling = combat::CardScaling::kPreviousLoss;
    } else if (entry.id == "quick_step") {
      entry.redraw_choice = true;
    } else if (entry.id == "frenzy") {
      entry.refresh_hand = true;
    } else if (entry.id == "frost") {
      entry.freeze = 1;
    } else if (entry.id == "spark") {
      entry.burn = 2;
      entry.fire = true;
    } else if (entry.id == "poisoned_blade") {
      entry.poison = 2;
      entry.scope = TargetScope::kAllEnemies;
    } else if (entry.id == "first_aid") {
      entry.heal = 4;
    } else if (entry.id == "heavy_blade") {
      entry.stun = 1;
    } else if (entry.id == "cleave") {
      entry.scope = TargetScope::kTargetAndBehind;
    } else if (entry.id == "lightning") {
      entry.scope = TargetScope::kAllEnemies;
    } else if (entry.id == "seven_wounds") {
      entry.self_damage = 4;
    } else if (entry.id == "iron_wall") {
      entry.fortify = 1;
    } else if (entry.id == "regroup") {
      entry.purify = true;
    } else if (entry.id == "focus") {
      entry.focus = 2;
    } else if (entry.id == "ultra_instinct") {
      entry.flow = true;
      entry.requires_spare_energy = true;
    } else if (entry.id == "rattan_armor") {
      entry.thorn_armor = 2;
    } else if (entry.id == "adrenaline") {
      entry.refill_energy = true;
    } else if (entry.id == "hunting_net") {
      entry.break_flying = true;
      entry.scope = TargetScope::kAllEnemies;
    } else if (entry.id == "blood_feast") {
      entry.heal = 4;
      entry.energy_gain = 1;
    } else if (entry.id == "golden_bell") {
      entry.invincible = true;
    }
    if (entry.id == "defend" || entry.id == "first_aid" ||
        entry.id == "regroup") {
      entry.ally_target = true;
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
  spec.description = entry.description;
  spec.note = entry.detail;
  spec.burn = entry.burn;
  spec.freeze = entry.freeze;
  spec.stun = entry.stun;
  spec.fortify = entry.fortify;
  spec.focus = entry.focus;
  spec.flow = entry.flow;
  spec.heal = entry.heal;
  spec.self_damage = entry.self_damage;
  spec.thorn_armor = entry.thorn_armor;
  spec.purify = entry.purify;
  spec.refill_energy = entry.refill_energy;
  spec.refresh_hand = entry.refresh_hand;
  spec.redraw_choice = entry.redraw_choice;
  spec.fire = entry.fire;
  spec.break_flying = entry.break_flying;
  spec.energy_gain = entry.energy_gain;
  spec.invincible = entry.invincible;
  spec.ally_target = entry.ally_target;
  spec.requires_spare_energy = entry.requires_spare_energy;
  spec.scaling = entry.scaling;
  return spec;
}

}  // namespace sts::gallery
