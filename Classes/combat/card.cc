// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/card.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

namespace sts::combat {

Card::Card(std::string name, int cost, CardKind kind, TargetSide target)
    : name_(std::move(name)),
      cost_(std::max(0, cost)),
      kind_(kind),
      target_(target) {}

AttackCard::AttackCard(std::string name, int cost, int damage)
    : Card(std::move(name), cost, CardKind::kAttack, TargetSide::kEnemy),
      damage_(std::max(0, damage)) {}

void AttackCard::Play(Hero& hero, Combatant& target, BattleLog& log) const {
  const DamageResult result = target.TakeDamage(damage_);
  log.Add(hero.name() + " 使用「" + name() + "」，对 " + target.name() +
          " 造成 " + std::to_string(damage_) + " 点伤害（护盾吸收 " +
          std::to_string(result.blocked) + "，损失生命 " +
          std::to_string(result.hp_lost) + "）");
}

std::string AttackCard::Description() const {
  return "造成 " + std::to_string(damage_) + " 点伤害";
}

DefendCard::DefendCard(std::string name, int cost, int block)
    : Card(std::move(name), cost, CardKind::kSkill, TargetSide::kHero),
      block_(std::max(0, block)) {}

void DefendCard::Play(Hero& hero, Combatant& /*target*/,
                      BattleLog& log) const {
  hero.GainBlock(block_);
  log.Add(hero.name() + " 使用「" + name() + "」，获得 " +
          std::to_string(block_) + " 点护盾（当前护盾 " +
          std::to_string(hero.block()) + "）");
}

std::string DefendCard::Description() const {
  return "获得 " + std::to_string(block_) + " 点护盾";
}

std::unique_ptr<Card> MakeCard(const CardSpec& spec) {
  switch (spec.kind) {
    case CardKind::kAttack:
      return std::make_unique<AttackCard>(spec.name, spec.cost, spec.value);
    case CardKind::kSkill:
      return std::make_unique<DefendCard>(spec.name, spec.cost, spec.value);
  }
  return nullptr;
}

}  // namespace sts::combat
