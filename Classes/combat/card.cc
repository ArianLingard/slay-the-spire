// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/card.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "combat/deck.h"
#include "combat/enemy.h"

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
      return "本回合已打出过主动牌";
    case CardCondition::kSkillPlayedThisTurn:
      return "本回合已打出过技能牌";
    case CardCondition::kHandHasSkill:
      return "手牌中有技能牌";
  }
  return "";
}

std::string JoinedNames(const std::vector<std::string>& names) {
  std::string joined;
  for (const std::string& name : names) {
    if (!joined.empty()) {
      joined += "、";
    }
    joined += name;
  }
  return joined;
}

}  // namespace

Card::Card(std::string name, int cost, CardKind kind, TargetSide target,
           TargetScope scope, std::string description,
           bool requires_card_choice, bool fire)
    : name_(std::move(name)),
      cost_(std::max(0, cost)),
      kind_(kind),
      target_(target),
      scope_(scope),
      description_(std::move(description)),
      requires_card_choice_(requires_card_choice),
      fire_(fire) {}

AttackCard::AttackCard(std::string name, int cost, int damage)
    : Card(std::move(name), cost, CardKind::kActive, TargetSide::kEnemy,
           TargetScope::kSingle, std::to_string(std::max(0, damage)) + "伤"),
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
  if (result.dodged) {
    line = hero.name() + " 使用「" + name() + "」，被 " + target.name() +
           " 闪避";
  } else if (result.thorns > 0) {
    line += "；反伤 " + std::to_string(result.thorns) +
            " 点，攻击者护盾吸收 " +
            std::to_string(result.thorns_blocked) + "，损失生命 " +
            std::to_string(result.thorns_hp_lost);
  }
  if (result.weak_applied > 0) {
    line += "；攻击者获得 " + std::to_string(result.weak_applied) + " 层虚弱";
  }
  if (result.armor_burned) {
    line += "；藤甲被火焰烧毁";
  }
  if (result.flight_halved) {
    line += "；飞行减半（剩余 " + std::to_string(result.flight_layers) + " 层）";
  }
  if (result.flight_broken) {
    line += "；飞行被打破，眩晕，意图被打断";
  }
  if (!result.dodged) {
    line += "）";
  }
  log.Add(line);
}

std::string AttackCard::Description() const {
  return std::to_string(damage_) + "伤";
}

DefendCard::DefendCard(std::string name, int cost, int block)
    : Card(std::move(name), cost, CardKind::kPassive, TargetSide::kHero,
           TargetScope::kSingle, std::to_string(std::max(0, block)) + "防"),
      block_(std::max(0, block)) {
  set_ally_target(true);
}

void DefendCard::Play(Hero& hero, const std::vector<Combatant*>& targets,
                      Deck& /*deck*/, BattleLog& log,
                      const CardPlayContext& /*context*/) const {
  // 防御可以施加给队友：目标列表里是英雄时，护盾给那名英雄。
  Hero* recipient = &hero;
  if (!targets.empty()) {
    auto* ally = dynamic_cast<Hero*>(targets.front());
    if (ally != nullptr) recipient = ally;
  }
  const int before = recipient->block();
  recipient->GainBlock(block_);
  log.Add(recipient->name() + " 使用「" + name() + "」，获得 " +
          std::to_string(recipient->block() - before) + " 点护盾（当前护盾 " +
          std::to_string(recipient->block()) + "）");
}

std::string DefendCard::Description() const {
  return std::to_string(block_) + "防";
}

EffectCard::EffectCard(const CardSpec& spec)
    : Card(spec.name, spec.cost, spec.kind,
           spec.kind == CardKind::kActive || spec.damage > 0 ||
                   spec.break_flying
               ? TargetSide::kEnemy
               : TargetSide::kHero,
           spec.scope, spec.description,
           spec.redraw_choice, spec.fire),
      spec_(spec) {
  set_note(spec.note);
  set_ally_target(spec.ally_target);
  set_requires_spare_energy(spec.requires_spare_energy);
}

