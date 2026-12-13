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

#include "gallery/card_catalog.h"
#include "gallery/deck_library.h"
#include "sandbox/enemy_catalog.h"

namespace sts::run {

namespace {

using combat::CardKind;
using combat::CardSpec;
using combat::TargetScope;

std::vector<std::unique_ptr<combat::Card>> BuildStarterCards(
    const HeroTemplate& hero) {
  std::vector<std::unique_ptr<combat::Card>> cards;
  for (const CardSpec& spec : DeckRecipeForHero(hero)) {
    std::unique_ptr<combat::Card> card = combat::MakeCard(spec);
    if (card != nullptr) {
      cards.push_back(std::move(card));
    }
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

std::vector<CardSpec> DeckRecipeForHero(const HeroTemplate& hero) {
  const gallery::CardCatalog& catalog = gallery::CardCatalog::Default();
  const std::vector<std::string>* card_ids = &hero.card_ids;
  if (hero.card_ids.empty()) {
    for (const gallery::DeckEntry& deck : gallery::PresetDecks()) {
      if (deck.id == hero.deck_id) {
        card_ids = &deck.card_ids;
        break;
      }
    }
  }

  std::vector<CardSpec> recipe;
  for (const std::string& id : *card_ids) {
    const gallery::CardEntry* entry = catalog.Find(id);
    if (entry != nullptr) {
      recipe.push_back(gallery::ToCardSpec(*entry));
    }
  }
  if (!recipe.empty()) {
    return recipe;
  }

  // Fallback for a missing preset deck: the plain warrior deck.
  for (int i = 0; i < 4; ++i) {
    CardSpec strike;
    strike.kind = CardKind::kAttack;
    strike.name = "打击";
    strike.cost = 1;
    strike.damage = 6;
    recipe.push_back(strike);
  }
  for (int i = 0; i < 4; ++i) {
    CardSpec defend;
    defend.kind = CardKind::kSkill;
    defend.name = "防御";
    defend.cost = 1;
    defend.block = 5;
    recipe.push_back(defend);
  }
  CardSpec cleave;
  cleave.kind = CardKind::kAttack;
  cleave.name = "劈砍";
  cleave.cost = 2;
  cleave.damage = 6;
  cleave.scope = TargetScope::kTargetAndBehind;
  recipe.push_back(cleave);
  CardSpec heavy;
  heavy.kind = CardKind::kAttack;
  heavy.name = "重击";
  heavy.cost = 2;
  heavy.damage = 8;
  heavy.stun = 1;
  recipe.push_back(heavy);
  return recipe;
}

std::vector<CardSpec> DeckRecipeForSlot(int hero_slot) {
  return DeckRecipeForHero(HeroForSlot(hero_slot));
}

Run::Run(std::uint32_t seed, int hero_slot, sandbox::MapDef map)
    : Run(seed, HeroForSlot(hero_slot), std::move(map)) {
  hero_slot_ = hero_slot;
}

Run::Run(std::uint32_t seed, HeroTemplate hero, sandbox::MapDef map)
    : hero_template_(std::move(hero)),
      hero_(hero_template_.name, hero_template_.max_hp,
            hero_template_.base_energy),
      deck_(BuildStarterCards(hero_template_), seed),
      map_(std::move(map)) {
  // A preset template keeps its slot, so restarting a run still reports the
  // hero it came from. A custom hero carries its own cards and has no slot.
  if (hero_template_.card_ids.empty()) {
    for (int slot = 0; slot < kHeroSlotCount; ++slot) {
      if (HeroForSlot(slot).name == hero_template_.name) {
        hero_slot_ = slot;
        break;
      }
    }
  }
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

  // Hp carries over; block, energy and statuses belong to a single battle.
  hero_.ClearBlock();
  hero_.ClearStatuses();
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
