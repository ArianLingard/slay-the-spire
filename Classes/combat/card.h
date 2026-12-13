// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_CARD_H_
#define STS_COMBAT_CARD_H_

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include "combat/battle_log.h"
#include "combat/combatant.h"
#include "combat/hero.h"

namespace sts::combat {

class Deck;

enum class CardKind { kAttack, kSkill };

// Who a card may be played on. Attack cards need an enemy; defend cards need
// the hero (the player's own side).
enum class TargetSide { kHero, kEnemy };

// How many combatants a card affects. kAllEnemies still asks the player to
// pick one enemy, but the effect is applied to every living enemy.
enum class TargetScope { kSingle, kAllEnemies };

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

// What happened earlier in the current player turn. Battle clears it at the
// start of every turn and counts successful plays afterwards, so the card
// being played is not included in its own condition.
struct CardPlayContext {
  int attacks_played_this_turn = 0;
  int skills_played_this_turn = 0;
};

// A condition that gates a card's bonus effect. kNone means the bonus fields
// are ignored and only the base effect applies.
enum class CardCondition {
  kNone,
  kTargetHpAboveHero,       // The target's current hp is above the hero's.
  kAttackPlayedThisTurn,    // At least one attack card was played.
  kSkillPlayedThisTurn,     // At least one skill card was played.
  kHandHasSkill,            // A skill card remains in the hand.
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
  TargetScope scope() const { return scope_; }

  // Applies the card's effect and logs it. `targets` holds the combatants the
  // battle resolved from the player's choice: one enemy for a single-target
  // attack, every living enemy for kAllEnemies, or the hero itself for cards
  // that target TargetSide::kHero. `deck` lets a card draw or discard cards.
  // `context` describes the cards already played this turn, for conditions.
  virtual void Play(Hero& hero, const std::vector<Combatant*>& targets,
                    Deck& deck, BattleLog& log,
                    const CardPlayContext& context) const = 0;

  // A one-line description of the effect, for display.
  virtual std::string Description() const = 0;

 protected:
  Card(std::string name, int cost, CardKind kind, TargetSide target,
       TargetScope scope);

 private:
  std::string name_;
  int cost_;
  CardKind kind_;
  TargetSide target_;
  TargetScope scope_;
};

// Deals a fixed amount of damage to the enemy.
class AttackCard final : public Card {
 public:
  AttackCard(std::string name, int cost, int damage);

  void Play(Hero& hero, const std::vector<Combatant*>& targets, Deck& deck,
            BattleLog& log,
            const CardPlayContext& context) const override;
  std::string Description() const override;

 private:
  int damage_;
};

// Gives the hero a fixed amount of block.
class DefendCard final : public Card {
 public:
  DefendCard(std::string name, int cost, int block);

  void Play(Hero& hero, const std::vector<Combatant*>& targets, Deck& deck,
            BattleLog& log,
            const CardPlayContext& context) const override;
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
             int block, int vulnerable, int poison, int draw, int discard,
             CardCondition condition = CardCondition::kNone,
             int bonus_damage = 0, int bonus_block = 0, int bonus_draw = 0,
             TargetScope scope = TargetScope::kSingle,
             int turn_thorns = 0, int damage_reduction = 0, int evasion = 0,
             int weak_retaliation = 0);

  void Play(Hero& hero, const std::vector<Combatant*>& targets, Deck& deck,
            BattleLog& log,
            const CardPlayContext& context) const override;
  std::string Description() const override;

 private:
  int damage_;      // Damage per hit.
  int hits_;        // Number of hits, at least 1.
  int block_;       // Block given to the hero.
  int vulnerable_;  // Vulnerable turns applied to the target.
  int poison_;      // Poison stacks applied to the target.
  int draw_;        // Cards drawn after the effect.
  int discard_;     // Cards discarded at random after drawing.
  CardCondition condition_;  // Gates the bonus fields below.
  int bonus_damage_;         // Extra damage on the first hit.
  int bonus_block_;          // Extra block.
  int bonus_draw_;           // Extra cards drawn.
  int turn_thorns_;          // Thorns against attackers until the next turn.
  int damage_reduction_;     // Reduces the next incoming attack.
  int evasion_;              // Doubles block against the next attack.
  int weak_retaliation_;     // Weak applied to attackers until the next turn.
};

// A plain description of a card, so a deck can be rebuilt or extended without
// the caller knowing the concrete classes.
struct CardSpec {
  CardKind kind = CardKind::kAttack;
  std::string name;
  int cost = 1;
  int damage = 0;  // Damage per hit.
  int hits = 1;    // Number of hits; at least 1.
  TargetScope scope = TargetScope::kSingle;  // kAllEnemies hits every enemy.
  int block = 0;
  int vulnerable = 0;
  int poison = 0;
  int draw = 0;
  int discard = 0;
  // When `condition` holds, the matching bonus is added to the base effect.
  CardCondition condition = CardCondition::kNone;
  int bonus_damage = 0;
  int bonus_block = 0;
  int bonus_draw = 0;
  // Defensive effects applied to the hero. They last until the hero's next
  // turn, except turn_thorns which is also refreshed per play.
  int turn_thorns = 0;
  int damage_reduction = 0;
  int evasion = 0;
  int weak_retaliation = 0;
};

// Builds the card described by `spec`. A plain attack becomes an AttackCard,
// a plain defend becomes a DefendCard, and anything with extra effects becomes
// an EffectCard.
std::unique_ptr<Card> MakeCard(const CardSpec& spec);

}  // namespace sts::combat

#endif  // STS_COMBAT_CARD_H_
