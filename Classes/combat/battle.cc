// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/battle.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace sts::combat {

namespace {

std::string EnemyNames(const std::vector<std::unique_ptr<Enemy>>& enemies) {
  std::string names;
  for (const auto& enemy : enemies) {
    if (!names.empty()) {
      names += "、";
    }
    names += enemy->name();
  }
  return names;
}

}  // namespace

Battle::Battle(Hero& hero, Deck& deck,
               std::vector<std::unique_ptr<Enemy>> enemies)
    : hero_(hero), deck_(deck), enemies_(std::move(enemies)) {}

void Battle::SetOnChanged(std::function<void()> on_changed) {
  on_changed_ = std::move(on_changed);
}

void Battle::Notify() const {
  if (on_changed_) {
    on_changed_();
  }
}

BattleSummary Battle::summary() const {
  BattleSummary summary;
  summary.turns = turn_;
  summary.cards_played = cards_played_;
  summary.enemies_defeated = enemies_defeated_;
  summary.hero_hp_at_start = hero_hp_at_start_;
  summary.hero_hp_lost = std::max(0, hero_hp_at_start_ - hero_.hp());
  return summary;
}

void Battle::Start() {
  if (phase_ != BattlePhase::kSetup) {
    return;
  }
  hero_hp_at_start_ = hero_.hp();
  log_.Add("战斗开始：" + hero_.name() + " 对阵 " + EnemyNames(enemies_));
  deck_.Reset();
  for (auto& enemy : enemies_) {
    enemy->ChooseNextIntent(hero_);
  }
  BeginPlayerTurn();
}

void Battle::BeginPlayerTurn() {
  phase_ = BattlePhase::kPlayerTurn;
  ++turn_;
  play_context_ = CardPlayContext();
  // Poison ticks at the start of its owner's turn and ignores block. No
  // current enemy applies poison to the hero, but the rule stays symmetric.
  const int poison_damage = hero_.TickPoison();
  if (poison_damage > 0) {
    log_.Add(hero_.name() + " 受到 " + std::to_string(poison_damage) +
             " 点中毒伤害（剩余 " + std::to_string(hero_.poison()) + " 层）");
    if (!hero_.IsAlive()) {
      phase_ = BattlePhase::kDefeat;
      log_.Add(hero_.name() + " 被毒倒了，战斗失败");
      last_message_ = "战斗失败……";
      Notify();
      return;
    }
  }
  hero_.OnTurnStart();
  const int drawn = deck_.Draw(kCardsPerTurn);
  log_.Add("第 " + std::to_string(turn_) + " 回合：" + hero_.name() +
           " 恢复能量至 " + std::to_string(hero_.energy()) + "，抽 " +
           std::to_string(drawn) + " 张牌");
  last_message_ = "第 " + std::to_string(turn_) + " 回合，轮到你了";
  Notify();
}

void Battle::RemoveDeadEnemies() {
  auto first_dead = std::stable_partition(
      enemies_.begin(), enemies_.end(),
      [](const std::unique_ptr<Enemy>& enemy) { return enemy->IsAlive(); });
  for (auto it = first_dead; it != enemies_.end(); ++it) {
    log_.Add((*it)->name() + " 被击败");
    ++enemies_defeated_;
  }
  enemies_.erase(first_dead, enemies_.end());
}