void EffectCard::Play(Hero& hero, const std::vector<Combatant*>& targets,
                      Deck& deck, BattleLog& log,
                      const CardPlayContext& context) const {
  // 可以施加给队友的牌（急救、重整旗鼓）把效果给目标英雄，其余效果仍归出牌者。
  Hero* recipient = &hero;
  if (spec_.ally_target && target() == TargetSide::kHero && !targets.empty()) {
    auto* ally = dynamic_cast<Hero*>(targets.front());
    if (ally != nullptr) recipient = ally;
  }
  // Conditions are evaluated against the enemy the player picked. A
  // multi-target card applies the same bonus to every target.
  Combatant* primary = targets.empty() ? &hero : targets.front();
  const bool bonus =
      primary != nullptr && spec_.condition != CardCondition::kNone &&
      ConditionMet(spec_.condition, hero, *primary, deck, context);
  const int bonus_damage = bonus ? spec_.bonus_damage : 0;
  int damage = spec_.damage;
  int heal = spec_.heal;
  switch (spec_.scaling) {
    case CardScaling::kHandSize:
      damage *= context.hand_size_before_play;
      break;
    case CardScaling::kLowHp:
      if (5LL * hero.hp() < hero.max_hp()) damage *= 2;
      break;
    case CardScaling::kPreviousLoss:
      if (target() == TargetSide::kHero) {
        heal = context.previous_hp_loss;
      } else {
        damage = context.previous_hp_loss;
      }
      if (context.previous_hp_loss == 0) {
        log.Add(name() + "：上回合未失血，效果为 0");
      }
      break;
    case CardScaling::kNone:
      break;
  }
  const int bonus_block = bonus ? spec_.bonus_block : 0;
  const int bonus_draw = bonus ? spec_.bonus_draw : 0;

  // Block is gained before the damage so a shield bash can absorb the thorns
  // of the enemy it hits.
  const int total_block = spec_.block + bonus_block;
  if (total_block > 0) {
    const int before = recipient->block();
    recipient->GainBlock(total_block);
    std::string line = recipient->name() + " 使用「" + name() + "」，获得 " +
                       std::to_string(recipient->block() - before) + " 点护盾";
    if (bonus_block > 0) {
      line += "（条件效果 +" + std::to_string(bonus_block) + "）";
    }
    line += "（当前护盾 " + std::to_string(recipient->block()) + "）";
    log.Add(line);
  }

  if (damage > 0 || bonus_damage > 0) {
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
      bool dodged = false;
      bool armor_burned = false;
      bool flight_halved = false;
      bool flight_broken = false;
      int flight_layers = 0;
      const int hits = std::max(1, spec_.hits);
      for (int i = 0; i < hits && target->IsAlive(); ++i) {
        const int hit_damage = damage + (i == 0 ? bonus_damage : 0);
        const DamageResult result =
            target->TakeAttackDamage(hit_damage, hero, spec_.fire);
        total += result.damage;
        blocked += result.blocked;
        hp_lost += result.hp_lost;
        thorns += result.thorns;
        thorns_blocked += result.thorns_blocked;
        thorns_hp_lost += result.thorns_hp_lost;
        weak_applied += result.weak_applied;
        dodged = dodged || result.dodged;
        armor_burned = armor_burned || result.armor_burned;
        flight_halved = flight_halved || result.flight_halved;
        flight_broken = flight_broken || result.flight_broken;
        flight_layers = result.flight_layers;
        ++hits_done;
      }
      std::string line = hero.name() + " 使用「" + name() + "」，对 " +
                         target->name() + " 造成 " +
                         std::to_string(total) + " 点伤害";
      if (hits > 1) {
        line += "（" + std::to_string(hits_done) + " 次）";
      }
      line += "（护盾吸收 " + std::to_string(blocked) + "，损失生命 " +
              std::to_string(hp_lost);
      if (dodged) {
        line += "，攻击被闪避";
      }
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
      if (armor_burned) {
        line += "；藤甲被火焰烧毁";
      }
      if (flight_halved) {
        line += "；飞行减半（剩余 " + std::to_string(flight_layers) + " 层）";
      }
      if (flight_broken) {
        line += "；飞行被打破，眩晕，意图被打断";
      }
      line += "）";
      log.Add(line);
    }
  }
  if (spec_.break_flying) {
    for (Combatant* target : targets) {
      if (target == nullptr || !target->IsAlive()) continue;
      auto* enemy = dynamic_cast<Enemy*>(target);
      if (enemy != nullptr && enemy->BreakFlying()) {
        log.Add(hero.name() + " 使用「" + name() + "」，" + enemy->name() +
                " 的飞行状态被清空，陷入眩晕，当前意图被打断");
      }
    }
  }
  if (heal > 0) {
    const int healed = recipient->Heal(heal);
    log.Add(recipient->name() + " 回复 " + std::to_string(healed) +
            " 点生命（当前生命 " + std::to_string(recipient->hp()) + "）");
  }
  if (spec_.self_damage > 0) {
    const int before = hero.hp();
    hero.TakeDamage(spec_.self_damage);
    log.Add(hero.name() + " 因「" + name() + "」损失 " +
            std::to_string(before - hero.hp()) + " 点生命（当前生命 " +
            std::to_string(hero.hp()) + "）");
  }
  if (spec_.turn_thorns > 0) {
    hero.AddTurnThorns(spec_.turn_thorns);
    log.Add(hero.name() + " 获得 " + std::to_string(spec_.turn_thorns) +
            " 点荆棘（本回合受攻击时反伤）");
  }
  if (spec_.thorn_armor > 0) {
    hero.AddThornArmor(spec_.thorn_armor);
    log.Add(hero.name() + " 获得藤甲：" + std::to_string(spec_.thorn_armor) +
            " 点荆棘，遇到火属性攻击时脱落");
  }
  if (spec_.damage_reduction > 0) {
    hero.AddDamageReduction(spec_.damage_reduction);
    log.Add(hero.name() + " 本回合下一次受到的伤害减少 " +
            std::to_string(spec_.damage_reduction) + " 点");
  }
  if (spec_.evasion > 0) {
    hero.EnableEvasion();
    log.Add(hero.name() + " 本回合下一次受到攻击时护盾翻倍");
  }
  if (spec_.weak_retaliation > 0) {
    hero.AddWeakRetaliation(spec_.weak_retaliation);
    log.Add(hero.name() + " 本回合受到攻击时，对攻击者施加 " +
            std::to_string(spec_.weak_retaliation) + " 层虚弱");
  }
  if (spec_.focus > 0) {
    hero.AddFocus(spec_.focus);
    log.Add(hero.name() + " 获得专注：接下来 2 回合每次攻击 +3 伤害");
  }
  if (spec_.fortify > 0) {
    hero.AddFortify(spec_.fortify);
    log.Add(hero.name() + " 进入固守，下回合保留剩余格挡，仅禁用红色主动牌");
  }
  if (spec_.purify) {
    recipient->ClearNegativeStatuses();
    log.Add(recipient->name() + " 清除了所有负面状态");
  }
  if (spec_.refill_energy) {
    hero.RefillEnergy();
    log.Add(hero.name() + " 能量回满至 " + std::to_string(hero.energy()));
  }
  if (spec_.energy_gain > 0) {
    hero.GainEnergy(spec_.energy_gain);
    log.Add(hero.name() + " 获得 " + std::to_string(spec_.energy_gain) +
            " 点能量（当前 " + std::to_string(hero.energy()) + "）");
  }
  if (spec_.invincible) {
    hero.EnableInvincible();
    log.Add(hero.name() + " 进入无敌：下一回合内无视所有伤害");
  }
  for (Combatant* target : targets) {
    if (target == nullptr || !target->IsAlive()) {
      continue;
    }
    if (spec_.vulnerable > 0) {
      target->AddVulnerable(spec_.vulnerable);
      log.Add(target->name() + " 获得 " + std::to_string(spec_.vulnerable) +
              " 层易伤（当前 " + std::to_string(target->vulnerable()) +
              " 层）");
    }
    if (spec_.poison > 0) {
      target->AddPoison(spec_.poison);
      log.Add(target->name() + " 中毒 " + std::to_string(spec_.poison) +
              " 回合（每回合攻击伤害 -2）");
    }
    if (spec_.burn > 0) {
      target->AddBurn(spec_.burn);
      log.Add(target->name() + " 灼烧 " + std::to_string(spec_.burn) +
              " 回合（每回合损失 2 点生命）");
    }
    if (spec_.freeze > 0) {
      target->AddFreeze(spec_.freeze);
      log.Add(target->name() + " 被冰冻，下一回合无法行动");
    }
    if (spec_.stun > 0) {
      target->AddStun(spec_.stun);
      log.Add(target->name() + " 眩晕：下一回合被攻击时每次多受 2 点伤害");
    }
  }
  if (spec_.flow) {
    // The flow card itself counts as the last action taken this turn.
    hero.EnableFlow(context.cards_played_this_turn + 1);
    log.Add(hero.name() + " 进入心流：本回合不再出牌则下回合闪避第一次攻击");
  }
  if (spec_.refresh_hand) {
    const int count = deck.hand_size();
    deck.DiscardHand();
    const int drawn = deck.Draw(count);
    log.Add(hero.name() + " 重抽了所有手牌（弃 " + std::to_string(count) +
            " 张，抽 " + std::to_string(drawn) + " 张）");
  }
  const int total_draw = spec_.draw + bonus_draw;
  if (total_draw > 0) {
    const int drawn = deck.Draw(total_draw);
    std::string line =
        hero.name() + " 抽了 " + std::to_string(drawn) + " 张牌";
    if (bonus_draw > 0) {
      line += "（条件效果 +" + std::to_string(bonus_draw) + "）";
    }
    log.Add(line);
  }
  if (spec_.discard > 0) {
    const std::vector<std::string> names = deck.DiscardRandom(spec_.discard);
    if (names.empty()) {
      log.Add(hero.name() + " 没有可弃的牌");
    } else {
      log.Add(hero.name() + " 弃掉了「" + JoinedNames(names) + "」");
    }
  }
}

