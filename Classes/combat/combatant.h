// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_COMBATANT_H_
#define STS_COMBAT_COMBATANT_H_

#include <string>

namespace sts::coop { class ViewCodec; }

namespace sts::combat {

// Result of one damage call.
struct DamageResult {
  int damage = 0;   // Damage after modifiers, before block.
  int blocked = 0;  // Damage absorbed by block.
  int hp_lost = 0;  // Damage that reduced hit points.
  // Retaliation caused by the victim's thorns, resolved against the attacker.
  int thorns = 0;           // Retaliation damage before the attacker's block.
  int thorns_blocked = 0;   // Retaliation absorbed by the attacker's block.
  int thorns_hp_lost = 0;   // Retaliation that reduced the attacker's hp.
  int weak_applied = 0;     // Weak stacks applied to the attacker.
  bool dodged = false;      // The attack was fully avoided by flow.
  bool armor_burned = false;  // A fire attack removed the target's rattan armor.
  bool invincible = false;    // The target ignored the damage.
  // Flying layers: the attack was halved by flying and the layers left.
  bool flight_halved = false;
  bool flight_broken = false;  // This hit used the last flying layer.
  int flight_layers = 0;
};

// What a flying target did to one incoming attack.
struct FlightHit {
  bool halved = false;
  bool broken = false;
  int layers_left = 0;
};

// Abstract base of everything that fights: it owns hit points, block and the
// battle statuses, and is the only place where damage and block are resolved,
// so the hero and enemies always follow the same rules.
//
// Rules (kept consistent across the game):
//  - Attack damage = (base + attacker strength + focus) reduced by attacker
//    weak, then raised by the target's vulnerable and stun, then reduced by
//    damage reduction.
//  - Block = (card block + dexterity) reduced by frail.
//  - Block is absorbed before hp; the remainder lowers hp, never below 0.
//  - Evasion doubles block for one incoming attack; a flow dodge instead
//    avoids the first attack completely.
//  - Thorns damage the attacker whenever it lands an attack, even when the
//    attack is fully blocked. Retaliation itself never triggers thorns again.
//    Rattan armor contributes thorns and is removed by a fire attack.
//  - Block is cleared at the start of its owner's own turn (OnTurnStart()).
//  - Vulnerable, weak and frail lose one stack at the end of the owner's
//    action phase. Stacks applied during that same action phase (for example
//    weak applied by a retaliation during the owner's own attack) are skipped
//    so they get to affect the next turn.
//  - Regeneration heals at the end of the owner's turn, then loses one stack.
//  - Poison makes its owner deal 2 less damage per hit for each remaining
//    turn, then loses one turn at the start of the owner's turn. Burn loses 2
//    hp per stack turn at the start of the owner's turn.
//  - Freeze and fortify each skip the owner's next action and then expire.
//  - Stun lasts through the opponent's next turn and adds 2 damage per hit.
//  - Focus adds 3 damage per attack and lasts two of the owner's turns.
class Combatant {
  friend class sts::coop::ViewCodec;

 public:
  Combatant(const Combatant&) = delete;
  Combatant& operator=(const Combatant&) = delete;
  virtual ~Combatant() = default;

  const std::string& name() const { return name_; }
  int max_hp() const { return max_hp_; }
  int hp() const { return hp_; }
  int total_hp_lost() const { return total_hp_lost_; }
  int block() const { return block_; }
  bool IsAlive() const { return hp_ > 0; }
  int strength() const { return strength_; }
  int dexterity() const { return dexterity_; }
  int vulnerable() const { return vulnerable_; }
  int weak() const { return weak_; }
  int frail() const { return frail_; }
  int poison() const { return poison_; }
  int regeneration() const { return regeneration_; }
  int thorns() const { return thorns_ + turn_thorns_ + thorn_armor_; }
  int damage_reduction() const { return damage_reduction_; }
  int evasion() const { return evasion_; }
  int weak_retaliation() const { return weak_retaliation_; }
  int burn() const { return burn_; }
  int freeze() const { return freeze_; }
  int stun() const { return stun_; }
  int fortify() const { return fortify_; }
  int focus() const { return focus_; }
  bool flow() const { return flow_; }
  bool dodge_next_attack() const { return dodge_next_attack_; }
  int thorn_armor() const { return thorn_armor_; }
  bool invincible() const { return invincible_; }
  bool HasSkipTurnStatus() const {
    return freeze_ > 0 || fortify_ > 0;
  }

  // Applies `amount` damage from a non-attack source (negative values count
  // as 0). Vulnerable is applied first, then block absorbs as much as it can,
  // and the rest lowers hp down to a minimum of 0. Strength, weak, thorns and
  // evasion do not apply to this path.
  DamageResult TakeDamage(int amount);

  // Applies `amount` damage from an attack made by `attacker`. The full
  // pipeline is: strength, weak, focus, vulnerable, stun and damage reduction
  // of the target, evasion or a flow dodge, block, hp, then thorns and weak
  // retaliation against the attacker. A fire attack removes rattan armor.
  DamageResult TakeAttackDamage(int amount, Combatant& attacker,
                                bool fire = false);

  // Adds block after dexterity, then applies frail (negative values count as
  // 0).
  void GainBlock(int amount);

  // Restores hp up to max hp and returns the amount actually healed.
  int Heal(int amount);

  void ClearBlock() { block_ = 0; }

