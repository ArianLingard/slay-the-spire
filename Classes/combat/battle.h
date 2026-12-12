// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_BATTLE_H_
#define STS_COMBAT_BATTLE_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "combat/battle_log.h"
#include "combat/card.h"
#include "combat/deck.h"
#include "combat/enemy.h"
#include "combat/hero.h"

namespace sts::combat {

enum class BattlePhase { kSetup, kPlayerTurn, kEnemyTurn, kVictory, kDefeat };

enum class PlayResult {
  kOk,
  kNotPlayerTurn,
  kBattleEnded,
  kInvalidHandIndex,
  kInvalidTarget,
  kNotEnoughEnergy,
};

// The facade the UI talks to. It owns the hero, the enemy and the deck, and
// runs the turn loop:
//
//   Start -> player turn (restore energy, draw 5) -> player plays cards ->
//   EndPlayerTurn -> enemy acts -> check hp -> next player turn or result.
//
// A play is checked in this order: battle over, turn, hand index, target,
// energy. Hp is checked right after each effect. The enemy dying ends the battle
// immediately (it does not act); the hero dying ends it as a defeat.
// Rejected operations never spend energy or move cards.
class Battle {
 public:
  static constexpr int kCardsPerTurn = 5;

  // `seed` drives shuffling.
  Battle(std::unique_ptr<Hero> hero, std::unique_ptr<Enemy> enemy,
         std::vector<std::unique_ptr<Card>> starting_cards,
         std::uint32_t seed);

  Battle(const Battle&) = delete;
  Battle& operator=(const Battle&) = delete;

  // Shuffles the deck, plans the enemy's first intent and begins the first
  // player turn. Does nothing unless the phase is kSetup.
  void Start();

  // Tries to play the hand card at `hand_index` on `target`. The target must
  // match the card (attack -> enemy, defend -> hero). See PlayResult for why
  // a play can be refused; last_message() describes the outcome either way.
  PlayResult TryPlayCard(std::size_t hand_index, TargetSide target);

  // Ends the player's turn: discards the hand, lets the enemy act, then
  // starts the next turn unless someone died. Ignored outside kPlayerTurn.
  void EndPlayerTurn();

  BattlePhase phase() const { return phase_; }
  bool IsOver() const {
    return phase_ == BattlePhase::kVictory || phase_ == BattlePhase::kDefeat;
  }
  int turn() const { return turn_; }
  const Hero& hero() const { return *hero_; }
  const Enemy& enemy() const { return *enemy_; }
  const Deck& deck() const { return deck_; }
  const BattleLog& log() const { return log_; }

  // One line of feedback about the latest operation, for display.
  const std::string& last_message() const { return last_message_; }

  // `on_changed` runs after every operation that may change what is shown.
  void SetOnChanged(std::function<void()> on_changed);

 private:
  void BeginPlayerTurn();
  void Notify() const;

  std::unique_ptr<Hero> hero_;
  std::unique_ptr<Enemy> enemy_;
  Deck deck_;
  BattleLog log_;
  BattlePhase phase_ = BattlePhase::kSetup;
  int turn_ = 0;
  std::string last_message_;
  std::function<void()> on_changed_;
};

// Builds the default minimal battle: hero 30 hp / 3 energy, a 15 hp slime
// that hits for 6, and a 10-card starter deck.
std::unique_ptr<Battle> CreateStarterBattle(std::uint32_t seed);

}  // namespace sts::combat

#endif  // STS_COMBAT_BATTLE_H_
