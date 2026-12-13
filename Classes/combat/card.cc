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

namespace {

// Whether the card's condition holds right now. The card being played has
// already left the hand, so it never satisfies its own hand condition.
bool ConditionMet(CardCondition condition, const Hero& hero,
                  const Combatant& target, const Deck& deck,
                  const CardPlayContext& context) {
  switch (condition) {
    case CardCondition::kNone:
      return true;
    case CardCondition::kTargetHpAboveHero:
      return target.hp() > hero.hp();
    case CardCondition::kAttackPlayedThisTurn:
      return context.attacks_played_this_turn > 0;
    case CardCondition::kSkillPlayedThisTurn:
      return context.skills_played_this_turn > 0;
    case CardCondition::kHandHasSkill:
      for (const std::unique_ptr<Card>& card : deck.hand()) {
        if (card->kind() == CardKind::kSkill) {
          return true;
        }
      }
      return false;
  }
  return false;
}

// The condition wording used by Description(), without the leading "若".
std::string ConditionText(CardCondition condition) {
  switch (condition) {
    case CardCondition::kNone:
      return "";
    case CardCondition::kTargetHpAboveHero:
      return "目标生命高于你";
    case CardCondition::kAttackPlayedThisTurn:
      return "本回合已打出过攻击牌";
    case CardCondition::kSkillPlayedThisTurn:
      return "本回合已打出过技能牌";
    case CardCondition::kHandHasSkill:
      return "手牌中有技能牌";
  }
  return "";
}

}  // namespace

Card::Card(std::string name, int cost, CardKind kind, TargetSide target,
           TargetScope scope)
    : name_(std::move(name)),
      cost_(std::max(0, cost)),
      kind_(kind),
      target_(target),
      scope_(scope) {}

AttackCard::AttackCard(std::string name, int cost, int damage)
    : Card(std::move(name), cost, CardKind::kAttack, TargetSide::kEnemy,
           TargetScope::kSingle),
      damage_(std::max(0, damage)) {}

void AttackCard::Play(Hero& hero, const std::vector<Combatant*>& targets,
                      Deck& /*deck*/, BattleLog& log,
                      const CardPlayContext& /*context*/) const {
  if (targets.empty() || targets.front() == nullptr) {
    return;
  }
  Combatant& target = *targets.front();
  const DamageResult result = target.TakeAttackDamage(damage_, hero);
  std::string line = hero.name() + " 使用「" + name() + "」，对 " +
                     target.name() + " 造成 " +
                     std::to_string(result.damage) + " 点伤害（护盾吸收 " +
                     std::to_string(result.blocked) + "，损失生命 " +
                     std::to_string(result.hp_lost);
  if (result.thorns > 0) {
    line += "；反伤 " + std::to_string(result.thorns) +
            " 点，攻击者护盾吸收 " +
            std::to_string(result.thorns_blocked) + "，损失生命 " +
            std::to_string(result.thorns_hp_lost);
  }
  if (result.weak_applied > 0) {
    line += "；攻击者获得 " + std::to_string(result.weak_applied) + " 层虚弱";
  }
  line += "）";
  log.Add(line);
}

std::string AttackCard::Description() const {
  return "造成 " + std::to_string(damage_) + " 点伤害";
}

DefendCard::DefendCard(std::string name, int cost, int block)
    : Card(std::move(name), cost, CardKind::kSkill, TargetSide::kHero,
           TargetScope::kSingle),
      block_(std::max(0, block)) {}

void DefendCard::Play(Hero& hero,
                      const std::vector<Combatant*>& /*targets*/,
                      Deck& /*deck*/, BattleLog& log,
                      const CardPlayContext& /*context*/) const {
  const int before = hero.block();
  hero.GainBlock(block_);
  log.Add(hero.name() + " 使用「" + name() + "」，获得 " +
          std::to_string(hero.block() - before) + " 点护盾（当前护盾 " +
          std::to_string(hero.block()) + "）");
}

std::string DefendCard::Description() const {
  return "获得 " + std::to_string(block_) + " 点护盾";
}

