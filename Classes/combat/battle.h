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
#include "combat/relic_manager.h"

namespace sts::combat {

enum class BattlePhase { kSetup, kPlayerTurn, kEnemyTurn, kVictory, kDefeat };

enum class PlayResult {
  kOk,
  kNotPlayerTurn,
  kBattleEnded,
  kInvalidHandIndex,
  kInvalidTarget,
  kNotEnoughEnergy,
  kAwaitingRedraw,
  kAttackLocked,  // Frozen heroes cannot play attack cards.
};

// What happened in one battle, for the settlement screen.
struct BattleSummary {
  int turns = 0;
  int cards_played = 0;
  int enemies_defeated = 0;
  int hero_hp_at_start = 0;
  int hero_hp_lost = 0;  // hp_at_start - current hp (never negative)
};

// The facade the UI talks to. A battle borrows the hero and the deck from its
// caller (a Run keeps both alive across battles, so hp and the card
// collection carry over) and owns the enemies and the log.
//
//   Start -> player turn (restore energy, draw 5) -> player plays cards ->
//   EndPlayerTurn -> every enemy acts in order -> check hp -> next player
//   turn or result.
//
// A play is checked in this order: battle over, turn, hand index, target,
// energy. A card's target must have the right side and, for enemies, an
// index that still exists. Hp is checked right after each effect: a dead
// enemy is removed from the field at once, the battle is won when no enemy is
// left, and the hero dying ends it as a defeat even if enemies are still due
// to act. Rejected operations never spend energy or move cards.
class Battle {
 public:
  static constexpr int kCardsPerTurn = 5;

  // hero, deck and any supplied relic manager must outlive the battle.
  Battle(Hero& hero, Deck& deck,
         std::vector<std::unique_ptr<Enemy>> enemies,
         RelicManager* relics = nullptr);

  Battle(const Battle&) = delete;
  Battle& operator=(const Battle&) = delete;

  // Gathers and shuffles the deck, plans every enemy's first intent and
  // begins the first player turn. Does nothing unless the phase is kSetup.
  void Start();

  // Gives the hero `amount` extra strength (damage per hit) for the first
  // `turns` turns of this battle. Call before Start().
  void GrantStrength(int amount, int turns);

  // Tries to play the hand card at `hand_index` on `target`. The side must
  // match the card (attack -> enemy, defend -> hero). See PlayResult for why
  // a play can be refused; last_message() describes the outcome either way.
  PlayResult TryPlayCard(std::size_t hand_index, Target target);

  // Ends the player's turn: discards the hand, lets each living enemy act in
  // order, then starts the next turn unless someone died. Ignored outside
  // kPlayerTurn, and ignored while a redraw choice is pending.
  void EndPlayerTurn();

  // True after a card such as quick step asked the player to pick a hand card
  // to redraw. While this is true, only ChooseRedraw() changes the hand.
  bool awaiting_redraw() const { return pending_choice_card_ != nullptr; }

  // Discards the chosen hand card, draws one card and finishes the pending
  // redraw. Returns false and changes nothing when no choice is pending or
  // `hand_index` is out of range.
  bool ChooseRedraw(std::size_t hand_index);

  BattlePhase phase() const { return phase_; }
  bool IsOver() const {
    return phase_ == BattlePhase::kVictory || phase_ == BattlePhase::kDefeat;
  }
  int turn() const { return turn_; }
  // True during a hero turn that began frozen or fortified: attack cards
  // cannot be played, defend and recovery cards still can.
  bool attack_locked() const { return attack_locked_; }
  const Hero& hero() const { return hero_; }
  // Living enemies only, in action order.
  const std::vector<std::unique_ptr<Enemy>>& enemies() const {
    return enemies_;
  }
  const Deck& deck() const { return deck_; }
  const BattleLog& log() const { return log_; }
  BattleSummary summary() const;

  // One line of feedback about the latest operation, for display.
  const std::string& last_message() const { return last_message_; }

  // `on_changed` runs after every operation that may change what is shown.
  void SetOnChanged(std::function<void()> on_changed);

 private:
  void BeginPlayerTurn();
  void RecordCardPlayed(const RelicCardEvent& event);
  void FinishVictory();
  // Discards the hand, ticks the hero's end-of-action statuses and resolves
  // flow and focus.
  void FinishPlayerActionPhase();
  // Lets every living enemy act, then ticks stun and picks next intents.
  void RunEnemyPhase();
  void RemoveDeadEnemies();
  // Builds the enemies that replace `dead` (a slime king splits in two),
  // logs them and plans their first intent.
  std::vector<std::unique_ptr<Enemy>> SpawnReplacements(const Enemy& dead);
  void Notify() const;

  Hero& hero_;
  Deck& deck_;
  RelicManager* relics_;  // 借用 Run 持有的管理器
  std::vector<std::unique_ptr<Enemy>> enemies_;
  BattleLog log_;
  BattlePhase phase_ = BattlePhase::kSetup;
  int turn_ = 0;
  int loss_at_turn_start_ = 0;
  std::uint32_t spawn_seed_ = 1000;
  bool attack_locked_ = false;
  std::string attack_lock_reason_;
  int bonus_strength_ = 0;
  int bonus_strength_turns_ = 0;
  int cards_played_ = 0;
  CardPlayContext play_context_;
  int enemies_defeated_ = 0;
  int hero_hp_at_start_ = 0;
  std::string last_message_;
  std::function<void()> on_changed_;
  std::unique_ptr<Card> pending_choice_card_;
};

}  // namespace sts::combat

#endif  // STS_COMBAT_BATTLE_H_
