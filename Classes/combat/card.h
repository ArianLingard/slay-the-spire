// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_CARD_H_
#define STS_COMBAT_CARD_H_

#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "combat/battle_log.h"
#include "combat/combatant.h"
#include "combat/hero.h"

namespace sts::combat {

class Deck;

// The kind determines the face colour, combat rules and reward eligibility.
enum class CardKind { kActive, kPassive, kSkill, kConsumable };

// Who a card may be played on. Attack cards need an enemy; defend cards need
// the hero (the player's own side).
enum class TargetSide { kHero, kEnemy };

// How many combatants a card affects. kAllEnemies still asks the player to
// pick one enemy, but the effect is applied to every living enemy.
// kTargetAndBehind hits the chosen enemy and the next living enemy in line.
enum class TargetScope { kSingle, kAllEnemies, kTargetAndBehind };

// The concrete target the player picked. `enemy_index` is the position in the
// battle's current enemy list and only matters when `side` is kEnemy.
struct Target {
  TargetSide side = TargetSide::kEnemy;
  std::size_t enemy_index = 0;
  // 目标为英雄时的座位（联机双英雄）；-1 表示当前行动的英雄自己。
  int hero_seat = -1;

  static Target OnHero() { return Target{TargetSide::kHero, 0, -1}; }
  // 以 `seat` 座位上的英雄为目标（联机时可以是队友）。
  static Target OnHero(int seat) { return Target{TargetSide::kHero, 0, seat}; }
  static Target OnEnemy(std::size_t index) {
    return Target{TargetSide::kEnemy, index, -1};
  }
};

// What happened earlier in the current player turn. Battle clears it at the
// start of every turn and counts successful plays afterwards, so the card
// being played is not included in its own condition.
struct CardPlayContext {
  int attacks_played_this_turn = 0;
  int skills_played_this_turn = 0;
  int cards_played_this_turn = 0;
  int previous_hp_loss = 0;
  int hand_size_before_play = 0;
};

enum class CardScaling { kNone, kHandSize, kLowHp, kPreviousLoss };

// A condition that gates a card's bonus effect. kNone means the bonus fields
// are ignored and only the base effect applies.
enum class CardCondition {
  kNone,
  kTargetHpAboveHero,       // The target's current hp is above the hero's.
  kAttackPlayedThisTurn,    // At least one attack card was played.
  kSkillPlayedThisTurn,     // At least one skill card was played.
  kHandHasSkill,            // A skill card remains in the hand.
};

// A plain description of a card, so a deck can be rebuilt or extended without
// the caller knowing the concrete classes.
struct CardSpec {
  CardKind kind = CardKind::kActive;
  std::string name;
  // Short card-face text such as "4伤 冰冻". Empty means generated text.
  std::string description;
  // The full effect text shown when the card is selected. May be empty.
  std::string note;
  int cost = 1;
  int damage = 0;  // Damage per hit.
  int hits = 1;    // Number of hits; at least 1.
  TargetScope scope = TargetScope::kSingle;
  int block = 0;
  int vulnerable = 0;
  int poison = 0;   // Poison turns (-2 attack damage per hit each turn).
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
  // New status and utility effects.
  int burn = 0;
  int freeze = 0;
  int stun = 0;
  int fortify = 0;
  int focus = 0;
  bool flow = false;
  int heal = 0;
  int self_damage = 0;
  int thorn_armor = 0;
  bool purify = false;
  bool refill_energy = false;
  bool refresh_hand = false;
  bool redraw_choice = false;
  bool fire = false;
  // Clears the flying layers of every target (the hunting net); no damage.
  bool break_flying = false;
  // Energy gained when played, and invincibility until the next turn.
  int energy_gain = 0;
  bool invincible = false;
  // 蓝卡「防御」、绿卡「急救」「重整旗鼓」可以施加给队友。
  bool ally_target = false;
  // 蓝卡「自在极意」：打出后本回合必须还有能量留存（至少剩 1 点）。
  bool requires_spare_energy = false;
  CardScaling scaling = CardScaling::kNone;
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
  bool exhaust() const { return kind_ == CardKind::kConsumable; }
  bool requires_card_choice() const { return requires_card_choice_; }
  bool fire() const { return fire_; }
  // 该牌除了自己以外还可以以队友的英雄为目标。
  bool ally_target() const { return ally_target_; }
  // 打出后要求本回合仍有能量留存（能量多于费用）。
  bool requires_spare_energy() const { return requires_spare_energy_; }
  // The full effect text of the card; empty when there is nothing to add to
  // the card face.
  const std::string& note() const { return note_; }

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
       TargetScope scope, std::string description = "",
       bool requires_card_choice = false, bool fire = false);

  void set_note(std::string note) { note_ = std::move(note); }
  void set_ally_target(bool ally_target) { ally_target_ = ally_target; }
  void set_requires_spare_energy(bool required) {
    requires_spare_energy_ = required;
  }

 private:
  std::string name_;
  int cost_;
  CardKind kind_;
  TargetSide target_;
  TargetScope scope_;
  std::string description_;
  std::string note_;
  bool requires_card_choice_;
  bool fire_;
  bool ally_target_ = false;
  bool requires_spare_energy_ = false;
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
// hits), block, statuses, healing, drawing and utility effects. Plain attacks
// and defends keep using their dedicated classes.
class EffectCard final : public Card {
 public:
  explicit EffectCard(const CardSpec& spec);

  void Play(Hero& hero, const std::vector<Combatant*>& targets, Deck& deck,
            BattleLog& log,
            const CardPlayContext& context) const override;
  std::string Description() const override;

 private:
  CardSpec spec_;
};

// Builds the card described by `spec`. A plain attack becomes an AttackCard,
// a plain defend becomes a DefendCard, and anything with extra effects becomes
// an EffectCard.
std::unique_ptr<Card> MakeCard(const CardSpec& spec);

}  // namespace sts::combat

#endif  // STS_COMBAT_CARD_H_