PlayResult Battle::TryPlayCard(std::size_t hand_index, Target target) {
  if (IsOver()) {
    last_message_ = "战斗已经结束";
    Notify();
    return PlayResult::kBattleEnded;
  }
  if (phase_ != BattlePhase::kPlayerTurn) {
    last_message_ = "现在不是你的回合";
    Notify();
    return PlayResult::kNotPlayerTurn;
  }
  const Card* card = deck_.CardAt(hand_index);
  if (card == nullptr) {
    last_message_ = "没有这张牌";
    Notify();
    return PlayResult::kInvalidHandIndex;
  }
  if (target.side != card->target()) {
    last_message_ = "「" + card->name() + "」只能对" +
                    (card->target() == TargetSide::kEnemy ? "敌人" : "自己") +
                    "使用";
    Notify();
    return PlayResult::kInvalidTarget;
  }
  if (target.side == TargetSide::kEnemy &&
      target.enemy_index >= enemies_.size()) {
    last_message_ = "这个敌人已经不在场上";
    Notify();
    return PlayResult::kInvalidTarget;
  }
  if (!hero_.CanAfford(card->cost())) {
    last_message_ = "能量不足：「" + card->name() + "」需要 " +
                    std::to_string(card->cost()) + " 点，当前只有 " +
                    std::to_string(hero_.energy()) + " 点";
    Notify();
    return PlayResult::kNotEnoughEnergy;
  }

  const std::string card_name = card->name();
  const CardKind card_kind = card->kind();
  std::vector<Combatant*> victims;
  if (target.side == TargetSide::kHero) {
    victims.push_back(&hero_);
  } else if (card->scope() == TargetScope::kAllEnemies) {
    for (const auto& enemy : enemies_) {
      victims.push_back(enemy.get());
    }
  } else {
    victims.push_back(enemies_[target.enemy_index].get());
  }
  deck_.PlayCard(hand_index, hero_, victims, log_, play_context_);
  if (card_kind == CardKind::kAttack) {
    ++play_context_.attacks_played_this_turn;
  } else {
    ++play_context_.skills_played_this_turn;
  }
  ++cards_played_;
  last_message_ = "使用了「" + card_name + "」";
  RemoveDeadEnemies();
  if (!hero_.IsAlive()) {
    phase_ = BattlePhase::kDefeat;
    log_.Add(hero_.name() + " 倒在反伤之下，战斗失败");
    last_message_ = "战斗失败……";
    Notify();
    return PlayResult::kOk;
  }
  if (enemies_.empty()) {
    phase_ = BattlePhase::kVictory;
    log_.Add("所有敌人都被击败，战斗胜利");
    last_message_ = "战斗胜利！";
  }
  Notify();
  return PlayResult::kOk;
}

void Battle::EndPlayerTurn() {
  if (phase_ != BattlePhase::kPlayerTurn) {
    return;
  }
  deck_.DiscardHand();
  // Regeneration and the hero's offensive debuffs settle at the end of the
  // hero's own action phase, before the enemies act.
  const int healed = hero_.TickRegeneration();
  if (healed > 0) {
    log_.Add(hero_.name() + " 再生回复 " + std::to_string(healed) +
             " 点生命（当前生命 " + std::to_string(hero_.hp()) +
             "，剩余再生 " + std::to_string(hero_.regeneration()) + " 层）");
  }
  hero_.TickWeak();
  hero_.TickFrail();
  hero_.BeginDefensePhase();
  phase_ = BattlePhase::kEnemyTurn;
  log_.Add("第 " + std::to_string(turn_) + " 回合结束，敌人依次行动");
  for (std::size_t i = 0; i < enemies_.size();) {
    enemies_[i]->TakeTurn(hero_, log_);
    if (!hero_.IsAlive()) {
      // Later enemies do not act once the hero is down.
      phase_ = BattlePhase::kDefeat;
      log_.Add(hero_.name() + " 倒下了，战斗失败");
      last_message_ = "战斗失败……";
      Notify();
      return;
    }
    if (!enemies_[i]->IsAlive()) {
      // Poison can kill an enemy before it acts.
      log_.Add(enemies_[i]->name() + " 被击败");
      ++enemies_defeated_;
      enemies_.erase(enemies_.begin() + static_cast<std::ptrdiff_t>(i));
    } else {
      ++i;
    }
  }
  if (enemies_.empty()) {
    phase_ = BattlePhase::kVictory;
    log_.Add("所有敌人都被击败，战斗胜利");
    last_message_ = "战斗胜利！";
    Notify();
    return;
  }
  // The hero's vulnerable wears off after the enemies have acted, so it
  // covers the whole enemy phase in which the hero is attacked. Weak and
  // frail already ticked at the end of the player's action phase.
  hero_.TickVulnerable();
  for (auto& enemy : enemies_) {
    enemy->ChooseNextIntent(hero_);
  }
  BeginPlayerTurn();
}

}  // namespace sts::combat