EffectCard::EffectCard(std::string name, int cost, CardKind kind, int damage,
                       int hits, int block, int vulnerable, int poison,
                       int draw, int discard, CardCondition condition,
                       int bonus_damage, int bonus_block, int bonus_draw,
                       TargetScope scope, int turn_thorns,
                       int damage_reduction, int evasion,
                       int weak_retaliation)
    : Card(std::move(name), cost, kind,
           kind == CardKind::kAttack ? TargetSide::kEnemy : TargetSide::kHero,
           scope),
      damage_(std::max(0, damage)),
      hits_(std::max(1, hits)),
      block_(std::max(0, block)),
      vulnerable_(std::max(0, vulnerable)),
      poison_(std::max(0, poison)),
      draw_(std::max(0, draw)),
      discard_(std::max(0, discard)),
      condition_(condition),
      bonus_damage_(std::max(0, bonus_damage)),
      bonus_block_(std::max(0, bonus_block)),
      bonus_draw_(std::max(0, bonus_draw)),
      turn_thorns_(std::max(0, turn_thorns)),
      damage_reduction_(std::max(0, damage_reduction)),
      evasion_(std::max(0, evasion)),
      weak_retaliation_(std::max(0, weak_retaliation)) {}

void EffectCard::Play(Hero& hero, const std::vector<Combatant*>& targets,
                      Deck& deck, BattleLog& log,
                      const CardPlayContext& context) const {
  // Conditions are evaluated against the enemy the player picked. A
  // multi-target card applies the same bonus to every target.
  Combatant* primary = targets.empty() ? &hero : targets.front();
  const bool bonus =
      primary != nullptr && condition_ != CardCondition::kNone &&
      ConditionMet(condition_, hero, *primary, deck, context);
  const int bonus_damage = bonus ? bonus_damage_ : 0;
  const int bonus_block = bonus ? bonus_block_ : 0;
  const int bonus_draw = bonus ? bonus_draw_ : 0;

  if (damage_ > 0 || bonus_damage > 0) {
    for (Combatant* target : targets) {
      // Thorns can kill the hero in the middle of a multi-target card.
      if (!hero.IsAlive()) {
        break;
      }
      if (target == nullptr || !target->IsAlive()) {
        continue;
      }
      int total = 0;
      int blocked = 0;
      int hp_lost = 0;
      int thorns = 0;
      int thorns_blocked = 0;
      int thorns_hp_lost = 0;
      int weak_applied = 0;
      int hits_done = 0;
      for (int i = 0; i < hits_ && target->IsAlive(); ++i) {
        const int hit_damage = damage_ + (i == 0 ? bonus_damage : 0);
        const DamageResult result = target->TakeAttackDamage(hit_damage, hero);
        total += result.damage;
        blocked += result.blocked;
        hp_lost += result.hp_lost;
        thorns += result.thorns;
        thorns_blocked += result.thorns_blocked;
        thorns_hp_lost += result.thorns_hp_lost;
        weak_applied += result.weak_applied;
        ++hits_done;
      }
      std::string line = hero.name() + " 使用「" + name() + "」，对 " +
                         target->name() + " 造成 " +
                         std::to_string(total) + " 点伤害";
      if (hits_ > 1) {
        line += "（" + std::to_string(hits_done) + " 次）";
      }
      line += "（护盾吸收 " + std::to_string(blocked) + "，损失生命 " +
              std::to_string(hp_lost);
      if (bonus_damage > 0) {
        line += "，条件效果 +" + std::to_string(bonus_damage);
      }
      if (thorns > 0) {
        line += "；反伤 " + std::to_string(thorns) +
                " 点，攻击者护盾吸收 " + std::to_string(thorns_blocked) +
                "，损失生命 " + std::to_string(thorns_hp_lost);
      }
      if (weak_applied > 0) {
        line += "；攻击者获得 " + std::to_string(weak_applied) + " 层虚弱";
      }
      line += "）";
      log.Add(line);
    }
  }
  const int total_block = block_ + bonus_block;
  if (total_block > 0) {
    const int before = hero.block();
    hero.GainBlock(total_block);
    std::string line = hero.name() + " 使用「" + name() + "」，获得 " +
                       std::to_string(hero.block() - before) + " 点护盾";
    if (bonus_block > 0) {
      line += "（条件效果 +" + std::to_string(bonus_block) + "）";
    }
    line += "（当前护盾 " + std::to_string(hero.block()) + "）";
    log.Add(line);
  }
  if (turn_thorns_ > 0) {
    hero.AddTurnThorns(turn_thorns_);
    log.Add(hero.name() + " 获得 " + std::to_string(turn_thorns_) +
            " 点荆棘（本回合受攻击时反伤）");
  }
  if (damage_reduction_ > 0) {
    hero.AddDamageReduction(damage_reduction_);
    log.Add(hero.name() + " 本回合下一次受到的伤害减少 " +
            std::to_string(damage_reduction_) + " 点");
  }
  if (evasion_ > 0) {
    hero.EnableEvasion();
    log.Add(hero.name() + " 本回合下一次受到攻击时护盾翻倍");
  }
  if (weak_retaliation_ > 0) {
    hero.AddWeakRetaliation(weak_retaliation_);
    log.Add(hero.name() + " 本回合受到攻击时，对攻击者施加 " +
            std::to_string(weak_retaliation_) + " 层虚弱");
  }
  for (Combatant* target : targets) {
    if (target == nullptr || !target->IsAlive()) {
      continue;
    }
    if (vulnerable_ > 0) {
      target->AddVulnerable(vulnerable_);
      log.Add(target->name() + " 获得 " + std::to_string(vulnerable_) +
              " 层易伤（当前 " + std::to_string(target->vulnerable()) +
              " 层）");
    }
    if (poison_ > 0) {
      target->AddPoison(poison_);
      log.Add(target->name() + " 获得 " + std::to_string(poison_) +
              " 层中毒（当前 " + std::to_string(target->poison()) + " 层）");
    }
  }
  const int total_draw = draw_ + bonus_draw;
  if (total_draw > 0) {
    const int drawn = deck.Draw(total_draw);
    std::string line =
        hero.name() + " 抽了 " + std::to_string(drawn) + " 张牌";
    if (bonus_draw > 0) {
      line += "（条件效果 +" + std::to_string(bonus_draw) + "）";
    }
    log.Add(line);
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
    text = scope() == TargetScope::kAllEnemies ? "对所有敌人造成 " : "造成 ";
    text += std::to_string(damage_) + " 点伤害";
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
  if (turn_thorns_ > 0) {
    append("本回合受攻击时反伤 " + std::to_string(turn_thorns_));
  }
  if (damage_reduction_ > 0) {
    append("本回合下一次受到的伤害减少 " +
           std::to_string(damage_reduction_));
  }
  if (evasion_ > 0) {
    append("本回合下一次受到攻击时护盾翻倍");
  }
  if (weak_retaliation_ > 0) {
    append("本回合受到攻击时，对攻击者施加 " +
           std::to_string(weak_retaliation_) + " 层虚弱");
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
  const std::string condition = ConditionText(condition_);
  if (!condition.empty()) {
    if (bonus_damage_ > 0) {
      append("若" + condition + "，额外造成 " +
             std::to_string(bonus_damage_) + " 点伤害");
    }
    if (bonus_block_ > 0) {
      append("若" + condition + "，额外获得 " +
             std::to_string(bonus_block_) + " 点护盾");
    }
    if (bonus_draw_ > 0) {
      append("若" + condition + "，额外抽 " +
             std::to_string(bonus_draw_) + " 张牌");
    }
  }
  return text;
}

std::unique_ptr<Card> MakeCard(const CardSpec& spec) {
  const int hits = std::max(1, spec.hits);
  const bool has_condition =
      spec.condition != CardCondition::kNone || spec.bonus_damage != 0 ||
      spec.bonus_block != 0 || spec.bonus_draw != 0;
  const bool has_reactive =
      spec.turn_thorns != 0 || spec.damage_reduction != 0 ||
      spec.evasion != 0 || spec.weak_retaliation != 0;
  const bool plain_attack =
      spec.kind == CardKind::kAttack && hits == 1 &&
      spec.scope == TargetScope::kSingle && spec.block == 0 &&
      spec.vulnerable == 0 && spec.poison == 0 && spec.draw == 0 &&
      spec.discard == 0 && !has_condition && !has_reactive;
  if (plain_attack) {
    return std::make_unique<AttackCard>(spec.name, spec.cost, spec.damage);
  }
  const bool plain_skill =
      spec.kind == CardKind::kSkill && spec.damage == 0 && hits == 1 &&
      spec.vulnerable == 0 && spec.poison == 0 && spec.draw == 0 &&
      spec.discard == 0 && !has_condition && !has_reactive;
  if (plain_skill) {
    return std::make_unique<DefendCard>(spec.name, spec.cost, spec.block);
  }
  return std::make_unique<EffectCard>(
      spec.name, spec.cost, spec.kind, spec.damage, hits, spec.block,
      spec.vulnerable, spec.poison, spec.draw, spec.discard, spec.condition,
      spec.bonus_damage, spec.bonus_block, spec.bonus_draw, spec.scope,
      spec.turn_thorns, spec.damage_reduction, spec.evasion,
      spec.weak_retaliation);
}

}  // namespace sts::combat
