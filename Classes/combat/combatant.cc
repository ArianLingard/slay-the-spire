// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/combatant.h"

#include <algorithm>
#include <string>
#include <utility>

namespace sts::combat {

Combatant::Combatant(std::string name, int max_hp)
    : name_(std::move(name)),
      max_hp_(std::max(1, max_hp)),
      hp_(max_hp_) {}

DamageResult Combatant::TakeDamage(int amount) {
  DamageResult result;
  ResolveDamage(amount, nullptr, false, &result);
  return result;
}

DamageResult Combatant::TakeAttackDamage(int amount, Combatant& attacker,
                                         bool fire) {
  DamageResult result;
  ResolveDamage(amount, &attacker, fire, &result);
  return result;
}

void Combatant::ResolveDamage(int amount, Combatant* attacker, bool fire,
                              DamageResult* result) {
  if (attacker != nullptr && dodge_next_attack_) {
    dodge_next_attack_ = false;
    result->dodged = true;
    return;
  }

  int damage = std::max(0, amount);
  if (attacker != nullptr) {
    damage += attacker->strength_;
    if (attacker->focus_ > 0) {
      damage += 3;
    }
    if (attacker->weak_ > 0) {
      damage = damage * 3 / 4;
    }
  }
  if (vulnerable_ > 0) {
    damage = damage * 3 / 2;
  }
  if (stun_ > 0) {
    damage += 2;
  }
  if (attacker && attacker->poison_penalty_) damage = std::max(0, damage - 2);
  if (damage_reduction_ > 0) {
    damage = std::max(0, damage - damage_reduction_);
    damage_reduction_ = 0;
  }
  if (attacker != nullptr) {
    const FlightHit flight = OnIncomingAttack(&damage);
    result->flight_halved = flight.halved;
    result->flight_broken = flight.broken;
    result->flight_layers = flight.layers_left;
  }
  if (invincible_) {
    // All damage is ignored; thorns below still answer the attacker.
    damage = 0;
    result->invincible = true;
  }
  result->damage = damage;

  int available_block = block_;
  if (evasion_ > 0 && block_ > 0) {
    available_block = block_ * 2;
    evasion_ = 0;
  }
  result->blocked = std::min(available_block, damage);
  block_ = std::max(0, block_ - result->blocked);
  damage -= result->blocked;
  result->hp_lost = LoseHp(damage);

  if (attacker == nullptr || !attacker->IsAlive()) {
    return;
  }
  if (fire && result->hp_lost > 0 && thorn_armor_ > 0) {
    thorn_armor_ = 0;
    result->armor_burned = true;
  }
  const int retaliation = thorns_ + turn_thorns_ + thorn_armor_;
  if (retaliation > 0) {
    const DamageResult reflected = attacker->TakeDamage(retaliation);
    result->thorns = reflected.damage;
    result->thorns_blocked = reflected.blocked;
    result->thorns_hp_lost = reflected.hp_lost;
  }
  if (weak_retaliation_ > 0) {
    attacker->AddWeak(weak_retaliation_);
    result->weak_applied = weak_retaliation_;
  }
}

void Combatant::GainBlock(int amount) {
  int gained = std::max(0, amount);
  gained += dexterity_;
  if (frail_ > 0) {
    gained = gained * 3 / 4;
  }
  block_ += gained;
}

int Combatant::Heal(int amount) {
  if (!IsAlive()) {
    return 0;
  }
  const int healed = std::max(0, std::min(amount, max_hp_ - hp_));
  hp_ += healed;
  return healed;
}

void Combatant::AddStrength(int stacks) {
  strength_ += std::max(0, stacks);
}

void Combatant::RemoveStrength(int stacks) {
  strength_ = std::max(0, strength_ - std::max(0, stacks));
}

void Combatant::AddDexterity(int stacks) {
  dexterity_ += std::max(0, stacks);
}

void Combatant::AddVulnerable(int turns) {
  const int added = std::max(0, turns);
  vulnerable_ += added;
  if (in_action_) {
    vulnerable_added_in_action_ += added;
  }
}

void Combatant::AddWeak(int turns) {
  const int added = std::max(0, turns);
  weak_ += added;
  if (in_action_) {
    weak_added_in_action_ += added;
  }
}

void Combatant::AddFrail(int turns) {
  const int added = std::max(0, turns);
  frail_ += added;
  if (in_action_) {
    frail_added_in_action_ += added;
  }
}

void Combatant::AddPoison(int turns) { poison_ += std::max(0, turns); }

void Combatant::AddRegeneration(int stacks) {
  regeneration_ += std::max(0, stacks);
}

void Combatant::AddThorns(int stacks) { thorns_ += std::max(0, stacks); }

void Combatant::AddTurnThorns(int stacks) {
  turn_thorns_ += std::max(0, stacks);
}

void Combatant::AddThornArmor(int stacks) {
  thorn_armor_ += std::max(0, stacks);
}

void Combatant::AddDamageReduction(int points) {
  damage_reduction_ += std::max(0, points);
}

void Combatant::EnableEvasion() { evasion_ = 1; }

void Combatant::AddWeakRetaliation(int stacks) {
  weak_retaliation_ += std::max(0, stacks);
}

void Combatant::AddBurn(int turns) { burn_ += std::max(0, turns); }

void Combatant::AddFreeze(int turns) { freeze_ += std::max(0, turns); }

void Combatant::AddFortify(int turns) { fortify_ += std::max(0, turns); }

void Combatant::AddStun(int turns) {
  const int added = std::max(0, turns);
  stun_ += added;
  if (added > 0) {
    stun_fresh_ = 1;
  }
}

void Combatant::AddFocus(int turns) {
  const int added = std::max(0, turns);
  focus_ += added;
  if (in_action_) {
    focus_added_in_action_ += added;
  }
}

void Combatant::EnableFlow(int cards_played_this_turn) {
  flow_ = true;
  flow_at_cards_ = cards_played_this_turn;
}

bool Combatant::ResolveFlow(int cards_played_this_turn) {
  if (!flow_) {
    return false;
  }
  flow_ = false;
  if (cards_played_this_turn != flow_at_cards_) {
    return false;
  }
  dodge_next_attack_ = true;
  return true;
}

int Combatant::LoseHp(int amount) {
  const int lost = invincible_ ? 0 : std::min(amount, hp_);
  hp_ -= lost;
  total_hp_lost_ += lost;
  return lost;
}

int Combatant::TickPoison() {
  poison_penalty_ = poison_ > 0;
  if (poison_ <= 0) {
    return 0;
  }
  --poison_;
  return 0;
}

int Combatant::TickBurn() {
  if (burn_ <= 0) {
    return 0;
  }
  const int lost = LoseHp(2);
  --burn_;
  return lost;
}

bool Combatant::ConsumeFreeze() {
  if (freeze_ > 0) {
    --freeze_;
    return true;
  }
  return false;
}

bool Combatant::ConsumeFortify() {
  if (fortify_ > 0) {
    --fortify_;
    return true;
  }
  return false;
}

bool Combatant::ConsumeSkipTurn() {
  if (freeze_ > 0) {
    --freeze_;
    return true;
  }
  if (fortify_ > 0) {
    --fortify_;
    return true;
  }
  return false;
}

void Combatant::TickStunEndOfOpponentTurn() {
  if (stun_fresh_ > 0) {
    stun_fresh_ = 0;
    return;
  }
  if (stun_ > 0) {
    --stun_;
  }
}

void Combatant::TickFocus() {
  if (focus_ > focus_added_in_action_) {
    --focus_;
  }
  focus_added_in_action_ = 0;
}

void Combatant::TickVulnerable() {
  if (vulnerable_ > vulnerable_added_in_action_) {
    --vulnerable_;
  }
  vulnerable_added_in_action_ = 0;
}

void Combatant::TickWeak() {
  if (weak_ > weak_added_in_action_) {
    --weak_;
  }
  weak_added_in_action_ = 0;
}

void Combatant::TickFrail() {
  if (frail_ > frail_added_in_action_) {
    --frail_;
  }
  frail_added_in_action_ = 0;
}

void Combatant::TickTurnStatuses() {
  TickVulnerable();
  TickWeak();
  TickFrail();
}

int Combatant::TickRegeneration() {
  if (!IsAlive() || regeneration_ <= 0) {
    return 0;
  }
  const int healed = std::min(regeneration_, max_hp_ - hp_);
  hp_ += healed;
  --regeneration_;
  return healed;
}

void Combatant::BeginAction() {
  in_action_ = true;
  vulnerable_added_in_action_ = 0;
  weak_added_in_action_ = 0;
  frail_added_in_action_ = 0;
  focus_added_in_action_ = 0;
}

void Combatant::BeginDefensePhase() { vulnerable_added_in_action_ = 0; }

void Combatant::ClearTurnEffects() {
  turn_thorns_ = 0;
  damage_reduction_ = 0;
  evasion_ = 0;
  weak_retaliation_ = 0;
  invincible_ = false;
}

void Combatant::ClearNegativeStatuses() {
  vulnerable_ = 0;
  weak_ = 0;
  frail_ = 0;
  poison_ = 0;
  EndPoisonPenalty();
  burn_ = 0;
  freeze_ = 0;
  stun_ = 0;
  fortify_ = 0;
  vulnerable_added_in_action_ = 0;
  weak_added_in_action_ = 0;
  frail_added_in_action_ = 0;
  stun_fresh_ = 0;
}

void Combatant::ClearStatuses() {
  strength_ = 0;
  dexterity_ = 0;
  vulnerable_ = 0;
  weak_ = 0;
  frail_ = 0;
  poison_ = 0;
  EndPoisonPenalty();
  regeneration_ = 0;
  thorns_ = 0;
  thorn_armor_ = 0;
  burn_ = 0;
  freeze_ = 0;
  stun_ = 0;
  fortify_ = 0;
  focus_ = 0;
  flow_ = false;
  flow_at_cards_ = 0;
  dodge_next_attack_ = false;
  ClearTurnEffects();
  in_action_ = false;
  vulnerable_added_in_action_ = 0;
  weak_added_in_action_ = 0;
  frail_added_in_action_ = 0;
  focus_added_in_action_ = 0;
  stun_fresh_ = 0;
}

}  // namespace sts::combat
