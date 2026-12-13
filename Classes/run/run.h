// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_RUN_RUN_H_
#define STS_RUN_RUN_H_

#include <cstdint>
#include <memory>
#include <vector>

#include "combat/battle.h"
#include "combat/card.h"
#include "combat/deck.h"
#include "combat/hero.h"
#include "run/hero_roster.h"
#include "sandbox/map_def.h"

namespace sts::run {

enum class RunState {
  kChoosingLevel,  // Waiting for the player to pick one of available_levels().
  kInBattle,       // A battle was created and has not been settled yet.
  kWon,            // The last level was cleared.
  kLost,           // The hero died.
};

// The result of a finished battle, shown on the settlement screen.
struct Settlement {
  int level_id = 0;
  bool won = false;
  combat::BattleSummary summary;
  int hero_hp = 0;
  int hero_max_hp = 0;
  bool run_finished = false;  // True after the last level or a defeat.
};

// One playthrough of one map. It owns everything that outlives a single
// battle: the hero (so hp carries over), the deck (so the card collection
// and its piles carry over), a copy of the map and the position on it.
//
// Battle levels (normal, elite, boss) are played. The other kinds (rest,
// chest, event) are not implemented yet: PassLevel() walks through them.
//
//   kChoosingLevel --EnterLevel--> kInBattle --Settle--> kChoosingLevel
//                                                    \-> kWon / kLost
class Run {
 public:
  // `seed` drives all shuffling of the run. `map` should be playable (see
  // MapDef::PlayProblem()); on an unplayable map no level is available.
  Run(std::uint32_t seed, int hero_slot, sandbox::MapDef map);
  // Builds the hero from `hero` itself, so a custom hero (with its own name,
  // hp, energy and card list) plays exactly like a preset one.
  Run(std::uint32_t seed, HeroTemplate hero, sandbox::MapDef map);

  Run(const Run&) = delete;
  Run& operator=(const Run&) = delete;

  RunState state() const { return state_; }
  const combat::Hero& hero() const { return hero_; }
  const combat::Deck& deck() const { return deck_; }
  const sandbox::MapDef& map() const { return map_; }
  // The template the hero was built from. A custom hero has slot -1.
  const HeroTemplate& hero_template() const { return hero_template_; }
  int hero_slot() const { return hero_slot_; }

  // Levels the player may enter now. Empty unless state() is kChoosingLevel.
  const std::vector<int>& available_levels() const { return available_; }
  // Levels that were cleared, in the order they were played.
  const std::vector<int>& cleared_levels() const { return cleared_; }

  // Builds the battle of level `id` and moves to kInBattle. Returns nullptr
  // (and changes nothing) unless `id` is in available_levels() and is a
  // battle level with known enemies. The caller starts the battle with
  // Battle::Start().
  combat::Battle* EnterLevel(int id);

  // Walks through a level that is not a battle (rest, chest, event): marks
  // it cleared and opens its successors, or finishes the run if it was the
  // last one. Returns false (and changes nothing) for a level that is not
  // available or is a battle.
  bool PassLevel(int id);

  // The current battle, or nullptr when none was entered yet. It stays valid
  // until the next EnterLevel() call or the end of the run.
  combat::Battle* battle() { return battle_.get(); }
  int current_level() const { return current_level_; }

  // Settles the finished battle: records the result, moves to the next state
  // and resets the hero's block and energy. The hero's hp is kept as it is.
  // Returns nullptr while the battle is still going. Calling it again returns
  // the same settlement without changing anything.
  const Settlement* Settle();

 private:
  bool CanEnter(int id) const;
  // Marks `id` as cleared and moves to the next state.
  void CompleteLevel(int id);

  int hero_slot_ = -1;
  HeroTemplate hero_template_;
  combat::Hero hero_;
  combat::Deck deck_;
  sandbox::MapDef map_;
  RunState state_ = RunState::kChoosingLevel;
  std::vector<int> available_;
  std::vector<int> cleared_;
  std::unique_ptr<combat::Battle> battle_;
  int current_level_ = -1;
  bool settled_ = false;
  Settlement settlement_;
};

// The starting cards of `hero`: its own `card_ids` when set, otherwise the
// cards of its preset deck. Falls back to a plain warrior deck when neither
// source has any usable card.
std::vector<combat::CardSpec> DeckRecipeForHero(const HeroTemplate& hero);

// The starting cards of the hero in `hero_slot` (see DeckRecipeForHero).
std::vector<combat::CardSpec> DeckRecipeForSlot(int hero_slot);

}  // namespace sts::run

#endif  // STS_RUN_RUN_H_
