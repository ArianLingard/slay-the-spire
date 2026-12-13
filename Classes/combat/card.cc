// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/card.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "combat/deck.h"

namespace sts::combat {

Card::Card(std::string name, int cost, CardKind kind, TargetSide target)
    : name_(std::move(name)),
      cost_(std::max(0, cost)),
      kind_(kind),
      target_(target) {}

AttackCard::AttackCard(std::string name, int cost, int damage)
    : Card(std::move(name), cost, CardKind::kAttack, TargetSide::kEnemy),
      damage_(std::max(0, damage)) {}

void AttackCard::Play(Hero& hero, Combatant& target, Deck& /*deck*/,
                      BattleLog& log) const {
  const DamageResult result = target.TakeDamage(damage_);
  log.Add(hero.name() + " 使用「" + name() + "」，对 " + target.name() +
          " 造成 " + std::to_string(result.damage) + " 点伤害（护盾吸收 " +
          std::to_string(result.blocked) + "，损失生命 " +
          std::to_string(result.hp_lost) + "）");
}

std::string AttackCard::Description() const {
  return "造成 " + std::to_string(damage_) + " 点伤害";
}

DefendCard::DefendCard(std::string name, int cost, int block)
    : Card(std::move(name), cost, CardKind::kSkill, TargetSide::kHero),
      block_(std::max(0, block)) {}

void DefendCard::Play(Hero& hero, Combatant& /*target*/, Deck& /*deck*/,
                      BattleLog& log) const {
  hero.GainBlock(block_);
  log.Add(hero.name() + " 使用「" + name() + "」，获得 " +
          std::to_string(block_) + " 点护盾（当前护盾 " +
          std::to_string(hero.block()) + "）");
}

std::string DefendCard::Description() const {
  return "获得 " + std::to_string(block_) + " 点护盾";
}

EffectCard::EffectCard(std::string name, int cost, CardKind kind, int damage,
                       int hits, int block, int vulnerable, int poison,
                       int draw, int discard)
    : Card(std::move(name), cost, kind,
           kind == CardKind::kAttack ? TargetSide::kEnemy : TargetSide::kHero),
      damage_(std::max(0, damage)),
      hits_(std::max(1, hits)),
      block_(std::max(0, block)),
      vulnerable_(std::max(0, vulnerable)),
      poison_(std::max(0, poison)),
      draw_(std::max(0, draw)),
      discard_(std::max(0, discard)) {}

void EffectCard::Play(Hero& hero, Combatant& target, Deck& deck,
                      BattleLog& log) const {
  if (damage_ > 0 && target.IsAlive()) {
    int total = 0;
    int blocked = 0;
    int hp_lost = 0;
    int hits_done = 0;
    for (int i = 0; i < hits_ && target.IsAlive(); ++i) {
      const DamageResult result = target.TakeDamage(damage_);
      total += result.damage;
      blocked += result.blocked;
      hp_lost += result.hp_lost;
      ++hits_done;
    }
    std::string line = hero.name() + " 使用「" + name() + "」，对 " +
                       target.name() + " 造成 " + std::to_string(total) +
                       " 点伤害";
    if (hits_ > 1) {
      line += "（" + std::to_string(hits_done) + " 次）";
    }
    line += "（护盾吸收 " + std::to_string(blocked) + "，损失生命 " +
            std::to_string(hp_lost) + "）";
    log.Add(line);
  }
  if (block_ > 0) {
    hero.GainBlock(block_);
    log.Add(hero.name() + " 使用「" + name() + "」，获得 " +
            std::to_string(block_) + " 点护盾（当前护盾 " +
            std::to_string(hero.block()) + "）");
  }
  if (vulnerable_ > 0 && target.IsAlive()) {
    target.AddVulnerable(vulnerable_);
    log.Add(target.name() + " 获得 " + std::to_string(vulnerable_) +
            " 层易伤（当前 " + std::to_string(target.vulnerable()) + " 层）");
  }
  if (poison_ > 0 && target.IsAlive()) {
    target.AddPoison(poison_);
    log.Add(target.name() + " 获得 " + std::to_string(poison_) +
            " 层中毒（当前 " + std::to_string(target.poison()) + " 层）");
  }
  if (draw_ > 0) {
    const int drawn = deck.Draw(draw_);
    log.Add(hero.name() + " 抽了 " + std::to_string(drawn) + " 张牌");
  }
  if (discard_ > 0) {
    const std::vector<std::string> names = deck.DiscardRandom(discard_);
    if (names.empty()) {
      log.Add(hero.name() + " 没有可弃的牌");
    } else {
      std::string joined;
      for (const std::string& card_name : names) {
        if (!joined.empty()) {
          joined += "、";
        }
        joined += card_name;
      }
      log.Add(hero.name() + " 弃掉了「" + joined + "」");
    }
  }
}

std::string EffectCard::Description() const {
  std::string text;
  if (damage_ > 0) {
    text = "造成 " + std::to_string(damage_) + " 点伤害";
    if (hits_ > 1) {
      text += "，" + std::to_string(hits_) + " 次";
    }
  }
  auto append = [&text](const std::string& part) {
    if (!text.empty()) {
      text += "；";
    }
    text += part;
  };
  if (block_ > 0) {
    append("获得 " + std::to_string(block_) + " 点护盾");
  }
  if (vulnerable_ > 0) {
    append("施加 " + std::to_string(vulnerable_) + " 层易伤");
  }
  if (poison_ > 0) {
    append("施加 " + std::to_string(poison_) + " 层中毒");
  }
  if (draw_ > 0) {
    append("抽 " + std::to_string(draw_) + " 张牌");
  }
  if (discard_ > 0) {
    append("随机弃 " + std::to_string(discard_) + " 张牌");
  }
  return text;
}

std::unique_ptr<Card> MakeCard(const CardSpec& spec) {
  const int hits = std::max(1, spec.hits);
  const bool plain_attack = spec.kind == CardKind::kAttack && hits == 1 &&
                            spec.block == 0 && spec.vulnerable == 0 &&
                            spec.poison == 0 && spec.draw == 0 &&
                            spec.discard == 0;
  if (plain_attack) {
    return std::make_unique<AttackCard>(spec.name, spec.cost, spec.damage);
  }
  const bool plain_skill = spec.kind == CardKind::kSkill && spec.damage == 0 &&
                           hits == 1 && spec.vulnerable == 0 &&
                           spec.poison == 0 && spec.draw == 0 &&
                           spec.discard == 0;
  if (plain_skill) {
    return std::make_unique<DefendCard>(spec.name, spec.cost, spec.block);
  }
  return std::make_unique<EffectCard>(
      spec.name, spec.cost, spec.kind, spec.damage, hits, spec.block,
      spec.vulnerable, spec.poison, spec.draw, spec.discard);
}

}  // namespace sts::combat
