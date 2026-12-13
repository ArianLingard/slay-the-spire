// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_DECK_H_
#define STS_COMBAT_DECK_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "combat/battle_log.h"
#include "combat/card.h"
#include "combat/combatant.h"
#include "combat/hero.h"

namespace sts::combat {

// Owns every card of the hero's deck and keeps it in exactly one of three
// piles: draw pile, hand or discard pile. The card count is therefore
// constant, and no card can be in two places at once. The deck outlives a
// single battle: Reset() gathers all cards again at the start of the next one.
//
// Shuffling uses a seeded std::mt19937, so the same seed gives the same
// battle.
class Deck {
 public:
  static constexpr std::size_t kMaxHandSize = 10;

  Deck(std::vector<std::unique_ptr<Card>> starting_cards,
       std::uint32_t seed);

  Deck(const Deck&) = delete;
  Deck& operator=(const Deck&) = delete;

  // Adds `card` to the deck for good (a reward or a purchase). Call it
  // between battles; the card joins the draw pile.
  void AddCard(std::unique_ptr<Card> card);

  // The names of every card, wherever it is, in no particular order.
  std::vector<std::string> AllCardNames() const;

  // Collects all cards into the draw pile and shuffles it. Call at the start
  // of a battle.
  void Reset();

  // Draws up to `count` cards into the hand. When the draw pile is empty the
  // discard pile is shuffled back into it; when both are empty, or the hand
  // holds kMaxHandSize cards, drawing stops. Returns the number drawn.
  int Draw(int count);

  // Plays the hand card at `index` on `targets`. Returns false and changes
  // nothing when `index` is invalid or the hero cannot afford the cost.
  // Otherwise spends the energy, applies the effect, moves the card to the
  // discard pile and returns true. `targets` holds one enemy for a single
  // target card, every living enemy for an all-enemies card, or the hero for
  // a self-target card. `context` describes earlier plays this turn; callers
  // outside Battle may omit it, in which case no condition counts as
  // satisfied.
  bool PlayCard(std::size_t index, Hero& hero,
                const std::vector<Combatant*>& targets, BattleLog& log,
                const CardPlayContext& context = CardPlayContext());

  // Moves the whole hand to the discard pile, keeping its order.
  void DiscardHand();

  // Moves up to `count` random hand cards to the discard pile and returns
  // their names, in discard order.
  std::vector<std::string> DiscardRandom(int count);

  // Removes the hand card at `index` and returns it. The caller (Battle) has
  // already checked the index and paid its cost. Returns nullptr otherwise.
  std::unique_ptr<Card> TakeCard(std::size_t index);

  // Files an already played card into the discard pile, or into the exhaust
  // pile when the card exhausts.
  void Discard(std::unique_ptr<Card> card);

  // Discards the hand card at `index`, then draws one card. Returns the name
  // of the drawn card, or an empty string when nothing was drawn.
  std::string RedrawCard(std::size_t index);

  const std::vector<std::unique_ptr<Card>>& hand() const { return hand_; }
  int draw_pile_size() const { return static_cast<int>(draw_pile_.size()); }
  int discard_pile_size() const {
    return static_cast<int>(discard_pile_.size());
  }
  int exhaust_pile_size() const {
    return static_cast<int>(exhaust_pile_.size());
  }
  int hand_size() const { return static_cast<int>(hand_.size()); }
  int total_cards() const {
    return static_cast<int>(draw_pile_.size() + hand_.size() +
                            discard_pile_.size() + exhaust_pile_.size());
  }

  // Returns the hand card at `index`, or nullptr when out of range.
  const Card* CardAt(std::size_t index) const;

 private:
  void Shuffle(std::vector<std::unique_ptr<Card>>* pile);
  void ReshuffleDiscardIntoDraw();

  std::vector<std::unique_ptr<Card>> draw_pile_;
  std::vector<std::unique_ptr<Card>> hand_;
  std::vector<std::unique_ptr<Card>> discard_pile_;
  std::vector<std::unique_ptr<Card>> exhaust_pile_;
  std::mt19937 rng_;
};

}  // namespace sts::combat

#endif  // STS_COMBAT_DECK_H_
