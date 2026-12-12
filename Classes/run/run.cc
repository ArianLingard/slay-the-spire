// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "run/run.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "sandbox/enemy_catalog.h"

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

// Builds the enemies of `node` from the catalog, skipping unknown ids. When
// the same enemy appears more than once, the copies get a suffix so the log
// and the screen can tell them apart.
std::vector<std::unique_ptr<combat::Enemy>> BuildEnemies(
    const sandbox::NodeDef& node) {
  const sandbox::EnemyCatalog& catalog = sandbox::EnemyCatalog::Default();
  std::vector<combat::EnemySpec> specs;
  for (const std::string& id : node.enemy_ids) {
    const sandbox::EnemyEntry* entry = catalog.Find(id);
    if (entry != nullptr) {
      specs.push_back(entry->spec);
    }
  }
  static const char* const kSuffixes[] = {"甲", "乙", "丙", "丁", "戊", "己"};
  constexpr std::size_t kSuffixCount = sizeof(kSuffixes) / sizeof(kSuffixes[0]);
  std::vector<std::unique_ptr<combat::Enemy>> enemies;
  for (std::size_t i = 0; i < specs.size(); ++i) {
    combat::EnemySpec spec = specs[i];
    const std::string base_name = spec.name;
    const auto same = std::count_if(
        specs.begin(), specs.end(), [&](const combat::EnemySpec& other) {
          return other.name == base_name;
        });
    if (same > 1) {
      const auto before = std::count_if(
          specs.begin(), specs.begin() + static_cast<std::ptrdiff_t>(i),
          [&](const combat::EnemySpec& other) {
            return other.name == base_name;
          });
      spec.name += kSuffixes[static_cast<std::size_t>(before) % kSuffixCount];
    }
    enemies.push_back(combat::MakeEnemy(spec));
  }
  return enemies;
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

Run::Run(std::uint32_t seed, int hero_slot, sandbox::MapDef map)
    : hero_slot_(hero_slot),
      hero_(HeroForSlot(hero_slot).name, HeroForSlot(hero_slot).max_hp,
            HeroForSlot(hero_slot).base_energy),
      deck_(BuildStarterCards(), seed),
      map_(std::move(map)) {
  if (map_.PlayProblem().empty()) {
    available_ = map_.FirstLayer();
  }
}

bool Run::CanEnter(int id) const {
  if (state_ != RunState::kChoosingLevel) {
    return false;
  }
  return std::find(available_.begin(), available_.end(), id) !=
             available_.end() &&
         map_.Find(id) != nullptr;
}

combat::Battle* Run::EnterLevel(int id) {
  if (!CanEnter(id)) {
    return nullptr;
  }
  const sandbox::NodeDef& node = *map_.Find(id);
  if (!sandbox::IsBattleType(node.type)) {
    return nullptr;
  }
  std::vector<std::unique_ptr<combat::Enemy>> enemies = BuildEnemies(node);
  if (enemies.empty()) {
    return nullptr;
  }
  battle_ = std::make_unique<combat::Battle>(hero_, deck_, std::move(enemies));
  current_level_ = id;
  settled_ = false;
  state_ = RunState::kInBattle;
  return battle_.get();
}

bool Run::PassLevel(int id) {
  if (!CanEnter(id) || sandbox::IsBattleType(map_.Find(id)->type)) {
    return false;
  }
  CompleteLevel(id);
  return true;
}

void Run::CompleteLevel(int id) {
  cleared_.push_back(id);
  const sandbox::NodeDef* node = map_.Find(id);
  available_ = node != nullptr ? node->next : std::vector<int>();
  state_ = available_.empty() ? RunState::kWon : RunState::kChoosingLevel;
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
    CompleteLevel(current_level_);
  }
  settlement_.run_finished = state_ != RunState::kChoosingLevel;
  return &settlement_;
}

}  // namespace sts::run
