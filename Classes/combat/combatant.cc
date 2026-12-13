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
  ResolveDamage(amount, nullptr, &result);
  return result;
}

DamageResult Combatant::TakeAttackDamage(int amount, Combatant& attacker) {
  DamageResult result;
  ResolveDamage(amount, &attacker, &result);
  return result;
}

void Combatant::ResolveDamage(int amount, Combatant* attacker,
                              DamageResult* result) {
  int damage = std::max(0, amount);
  if (attacker != nullptr) {
    damage += attacker->strength_;
    if (attacker->weak_ > 0) {
      damage = damage * 3 / 4;
    }
  }
  if (vulnerable_ > 0) {
    damage = damage * 3 / 2;
  }
  if (damage_reduction_ > 0) {
    damage = std::max(0, damage - damage_reduction_);
    damage_reduction_ = 0;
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
  result->hp_lost = std::min(hp_, damage);
  hp_ -= result->hp_lost;

  if (attacker == nullptr || !attacker->IsAlive()) {
    return;
  }
  const int retaliation = thorns_ + turn_thorns_;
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

void Combatant::AddStrength(int stacks) {
  strength_ += std::max(0, stacks);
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

void Combatant::AddPoison(int stacks) { poison_ += std::max(0, stacks); }

void Combatant::AddRegeneration(int stacks) {
  regeneration_ += std::max(0, stacks);
}

void Combatant::AddThorns(int stacks) { thorns_ += std::max(0, stacks); }

void Combatant::AddTurnThorns(int stacks) {
  turn_thorns_ += std::max(0, stacks);
}

void Combatant::AddDamageReduction(int points) {
  damage_reduction_ += std::max(0, points);
}

void Combatant::EnableEvasion() { evasion_ = 1; }

void Combatant::AddWeakRetaliation(int stacks) {
  weak_retaliation_ += std::max(0, stacks);
}

int Combatant::TickPoison() {
  if (poison_ <= 0) {
    return 0;
  }
  const int lost = std::min(poison_, hp_);
  hp_ -= lost;
  --poison_;
  return lost;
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
}

void Combatant::BeginDefensePhase() { vulnerable_added_in_action_ = 0; }

void Combatant::ClearTurnEffects() {
  turn_thorns_ = 0;
  damage_reduction_ = 0;
  evasion_ = 0;
  weak_retaliation_ = 0;
}

void Combatant::ClearStatuses() {
  strength_ = 0;
  dexterity_ = 0;
  vulnerable_ = 0;
  weak_ = 0;
  frail_ = 0;
  poison_ = 0;
  regeneration_ = 0;
  thorns_ = 0;
  ClearTurnEffects();
  in_action_ = false;
  vulnerable_added_in_action_ = 0;
  weak_added_in_action_ = 0;
  frail_added_in_action_ = 0;
}

}  // namespace sts::combat
