// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/deck.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <string>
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

void Deck::AddCard(std::unique_ptr<Card> card) {
  if (card != nullptr) {
    draw_pile_.push_back(std::move(card));
  }
}

std::vector<std::string> Deck::AllCardNames() const {
  std::vector<std::string> names;
  for (const auto* pile : {&draw_pile_, &hand_, &discard_pile_}) {
    for (const std::unique_ptr<Card>& card : *pile) {
      names.push_back(card->name());
    }
  }
  return names;
}

void Deck::Reset() {
  MoveAll(&hand_, &draw_pile_);
  MoveAll(&discard_pile_, &draw_pile_);
  exhaust_pile_.clear();  // Spent copies never return in this run.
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

bool Deck::PlayCard(std::size_t index, Hero& hero,
                    const std::vector<Combatant*>& targets, BattleLog& log,
                    const CardPlayContext& context) {
  if (index >= hand_.size() || !hero.CanAfford(hand_[index]->cost())) {
    return false;
  }
  // Take the card out of the hand first, so its effect cannot observe a
  // half-moved card.
  std::unique_ptr<Card> card = std::move(hand_[index]);
  hand_.erase(hand_.begin() + static_cast<std::ptrdiff_t>(index));
  hero.SpendEnergy(card->cost());
  auto play = context;
  play.hand_size_before_play = hand_size() + 1;  // Just removed this card.
  card->Play(hero, targets, *this, log, play);
  Discard(std::move(card));
  return true;
}

void Deck::Discard(std::unique_ptr<Card> card) {
  if (card == nullptr) {
    return;
  }
  if (card->exhaust()) {
    exhaust_pile_.push_back(std::move(card));
  } else {
    discard_pile_.push_back(std::move(card));
  }
}

void Deck::DiscardHand() { MoveAll(&hand_, &discard_pile_); }

std::unique_ptr<Card> Deck::TakeCard(std::size_t index) {
  if (index >= hand_.size()) {
    return nullptr;
  }
  std::unique_ptr<Card> card = std::move(hand_[index]);
  hand_.erase(hand_.begin() + static_cast<std::ptrdiff_t>(index));
  return card;
}

std::string Deck::RedrawCard(std::size_t index) {
  if (index >= hand_.size()) {
    return "";
  }
  discard_pile_.push_back(std::move(hand_[index]));
  hand_.erase(hand_.begin() + static_cast<std::ptrdiff_t>(index));
  if (Draw(1) == 0) {
    return "";
  }
  return hand_.back()->name();
}

std::vector<std::string> Deck::DiscardRandom(int count) {
  std::vector<std::string> discarded;
  while (static_cast<int>(discarded.size()) < count && !hand_.empty()) {
    std::uniform_int_distribution<std::size_t> pick(0, hand_.size() - 1);
    const std::size_t index = pick(rng_);
    discarded.push_back(hand_[index]->name());
    discard_pile_.push_back(std::move(hand_[index]));
    hand_.erase(hand_.begin() + static_cast<std::ptrdiff_t>(index));
  }
  return discarded;
}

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