std::string EffectCard::Description() const {
  if (!spec_.description.empty()) {
    return spec_.description;
  }
  std::string text;
  if (spec_.damage > 0) {
    text = spec_.scope == TargetScope::kAllEnemies ? "对所有敌人造成 "
                                                   : "造成 ";
    text += std::to_string(spec_.damage) + " 点伤害";
    if (spec_.hits > 1) {
      text += "，" + std::to_string(spec_.hits) + " 次";
    }
  }
  auto append = [&text](const std::string& part) {
    if (!text.empty()) {
      text += "；";
    }
    text += part;
  };
  if (spec_.block > 0) {
    append("获得 " + std::to_string(spec_.block) + " 点护盾");
  }
  if (spec_.heal > 0) {
    append("回复 " + std::to_string(spec_.heal) + " 点生命");
  }
  if (spec_.self_damage > 0) {
    append("自身失去 " + std::to_string(spec_.self_damage) + " 点生命");
  }
  if (spec_.turn_thorns > 0) {
    append("本回合受攻击时反伤 " + std::to_string(spec_.turn_thorns));
  }
  if (spec_.thorn_armor > 0) {
    append("获得藤甲：受击时反伤 " + std::to_string(spec_.thorn_armor) +
           "，遇火脱落");
  }
  if (spec_.damage_reduction > 0) {
    append("本回合下一次受到的伤害减少 " +
           std::to_string(spec_.damage_reduction));
  }
  if (spec_.evasion > 0) {
    append("本回合下一次受到攻击时护盾翻倍");
  }
  if (spec_.weak_retaliation > 0) {
    append("本回合受到攻击时，对攻击者施加 " +
           std::to_string(spec_.weak_retaliation) + " 层虚弱");
  }
  if (spec_.vulnerable > 0) {
    append("施加 " + std::to_string(spec_.vulnerable) + " 层易伤");
  }
  if (spec_.poison > 0) {
    append("施加 " + std::to_string(spec_.poison) + " 回合中毒");
  }
  if (spec_.burn > 0) {
    append("施加 " + std::to_string(spec_.burn) + " 回合灼烧");
  }
  if (spec_.freeze > 0) {
    append("冰冻目标");
  }
  if (spec_.stun > 0) {
    append("眩晕目标");
  }
  if (spec_.focus > 0) {
    append("获得专注");
  }
  if (spec_.fortify > 0) {
    append("下一回合固守");
  }
  if (spec_.flow) {
    append("心流");
  }
  if (spec_.purify) {
    append("清除自身负面状态");
  }
  if (spec_.refill_energy) {
    append("能量回满");
  }
  if (spec_.energy_gain > 0) {
    append("回 " + std::to_string(spec_.energy_gain) + " 点能量");
  }
  if (spec_.invincible) {
    append("无敌");
  }
  if (spec_.refresh_hand) {
    append("重抽所有手牌");
  }
  if (spec_.redraw_choice) {
    append("选择一张手牌重抽");
  }
  if (spec_.draw > 0) {
    append("抽 " + std::to_string(spec_.draw) + " 张牌");
  }
  if (spec_.discard > 0) {
    append("随机弃 " + std::to_string(spec_.discard) + " 张牌");
  }
  if (exhaust()) {
    append("消耗");
  }
  const std::string condition = ConditionText(spec_.condition);
  if (!condition.empty()) {
    if (spec_.bonus_damage > 0) {
      append("若" + condition + "，额外造成 " +
             std::to_string(spec_.bonus_damage) + " 点伤害");
    }
    if (spec_.bonus_block > 0) {
      append("若" + condition + "，额外获得 " +
             std::to_string(spec_.bonus_block) + " 点护盾");
    }
    if (spec_.bonus_draw > 0) {
      append("若" + condition + "，额外抽 " +
             std::to_string(spec_.bonus_draw) + " 张牌");
    }
  }
  return text;
}

