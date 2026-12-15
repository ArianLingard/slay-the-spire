// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/relic.h"

#include <string>

namespace sts::combat
{

// 没有开战效果的遗物默认不执行操作
void Relic::OnBattleStart(Hero &, BattleLog &)
{
}

// 余烬护符的基础信息
const RelicInfo EmberCharm::kInfo{RelicId::kEmberCharm,
                                  RelicCategory::kDefense,
                                  RelicRarity::kCommon,
                                  "余烬护符",
                                  "战斗开始时获得5点基础护盾",
                                  true,
                                  10};

// 返回共享的遗物信息
const RelicInfo &EmberCharm::info() const
{
    return kInfo;
}

// 从遗物信息中读取名称
const std::string &Relic::Name() const
{
    return info().name;
}

// 从遗物信息中读取效果说明
const std::string &Relic::Description() const
{
    return info().description;
}

// 战斗开始时增加护盾
void EmberCharm::OnBattleStart(Hero &hero, BattleLog &log)
{
    const int block_before = hero.block();

    hero.GainBlock(5);

    // 敏捷和脆弱会影响实际获得的护盾
    const int gained = hero.block() - block_before;

    log.Add("[遗物] " + Name() + "：获得" + std::to_string(gained) +
            "点护盾（当前" + std::to_string(hero.block()) + "）");
}

const RelicInfo MoltenBadge::kInfo{
    RelicId::kMoltenBadge, RelicCategory::kDefense, RelicRarity::kCommon,
    "熔火徽章", "每回合首次打出主动牌时获得2点基础护盾", true, 10};

const RelicInfo& MoltenBadge::info() const {
  return kInfo;
}

void MoltenBadge::OnTurnStart(Hero&, BattleLog&) {
  used_ = false;
}

const RelicInfo VenomFang::kInfo{
    RelicId::kVenomFang, RelicCategory::kAttack, RelicRarity::kCommon,
    "淬毒獠牙", "每回合首次成功施毒时，给第一个中毒的存活敌人额外施加1层中毒", true, 10};

const RelicInfo& VenomFang::info() const {
  return kInfo;
}

void VenomFang::OnTurnStart(Hero&, BattleLog&) {
  used_ = false;
}

const RelicInfo StarCrystal::kInfo{
    RelicId::kStarCrystal, RelicCategory::kEnergy, RelicRarity::kCommon,
    "星辉水晶", "每场首次打出技能牌或施加冰冻、灼烧时获得1点能量", true, 10};

const RelicInfo& StarCrystal::info() const {
  return kInfo;
}

void StarCrystal::OnBattleStart(Hero&, BattleLog&) {
  used_ = false;
}

const RelicInfo ForestHeart::kInfo{
    RelicId::kForestHeart, RelicCategory::kHealth, RelicRarity::kCommon,
    "森林之心", "战斗胜利时恢复3点生命", true, 10};

const RelicInfo& ForestHeart::info() const {
  return kInfo;
}

void MoltenBadge::OnCardPlayed(const RelicCardEvent& event, Hero& hero,
                               BattleLog& log) {
  if (used_ || event.kind != CardKind::kActive) return;
  used_ = true;
  const int before = hero.block();
  hero.GainBlock(2);
  log.Add("[遗物] " + Name() + "：获得" +
          std::to_string(hero.block() - before) + "点护盾（当前" +
          std::to_string(hero.block()) + "）");
}

void VenomFang::OnCardPlayed(const RelicCardEvent& event, Hero&,
                             BattleLog& log) {
  if (used_ || !event.poisoned || !event.poisoned->IsAlive()) return;
  used_ = true;
  event.poisoned->AddPoison(1);
  log.Add("[遗物] " + Name() + "：" + event.poisoned->name() +
          "额外中毒1层（当前" + std::to_string(event.poisoned->poison()) +
          "层）");
}

void StarCrystal::OnCardPlayed(const RelicCardEvent& event, Hero& hero,
                               BattleLog& log) {
  if (used_ || (event.kind != CardKind::kSkill && !event.applied_element)) {
    return;
  }
  used_ = true;
  hero.GainEnergy(1);
  log.Add("[遗物] " + Name() + "：获得1点能量（当前" +
          std::to_string(hero.energy()) + "）");
}

void ForestHeart::OnBattleWon(Hero& hero, BattleLog& log) {
  const int healed = hero.Heal(3);
  log.Add("[遗物] " + Name() + "：恢复" + std::to_string(healed) +
          "点生命（当前" + std::to_string(hero.hp()) + "/" +
          std::to_string(hero.max_hp()) + "）");
}

} // namespace sts::combat