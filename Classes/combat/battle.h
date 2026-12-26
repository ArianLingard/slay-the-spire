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

namespace sts::coop { class ViewCodec; }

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
  kRequirementUnmet,  // E.g. 自在极意 needs energy left after paying.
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
// One hero and the deck and relics it fights with. A battle has one of these
// in single-player and two in co-op; every member must outlive the battle.
struct BattleHero {
  Hero* hero = nullptr;
  Deck* deck = nullptr;
  RelicManager* relics = nullptr;
};

class Battle {
  friend class sts::coop::ViewCodec;

 public:
  static constexpr int kCardsPerTurn = 5;
  static constexpr int kMaxSeats = 2;

  // hero, deck and any supplied relic manager must outlive the battle.
  Battle(Hero& hero, Deck& deck,
         std::vector<std::unique_ptr<Enemy>> enemies,
         RelicManager* relics = nullptr);
  // Two-hero battle (co-op): seat 0 acts first, then seat 1, then the
  // enemies. Every card, draw and enemy rule is the single-player one.
  Battle(std::vector<BattleHero> party,
         std::vector<std::unique_ptr<Enemy>> enemies);

  Battle(const Battle&) = delete;
  Battle& operator=(const Battle&) = delete;

  // Gathers and shuffles the deck, plans every enemy's first intent and
  // begins the first player turn. Does nothing unless the phase is kSetup.
  void Start();

  // Gives the hero `amount` extra strength (damage per hit) for the first
  // `turns` turns of this battle. Call before Start().
  void GrantStrength(int amount, int turns) { GrantStrength(0, amount, turns); }
  void GrantStrength(int seat, int amount, int turns);

  // Tries to play the hand card at `hand_index` on `target` for seat 0.
  PlayResult TryPlayCard(std::size_t hand_index, Target target);
  // Same for `seat`; in co-op only the active seat may play.
  PlayResult TryPlayCard(int seat, std::size_t hand_index, Target target);

  // Ends seat 0's turn: in single-player that runs the enemy phase; in co-op
  // it hands over to seat 1 first.
  void EndPlayerTurn();
  // Ends `seat`'s action. After the last seat's action every living enemy
  // acts once, then the next round begins unless someone died.
  void EndPlayerTurn(int seat);

  // True after a card such as quick step asked the player to pick a hand card
  // to redraw. While this is true, only ChooseRedraw() changes the hand.
  bool awaiting_redraw() const { return awaiting_redraw(0); }
  bool awaiting_redraw(int seat) const { return pending_choice_card_[seat] != nullptr; }

  // Discards the chosen hand card, draws one card and finishes the pending
  // redraw (seat 0).
  bool ChooseRedraw(std::size_t hand_index) { return ChooseRedraw(0, hand_index); }
  bool ChooseRedraw(int seat, std::size_t hand_index);

  BattlePhase phase() const { return phase_; }
  bool IsOver() const {
    return phase_ == BattlePhase::kVictory || phase_ == BattlePhase::kDefeat;
  }
  int turn() const { return turn_; }
  int seats() const { return seats_; }
  // Whose action phase it is now (-1 when the battle is over).
  int active_seat() const { return active_; }
  // True during a turn that began frozen or fortified: active cards cannot
  // be played, the other kinds still can.
  bool attack_locked() const { return attack_locked_[0]; }
  bool attack_locked(int seat) const { return attack_locked_[seat]; }
  const Hero& hero() const { return *heroes_[0]; }
  const Hero& hero(int seat) const { return *heroes_[seat]; }
  // Living enemies only, in action order.
  const std::vector<std::unique_ptr<Enemy>>& enemies() const {
    return enemies_;
  }
  const Deck& deck() const { return *decks_[0]; }
  const Deck& deck(int seat) const { return *decks_[seat]; }
  const BattleLog& log() const { return log_; }
  BattleSummary summary() const { return summary(0); }
  BattleSummary summary(int seat) const;

  // One line of feedback about the latest operation, for display.
  const std::string& last_message() const { return last_message_; }

  // `on_changed` runs after every operation that may change what is shown.
  void SetOnChanged(std::function<void()> on_changed);

 private:
  void BeginRound();
  void BeginSeatTurn(int seat);
  void RecordCardPlayed(int seat, const RelicCardEvent& event);
  void FinishVictory();
  // Discards the hand, ticks the seat hero's end-of-action statuses and
  // resolves flow and focus.
  void FinishPlayerActionPhase(int seat);
  // Lets every living enemy act against every living hero, then ticks stun
  // and picks next intents.
  void RunEnemyPhase();
  void RemoveDeadEnemies();
  // Builds the enemies that replace `dead` (a slime king splits in two),
  // logs them and plans their first intent.
  std::vector<std::unique_ptr<Enemy>> SpawnReplacements(const Enemy& dead);
  bool AnyHeroDead() const;
  void Notify() const;

  int seats_ = 0;
  Hero* heroes_[kMaxSeats] = {nullptr, nullptr};
  Deck* decks_[kMaxSeats] = {nullptr, nullptr};
  RelicManager* relics_[kMaxSeats] = {nullptr, nullptr};
  std::vector<std::unique_ptr<Enemy>> enemies_;
  BattleLog log_;
  BattlePhase phase_ = BattlePhase::kSetup;
  int active_ = 0;
  int turn_ = 0;
  int loss_at_turn_start_[kMaxSeats] = {0, 0};
  std::uint32_t spawn_seed_ = 1000;
  bool attack_locked_[kMaxSeats] = {false, false};
  std::string attack_lock_reason_[kMaxSeats];
  int bonus_strength_[kMaxSeats] = {0, 0};
  int bonus_strength_turns_[kMaxSeats] = {0, 0};
  int cards_played_[kMaxSeats] = {0, 0};
  CardPlayContext play_context_[kMaxSeats];
  int enemies_defeated_ = 0;
  int hero_hp_at_start_[kMaxSeats] = {0, 0};
  std::string last_message_;
  std::function<void()> on_changed_;
  std::unique_ptr<Card> pending_choice_card_[kMaxSeats];
};

}  // namespace sts::combat

#endif  // STS_COMBAT_BATTLE_H_
