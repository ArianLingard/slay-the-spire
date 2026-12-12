// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_CARD_H_
#define STS_COMBAT_CARD_H_

#include <string>

#include "combat/battle_log.h"
#include "combat/enemy.h"
#include "combat/hero.h"

namespace sts::combat {

enum class CardKind { kAttack, kSkill };

// Who a card may be played on. Attack cards need an enemy; defend cards need
// the hero (the player's own side).
enum class TargetSide { kHero, kEnemy };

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

  // Applies the card's effect and logs it.
  virtual void Play(Hero& hero, Enemy& enemy, BattleLog& log) const = 0;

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

  void Play(Hero& hero, Enemy& enemy, BattleLog& log) const override;
  std::string Description() const override;

 private:
  int damage_;
};

// Gives the hero a fixed amount of block.
class DefendCard final : public Card {
 public:
  DefendCard(std::string name, int cost, int block);

  void Play(Hero& hero, Enemy& enemy, BattleLog& log) const override;
  std::string Description() const override;

 private:
  int block_;
};

}  // namespace sts::combat

#endif  // STS_COMBAT_CARD_H_