  // Adds status stacks. Negative values count as 0.
  void AddStrength(int stacks);
  // Removes up to `stacks` strength, never going below 0.
  void RemoveStrength(int stacks);
  void AddDexterity(int stacks);
  void AddVulnerable(int turns);
  void AddWeak(int turns);
  void AddFrail(int turns);
  // Poison turns: deal 2 less damage per hit for this many turns.
  void AddPoison(int turns);
  void AddRegeneration(int stacks);
  // Permanent thorns, kept for the whole battle.
  void AddThorns(int stacks);
  // Thorns that expire at the start of the owner's next turn.
  void AddTurnThorns(int stacks);
  // Rattan armor thorns, removed by the next fire attack.
  void AddThornArmor(int stacks);
  // Reduces the next incoming attack by `points`, then expires.
  void AddDamageReduction(int points);
  // Doubles block for the next incoming attack that has block to double.
  void EnableEvasion();
  // Invincible: ignores all damage (attacks, self damage, poison and burn)
  // until the owner's next turn starts.
  void EnableInvincible() { invincible_ = true; }
  // Applies `stacks` weak to every attacker until the owner's next turn.
  void AddWeakRetaliation(int stacks);
  // Burn turns: 2 hp loss at the start of each of the owner's turns.
  void AddBurn(int turns);
  // Freeze: an enemy skips its next action; the hero cannot play attack cards
  // on its next turn.
  void AddFreeze(int turns);
  // Fortify: skip the owner's next action (used by iron wall cards).
  void AddFortify(int turns);
  // Stun: the next opponent turn deals +2 damage per hit.
  void AddStun(int turns);
  // Focus: +3 damage per hit for two of the owner's turns.
  void AddFocus(int turns);
  // Flow: at the end of this turn dodge the next attack (regardless of any
  // later cards played this turn).
  void EnableFlow(int cards_played_this_turn);
  // Called at the end of the turn; returns true when the dodge was granted.
  bool ResolveFlow(int cards_played_this_turn);
  void EnableDodgeNextAttack() { dodge_next_attack_ = true; }

  // Turns on the attack penalty while any poison turn remains, then removes
  // one poison turn. Poison no longer costs hp.
  int TickPoison();
  bool poison_penalty() const { return poison_penalty_; }
  void EndPoisonPenalty() { poison_penalty_ = false; }
  // Loses 2 hp and removes one burn turn.
  int TickBurn();
  // Freeze/fortify skip the next action. Returns true when one was consumed.
  bool ConsumeSkipTurn();
  // Consume only the freeze or only the fortify stack. The hero does not skip
  // a turn for freeze (it only loses its attack cards), so Battle needs them
  // apart.
  bool ConsumeFreeze();
  bool ConsumeFortify();
  // Stun ticks at the end of the opponent's turn. A stun applied during that
  // turn is skipped once so it covers the following turn.
  void TickStunEndOfOpponentTurn();
  // Focus loses one turn after the owner's action phase.
  void TickFocus();

  // Removes one turn of vulnerable after the owner's action phase.
  void TickVulnerable();
  // Removes one turn of weak after the owner's action phase.
  void TickWeak();
  // Removes one turn of frail after the owner's action phase.
  void TickFrail();
  // Ticks vulnerable, weak and frail together, at the end of an enemy turn.
  void TickTurnStatuses();

  // Heals the current regeneration stacks (capped by max hp), then removes
  // one stack. Returns the hp actually healed.
  int TickRegeneration();

  // Marks the start of the owner's action phase. Statuses applied after this
  // point do not lose a stack at the end of the same phase; the counters are
  // reset again on the next BeginAction().
  void BeginAction();

  // Marks the start of the phase in which the owner is attacked (the enemy
  // phase for the hero). Vulnerable applied from now on does not lose a stack
  // at the end of this phase, while vulnerable applied during the owner's own
  // earlier action still ticks normally.
  void BeginDefensePhase();

  // Drops effects that only last until the owner's next turn.
  void ClearTurnEffects();

  // Drops all negative statuses, as done by regroup cards.
  void ClearNegativeStatuses();

  // Drops all status stacks, e.g. when a battle ends.
  void ClearStatuses();

  // Called when this combatant's turn begins.
  virtual void OnTurnStart() = 0;

 protected:
  // `max_hp` is raised to at least 1. The combatant starts at full hp.
  Combatant(std::string name, int max_hp);

 private:
  void ResolveDamage(int amount, Combatant* attacker, bool fire,
                     DamageResult* result);
  // Called for every attack that reaches this combatant, after the usual
  // modifiers. Subclasses may change the damage; flying enemies use it.
  virtual FlightHit OnIncomingAttack(int* damage) { return FlightHit{}; }

  std::string name_;
  int max_hp_;
  int hp_;
  int total_hp_lost_ = 0;  // Cumulative actual loss, independent of healing.
  int LoseHp(int amount);
  int block_ = 0;
  int strength_ = 0;
  int dexterity_ = 0;
  int vulnerable_ = 0;
  int weak_ = 0;
  int frail_ = 0;
  int poison_ = 0;
  bool poison_penalty_ = false;
  int regeneration_ = 0;
  int thorns_ = 0;
  int turn_thorns_ = 0;
  int thorn_armor_ = 0;
  int damage_reduction_ = 0;
  int evasion_ = 0;
  int weak_retaliation_ = 0;
  int burn_ = 0;
  int freeze_ = 0;
  int stun_ = 0;
  int fortify_ = 0;
  int focus_ = 0;
  bool flow_ = false;
  int flow_at_cards_ = 0;
  bool dodge_next_attack_ = false;
  bool invincible_ = false;
  bool in_action_ = false;
  int vulnerable_added_in_action_ = 0;
  int weak_added_in_action_ = 0;
  int frail_added_in_action_ = 0;
  int focus_added_in_action_ = 0;
  int stun_fresh_ = 0;
};

}  // namespace sts::combat

#endif  // STS_COMBAT_COMBATANT_H_
