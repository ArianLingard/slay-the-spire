// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/deck.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <utility>
#include <vector>

namespace sts::combat {

namespace {

// Appends all of `from` to `to`, leaving `from` empty.
void MoveAll(std::vector<std::unique_ptr<Card>>* from,
             std::vector<std::unique_ptr<Card>>* to) {
  to->insert(to->end(), std::make_move_iterator(from->begin()),
             std::make_move_iterator(from->end()));
  from->clear();
}

}  // namespace

Deck::Deck(std::vector<std::unique_ptr<Card>> starting_cards,
           std::uint32_t seed)
    : draw_pile_(std::move(starting_cards)), rng_(seed) {}

void Deck::Reset() {
  MoveAll(&hand_, &draw_pile_);
  MoveAll(&discard_pile_, &draw_pile_);
  Shuffle(&draw_pile_);
}

int Deck::Draw(int count) {
  int drawn = 0;
  while (drawn < count && hand_.size() < kMaxHandSize) {
    if (draw_pile_.empty()) {
      ReshuffleDiscardIntoDraw();
    }
    if (draw_pile_.empty()) {
      break;
    }
    hand_.push_back(std::move(draw_pile_.back()));
    draw_pile_.pop_back();
    ++drawn;
  }
  return drawn;
}

bool Deck::PlayCard(std::size_t index, Hero& hero, Combatant& target,
                    BattleLog& log) {
  if (index >= hand_.size() || !hero.CanAfford(hand_[index]->cost())) {
    return false;
  }
  // Take the card out of the hand first, so its effect cannot observe a
  // half-moved card.
  std::unique_ptr<Card> card = std::move(hand_[index]);
  hand_.erase(hand_.begin() + static_cast<std::ptrdiff_t>(index));
  hero.SpendEnergy(card->cost());
  card->Play(hero, target, log);
  discard_pile_.push_back(std::move(card));
  return true;
}

void Deck::DiscardHand() { MoveAll(&hand_, &discard_pile_); }

const Card* Deck::CardAt(std::size_t index) const {
  return index < hand_.size() ? hand_[index].get() : nullptr;
}

void Deck::Shuffle(std::vector<std::unique_ptr<Card>>* pile) {
  std::shuffle(pile->begin(), pile->end(), rng_);
}

void Deck::ReshuffleDiscardIntoDraw() {
  MoveAll(&discard_pile_, &draw_pile_);
  Shuffle(&draw_pile_);
}

}  // namespace sts::combat
