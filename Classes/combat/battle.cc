// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/battle.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace sts::combat {

Battle::Battle(std::unique_ptr<Hero> hero, std::unique_ptr<Enemy> enemy,
               std::vector<std::unique_ptr<Card>> starting_cards,
               std::uint32_t seed)
    : hero_(std::move(hero)),
      enemy_(std::move(enemy)),
      deck_(std::move(starting_cards), seed) {}

void Battle::SetOnChanged(std::function<void()> on_changed) {
  on_changed_ = std::move(on_changed);
}

void Battle::Notify() const {
  if (on_changed_) {
    on_changed_();
  }
}

void Battle::Start() {
  if (phase_ != BattlePhase::kSetup) {
    return;
  }
  log_.Add("战斗开始：" + hero_->name() + " 对阵 " + enemy_->name());
  deck_.Reset();
  enemy_->ChooseNextIntent(*hero_);
  BeginPlayerTurn();
}

void Battle::BeginPlayerTurn() {
  phase_ = BattlePhase::kPlayerTurn;
  ++turn_;
  hero_->OnTurnStart();
  const int drawn = deck_.Draw(kCardsPerTurn);
  log_.Add("第 " + std::to_string(turn_) + " 回合：" + hero_->name() +
           " 恢复能量至 " + std::to_string(hero_->energy()) + "，抽 " +
           std::to_string(drawn) + " 张牌");
  last_message_ = "第 " + std::to_string(turn_) + " 回合，轮到你了";
  Notify();
}

PlayResult Battle::TryPlayCard(std::size_t hand_index, TargetSide target) {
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
  if (target != card->target()) {
    last_message_ = "「" + card->name() + "」只能对" +
                    (card->target() == TargetSide::kEnemy ? "敌人" : "自己") +
                    "使用";
    Notify();
    return PlayResult::kInvalidTarget;
  }
  if (!hero_->CanAfford(card->cost())) {
    last_message_ = "能量不足：「" + card->name() + "」需要 " +
                    std::to_string(card->cost()) + " 点，当前只有 " +
                    std::to_string(hero_->energy()) + " 点";
    Notify();
    return PlayResult::kNotEnoughEnergy;
  }

  const std::string card_name = card->name();
  deck_.PlayCard(hand_index, *hero_, *enemy_, log_);
  last_message_ = "使用了「" + card_name + "」";
  if (!enemy_->IsAlive()) {
    phase_ = BattlePhase::kVictory;
    log_.Add(enemy_->name() + " 被击败，战斗胜利");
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
  phase_ = BattlePhase::kEnemyTurn;
  log_.Add("第 " + std::to_string(turn_) + " 回合结束，" + enemy_->name() +
           " 行动");
  enemy_->TakeTurn(*hero_, log_);
  if (!hero_->IsAlive()) {
    phase_ = BattlePhase::kDefeat;
    log_.Add(hero_->name() + " 倒下了，战斗失败");
    last_message_ = "战斗失败……";
    Notify();
    return;
  }
  enemy_->ChooseNextIntent(*hero_);
  BeginPlayerTurn();
}

std::unique_ptr<Battle> CreateStarterBattle(std::uint32_t seed) {
  std::vector<std::unique_ptr<Card>> cards;
  for (int i = 0; i < 5; ++i) {
    cards.push_back(std::make_unique<AttackCard>("打击", 1, 6));
  }
  for (int i = 0; i < 4; ++i) {
    cards.push_back(std::make_unique<DefendCard>("防御", 1, 5));
  }
  cards.push_back(std::make_unique<AttackCard>("重击", 2, 14));
  return std::make_unique<Battle>(std::make_unique<Hero>("战士", 30, 3),
                                  std::make_unique<Slime>(15, 6),
                                  std::move(cards), seed);
}

}  // namespace sts::combat
