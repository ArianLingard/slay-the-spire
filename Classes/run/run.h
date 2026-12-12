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
#include "run/level_map.h"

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

// One playthrough. It owns everything that outlives a single battle: the
// hero (so hp carries over), the deck (so the card collection and its piles
// carry over) and the position on the level map.
//
//   kChoosingLevel --EnterLevel--> kInBattle --Settle--> kChoosingLevel
//                                                    \-> kWon / kLost
class Run {
 public:
  // `seed` drives all shuffling of the run.
  explicit Run(std::uint32_t seed);

  Run(const Run&) = delete;
  Run& operator=(const Run&) = delete;

  RunState state() const { return state_; }
  const combat::Hero& hero() const { return hero_; }
  const combat::Deck& deck() const { return deck_; }
  const LevelMap& map() const { return map_; }

  // Levels the player may enter now. Empty unless state() is kChoosingLevel.
  const std::vector<int>& available_levels() const { return available_; }
  // Levels that were cleared, in the order they were played.
  const std::vector<int>& cleared_levels() const { return cleared_; }

  // Builds the battle of level `id` and moves to kInBattle. Returns nullptr
  // (and changes nothing) unless `id` is in available_levels(). The caller
  // starts the battle with Battle::Start().
  combat::Battle* EnterLevel(int id);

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
  combat::Hero hero_;
  combat::Deck deck_;
  LevelMap map_;
  RunState state_ = RunState::kChoosingLevel;
  std::vector<int> available_;
  std::vector<int> cleared_;
  std::unique_ptr<combat::Battle> battle_;
  int current_level_ = -1;
  bool settled_ = false;
  Settlement settlement_;
};

// The hero's starting cards: 5 strikes, 4 defends and 1 heavy strike.
std::vector<combat::CardSpec> DefaultDeckRecipe();

}  // namespace sts::run

#endif  // STS_RUN_RUN_H_
