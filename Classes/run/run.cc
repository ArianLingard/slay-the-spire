// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "run/run.h"

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace sts::run {

namespace {

using combat::CardKind;
using combat::CardSpec;

std::vector<std::unique_ptr<combat::Card>> BuildStarterCards() {
  std::vector<std::unique_ptr<combat::Card>> cards;
  for (const CardSpec& spec : DefaultDeckRecipe()) {
    cards.push_back(combat::MakeCard(spec));
  }
  return cards;
}

}  // namespace

std::vector<CardSpec> DefaultDeckRecipe() {
  std::vector<CardSpec> recipe;
  for (int i = 0; i < 5; ++i) {
    recipe.push_back(CardSpec{CardKind::kAttack, "打击", 1, 6});
  }
  for (int i = 0; i < 4; ++i) {
    recipe.push_back(CardSpec{CardKind::kSkill, "防御", 1, 5});
  }
  recipe.push_back(CardSpec{CardKind::kAttack, "重击", 2, 14});
  return recipe;
}

Run::Run(std::uint32_t seed)
    : hero_("战士", 30, 3),
      deck_(BuildStarterCards(), seed),
      map_(LevelMap::CreateDefault()) {
  available_ = {map_.start_id()};
}

combat::Battle* Run::EnterLevel(int id) {
  if (state_ != RunState::kChoosingLevel) {
    return nullptr;
  }
  bool allowed = false;
  for (int candidate : available_) {
    allowed = allowed || candidate == id;
  }
  const LevelNode* node = map_.Find(id);
  if (!allowed || node == nullptr) {
    return nullptr;
  }

  std::vector<std::unique_ptr<combat::Enemy>> enemies;
  for (const combat::EnemySpec& spec : node->enemies) {
    enemies.push_back(combat::MakeEnemy(spec));
  }
  battle_ = std::make_unique<combat::Battle>(hero_, deck_, std::move(enemies));
  current_level_ = id;
  settled_ = false;
  state_ = RunState::kInBattle;
  return battle_.get();
}

const Settlement* Run::Settle() {
  if (battle_ == nullptr || !battle_->IsOver()) {
    return nullptr;
  }
  if (settled_) {
    return &settlement_;
  }
  settled_ = true;

  const bool won = battle_->phase() == combat::BattlePhase::kVictory;
  settlement_.level_id = current_level_;
  settlement_.won = won;
  settlement_.summary = battle_->summary();
  settlement_.hero_hp = hero_.hp();
  settlement_.hero_max_hp = hero_.max_hp();

  // Hp carries over; block and energy belong to a single battle.
  hero_.ClearBlock();
  hero_.RefillEnergy();

  available_.clear();
  if (!won) {
    state_ = RunState::kLost;
  } else {
    cleared_.push_back(current_level_);
    const LevelNode* node = map_.Find(current_level_);
    if (node != nullptr) {
      available_ = node->next;
    }
    state_ = available_.empty() ? RunState::kWon : RunState::kChoosingLevel;
  }
  settlement_.run_finished = state_ != RunState::kChoosingLevel;
  return &settlement_;
}

}  // namespace sts::run
