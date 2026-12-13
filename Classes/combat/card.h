// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_CARD_H_
#define STS_COMBAT_CARD_H_

#include <cstddef>
#include <memory>
#include <string>

#include "combat/battle_log.h"
#include "combat/combatant.h"
#include "combat/hero.h"

namespace sts::combat {

class Deck;

enum class CardKind { kAttack, kSkill };

// Who a card may be played on. Attack cards need an enemy; defend cards need
// the hero (the player's own side).
enum class TargetSide { kHero, kEnemy };

// The concrete target the player picked. `enemy_index` is the position in the
// battle's current enemy list and only matters when `side` is kEnemy.
struct Target {
  TargetSide side = TargetSide::kEnemy;
  std::size_t enemy_index = 0;

  static Target OnHero() { return Target{TargetSide::kHero, 0}; }
  static Target OnEnemy(std::size_t index) {
    return Target{TargetSide::kEnemy, index};
  }
};

// Abstract card. A deck stores cards through this interface and calls Play()
// without knowing which concrete card it holds. Cards are immutable once
// built. The caller (Battle/Deck) has already checked turn, energy and index.
class Card {
 public:
  Card(const Card&) = delete;
  Card& operator=(const Card&) = delete;
  virtual ~Card() = default;

  const std::string& name() const { return name_; }
  int cost() const { return cost_; }
  CardKind kind() const { return kind_; }
  TargetSide target() const { return target_; }

  // Applies the card's effect and logs it. `target` is the combatant the
  // battle resolved from the player's choice; it is the hero itself for cards
  // that target TargetSide::kHero. `deck` lets a card draw or discard cards.
  virtual void Play(Hero& hero, Combatant& target, Deck& deck,
                    BattleLog& log) const = 0;

  // A one-line description of the effect, for display.
  virtual std::string Description() const = 0;

 protected:
  Card(std::string name, int cost, CardKind kind, TargetSide target);

 private:
  std::string name_;
  int cost_;
  CardKind kind_;
  TargetSide target_;
};

// Deals a fixed amount of damage to the enemy.
class AttackCard final : public Card {
 public:
  AttackCard(std::string name, int cost, int damage);

  void Play(Hero& hero, Combatant& target, Deck& deck,
            BattleLog& log) const override;
  std::string Description() const override;

 private:
  int damage_;
};

// Gives the hero a fixed amount of block.
class DefendCard final : public Card {
 public:
  DefendCard(std::string name, int cost, int block);

  void Play(Hero& hero, Combatant& target, Deck& deck,
            BattleLog& log) const override;
  std::string Description() const override;

 private:
  int block_;
};

// A card assembled from a CardSpec. It covers any mix of damage (one or more
// hits), block, vulnerable, poison, draw and discard. Plain attacks and
// defends keep using their dedicated classes.
class EffectCard final : public Card {
 public:
  EffectCard(std::string name, int cost, CardKind kind, int damage, int hits,
             int block, int vulnerable, int poison, int draw, int discard);

  void Play(Hero& hero, Combatant& target, Deck& deck,
            BattleLog& log) const override;
  std::string Description() const override;

 private:
  int damage_;      // Damage per hit.
  int hits_;        // Number of hits, at least 1.
  int block_;       // Block given to the hero.
  int vulnerable_;  // Vulnerable turns applied to the target.
  int poison_;      // Poison stacks applied to the target.
  int draw_;        // Cards drawn after the effect.
  int discard_;     // Cards discarded at random after drawing.
};

// A plain description of a card, so a deck can be rebuilt or extended without
// the caller knowing the concrete classes.
struct CardSpec {
  CardKind kind = CardKind::kAttack;
  std::string name;
  int cost = 1;
  int damage = 0;  // Damage per hit.
  int hits = 1;    // Number of hits; at least 1.
  int block = 0;
  int vulnerable = 0;
  int poison = 0;
  int draw = 0;
  int discard = 0;
};

// Builds the card described by `spec`. A plain attack becomes an AttackCard,
// a plain defend becomes a DefendCard, and anything with extra effects becomes
// an EffectCard.
std::unique_ptr<Card> MakeCard(const CardSpec& spec);

}  // namespace sts::combat

#endif  // STS_COMBAT_CARD_H_