std::unique_ptr<Card> MakeCard(const CardSpec& spec) {
  const bool has_condition =
      spec.condition != CardCondition::kNone || spec.bonus_damage != 0 ||
      spec.bonus_block != 0 || spec.bonus_draw != 0;
  const bool has_reactive =
      spec.turn_thorns != 0 || spec.damage_reduction != 0 ||
      spec.evasion != 0 || spec.weak_retaliation != 0;
  const bool has_new_effect =
      spec.scaling != CardScaling::kNone ||
      spec.burn != 0 || spec.freeze != 0 || spec.stun != 0 ||
      spec.fortify != 0 || spec.focus != 0 || spec.flow || spec.heal != 0 ||
      spec.self_damage != 0 || spec.thorn_armor != 0 || spec.purify ||
      spec.refill_energy || spec.refresh_hand || spec.redraw_choice ||
      spec.fire ||
      spec.energy_gain != 0 || spec.invincible;
  const bool plain_attack =
      spec.kind == CardKind::kActive && std::max(1, spec.hits) == 1 &&
      spec.scope == TargetScope::kSingle && spec.block == 0 &&
      spec.vulnerable == 0 && spec.poison == 0 && spec.draw == 0 &&
      spec.discard == 0 && !has_condition && !has_reactive &&
      !has_new_effect && spec.description.empty() &&
      spec.note.empty();
  if (plain_attack) {
    return std::make_unique<AttackCard>(spec.name, spec.cost, spec.damage);
  }
  const bool plain_passive =
      spec.kind == CardKind::kPassive && spec.damage == 0 &&
      std::max(1, spec.hits) == 1 && spec.vulnerable == 0 &&
      spec.poison == 0 && spec.draw == 0 && spec.discard == 0 &&
      !has_condition && !has_reactive && !has_new_effect &&
      spec.description.empty() && spec.note.empty();
  if (plain_passive) {
    return std::make_unique<DefendCard>(spec.name, spec.cost, spec.block);
  }
  return std::make_unique<EffectCard>(spec);
}

}  // namespace sts::combat
