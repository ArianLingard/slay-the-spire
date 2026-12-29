// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "run/hero_roster.h"

#include <initializer_list>
#include <iterator>
#include <memory>

namespace sts::run {
namespace {

using combat::CardKind;
using combat::RelicCategory;
using gallery::CardEntry;

struct PresetHero {
  const char* name;
  const char* role;
  int max_hp;
  int energy;
  int deck_id;
  const char* deck_description;
  std::initializer_list<const char*> cards;
  std::unique_ptr<combat::Relic> (*starter_relic)();
  RelicCategory preferred_relic;
  const char* (*reward_reason)(const CardEntry&);
};

template <typename Relic>
std::unique_ptr<combat::Relic> NewRelic() {
  return std::make_unique<Relic>();
}

// Append new presets: positions are used by co-op and deck IDs by saves.
constexpr PresetHero kHeroes[] = {
    {"战士", "劈砍 / 重击 / 均衡", 80, 3, 1,
     "均衡的近战英雄，用劈砍和重击压制敌人。",
     {"strike", "strike", "strike", "strike", "defend", "defend",
      "defend", "defend", "cleave", "heavy_blade"},
     NewRelic<combat::MoltenBadge>, RelicCategory::kAttack,
     [](const CardEntry& card) {
       return card.kind == CardKind::kActive && card.cost >= 2
                  ? "高费主动牌" : "";
     }},
    {"护卫", "格挡 / 盾击 / 急救", 90, 3, 2,
     "以格挡、盾击和急救稳住战线。",
     {"strike", "strike", "strike", "strike", "defend", "defend",
      "defend", "defend", "shield_bash", "first_aid"},
     NewRelic<combat::EmberCharm>, RelicCategory::kDefense,
     [](const CardEntry& card) {
       return card.block > 0 || card.fortify > 0 ? "增强防御" : "";
     }},
    {"武者", "七伤拳 / 自在极意 / 蓄力", 70, 3, 3,
     "以七伤拳和自在极意正面迎敌，靠气沉丹田蓄力。",
     {"strike", "strike", "strike", "strike", "strike", "defend",
      "defend", "defend", "seven_wounds", "ultra_instinct"},
     NewRelic<combat::QiDanTian>, RelicCategory::kDraw,
     [](const CardEntry& card) {
       if (card.poison > 0 || card.refresh_hand || card.redraw_choice ||
           card.draw > 0) return "施毒或过牌";
       return card.kind == CardKind::kActive && card.cost <= 1
                  ? "低费主动牌" : "";
     }},
    {"法师", "冰冻 / 灼烧 / 全体攻击", 65, 3, 4,
     "以冰冻、灼烧和雷击控制全场。",
     {"strike", "strike", "strike", "defend", "defend", "defend",
      "defend", "frost", "spark", "lightning"},
     NewRelic<combat::StarCrystal>, RelicCategory::kEnergy,
     [](const CardEntry& card) {
       return card.kind == CardKind::kSkill || card.burn > 0 || card.freeze > 0
                  ? "配合星辉水晶" : "";
     }},
    {"猎人", "巫毒 / 回复 / 控场", 70, 3, 5,
     "用巫毒消耗敌人，靠茹毛饮血边打边回。",
     {"strike", "strike", "strike", "strike", "defend", "defend",
      "defend", "defend", "poisoned_blade", "blood_feast"},
     NewRelic<combat::ForestHeart>, RelicCategory::kHealth,
     [](const CardEntry& card) {
       if (card.heal > 0) return "恢复生命";
       return card.stun > 0 || card.freeze > 0 ? "眩晕或冰冻" : "";
     }},
};
static_assert(std::size(kHeroes) <= 9, "Co-op uses hero commands '1'..'9'");

bool HasSlot(int slot) {
  return slot >= 0 && slot < HeroSlotCount();
}

}  // namespace

int HeroSlotCount() { return static_cast<int>(std::size(kHeroes)); }

HeroTemplate HeroForSlot(int slot) {
  const auto& hero = kHeroes[HasSlot(slot) ? slot : 0];
  return {hero.name, hero.role, hero.max_hp, hero.energy, hero.deck_id, {}};
}

std::vector<gallery::DeckEntry> BuildPresetDecks() {
  std::vector<gallery::DeckEntry> decks;
  for (const auto& hero : kHeroes) {
    decks.push_back({hero.deck_id, hero.name, hero.deck_description,
                     {hero.cards.begin(), hero.cards.end()}});
  }
  return decks;
}

std::unique_ptr<combat::Relic> MakeStarterRelic(int slot) {
  return HasSlot(slot) ? kHeroes[slot].starter_relic() : nullptr;
}

const char* PresetRewardReason(int slot, const gallery::CardEntry& card) {
  return HasSlot(slot) ? kHeroes[slot].reward_reason(card) : "";
}

bool PrefersRelic(int slot, RelicCategory category) {
  return HasSlot(slot) && kHeroes[slot].preferred_relic == category;
}

}  // namespace sts::run
