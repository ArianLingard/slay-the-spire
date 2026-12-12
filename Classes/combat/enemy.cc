// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/enemy.h"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

#include "combat/battle_log.h"
#include "combat/hero.h"

namespace sts::combat {

Enemy::Enemy(std::string name, int max_hp)
    : Combatant(std::move(name), max_hp) {}

void Enemy::ChooseNextIntent(const Hero& hero) {
  SetIntent(ChooseIntent(hero));
}

void Enemy::TakeTurn(Hero& hero, BattleLog& log) {
  OnTurnStart();
  ExecuteIntent(hero, log);
}

Slime::Slime(int max_hp, int attack_damage, std::string name)
    : Enemy(std::move(name), max_hp),
      attack_damage_(std::max(0, attack_damage)) {}

Intent Slime::ChooseIntent(const Hero& /*hero*/) const {
  return Intent{IntentKind::kAttack, attack_damage_};
}

void Slime::ExecuteIntent(Hero& hero, BattleLog& log) {
  const Intent& planned = intent();
  if (planned.kind != IntentKind::kAttack) {
    log.Add(name() + " 没有行动");
    return;
  }
  const DamageResult result = hero.TakeDamage(planned.value);
  log.Add(name() + " 攻击 " + hero.name() + "，伤害 " +
          std::to_string(planned.value) + "（护盾吸收 " +
          std::to_string(result.blocked) + "，损失生命 " +
          std::to_string(result.hp_lost) + "）");
}

Shellback::Shellback(int max_hp, int block, int attack_damage,
                     std::string name)
    : Enemy(std::move(name), max_hp),
      block_(std::max(0, block)),
      attack_damage_(std::max(0, attack_damage)) {}

Intent Shellback::ChooseIntent(const Hero& /*hero*/) const {
  return attack_next_ ? Intent{IntentKind::kAttack, attack_damage_}
                      : Intent{IntentKind::kDefend, block_};
}

void Shellback::ExecuteIntent(Hero& hero, BattleLog& log) {
  const Intent planned = intent();
  if (planned.kind == IntentKind::kAttack) {
    const DamageResult result = hero.TakeDamage(planned.value);
    log.Add(name() + " 攻击 " + hero.name() + "，伤害 " +
            std::to_string(planned.value) + "（护盾吸收 " +
            std::to_string(result.blocked) + "，损失生命 " +
            std::to_string(result.hp_lost) + "）");
  } else if (planned.kind == IntentKind::kDefend) {
    GainBlock(planned.value);
    log.Add(name() + " 缩进硬壳，获得 " + std::to_string(planned.value) +
            " 点护盾");
  }
  attack_next_ = !attack_next_;
}

std::unique_ptr<Enemy> MakeEnemy(const EnemySpec& spec) {
  switch (spec.kind) {
    case EnemyKind::kSlime:
      return std::make_unique<Slime>(spec.max_hp, spec.value, spec.name);
    case EnemyKind::kShellback:
      return std::make_unique<Shellback>(spec.max_hp, spec.block, spec.value,
                                         spec.name);
  }
  return nullptr;
}

}  // namespace sts::combat
