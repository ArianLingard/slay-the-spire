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

namespace {

DamageResult AttackHero(Combatant& attacker, int damage, Hero& hero,
                        BattleLog& log) {
  const DamageResult result = hero.TakeAttackDamage(damage, attacker);
  std::string line = attacker.name() + " 攻击 " + hero.name() + "，伤害 " +
                     std::to_string(result.damage) + "（护盾吸收 " +
                     std::to_string(result.blocked) + "，损失生命 " +
                     std::to_string(result.hp_lost);
  if (result.thorns > 0) {
    line += "；反伤 " + std::to_string(result.thorns) +
            " 点，攻击者护盾吸收 " +
            std::to_string(result.thorns_blocked) + "，损失生命 " +
            std::to_string(result.thorns_hp_lost);
  }
  if (result.weak_applied > 0) {
    line += "；攻击者获得 " + std::to_string(result.weak_applied) + " 层虚弱";
  }
  line += "）";
  log.Add(line);
  return result;
}

}  // namespace

std::string TagName(EnemyTag tag) {
  switch (tag) {
    case EnemyTag::kMinion:
      return "杂鱼怪";
    case EnemyTag::kNormal:
      return "普通怪";
    case EnemyTag::kElite:
      return "精英怪";
    case EnemyTag::kBoss:
      return "Boss怪";
  }
  return "";
}

int GoldForTag(EnemyTag tag) {
  switch (tag) {
    case EnemyTag::kMinion:
      return 1;
    case EnemyTag::kNormal:
      return 2;
    case EnemyTag::kElite:
      return 5;
    case EnemyTag::kBoss:
      return 20;
  }
  return 0;
}

Enemy::Enemy(std::string name, int max_hp)
    : Combatant(std::move(name), max_hp) {}

void Enemy::ChooseNextIntent(const Hero& hero) {
  SetIntent(ChooseIntent(hero));
}

void Enemy::TakeTurn(Hero& hero, BattleLog& log) {
  const bool poisoned = poison() > 0;
  const int poison_damage = TickPoison();
  if (poison_damage > 0) {
    log.Add(name() + " 受到 " + std::to_string(poison_damage) +
            " 点中毒伤害（剩余 " + std::to_string(poison()) + " 层）");
  }
  if (!IsAlive()) {
    log.Add(name() + " 被毒倒了");
    return;
  }
  const int burn_damage = TickBurn();
  if (burn_damage > 0) {
    log.Add(name() + " 受到 " + std::to_string(burn_damage) +
            " 点灼烧伤害（剩余 " + std::to_string(burn()) + " 层）");
  }
  if (!IsAlive()) {
    log.Add(name() + " 被烧倒了");
    return;
  }
  OnTurnStart();
  std::string skip_reason;
  if (poisoned) {
    skip_reason = "中毒发作";
  } else {
    const bool frozen = freeze() > 0;
    const bool fortified = fortify() > 0;
    if (ConsumeSkipTurn()) {
      skip_reason = frozen ? "被冰冻" : (fortified ? "处于固守" : "");
    }
  }
  if (!skip_reason.empty()) {
    log.Add(name() + " " + skip_reason + "，无法行动");
  } else {
    ExecuteIntent(hero, log);
  }
  const int healed = TickRegeneration();
  if (healed > 0) {
    log.Add(name() + " 再生回复 " + std::to_string(healed) +
            " 点生命（当前生命 " + std::to_string(hp()) + "，剩余再生 " +
            std::to_string(regeneration()) + " 层）");
  }
  TickTurnStatuses();
}

Slime::Slime(int max_hp, int attack_damage, std::string name,
             int poison_on_hit)
    : Enemy(std::move(name), max_hp),
      attack_damage_(std::max(0, attack_damage)),
      poison_on_hit_(std::max(0, poison_on_hit)) {}

Intent Slime::ChooseIntent(const Hero& /*hero*/) const {
  return Intent{IntentKind::kAttack, attack_damage_};
}

void Slime::ExecuteIntent(Hero& hero, BattleLog& log) {
  const Intent& planned = intent();
  if (planned.kind != IntentKind::kAttack) {
    log.Add(name() + " 没有行动");
    return;
  }
  const DamageResult result =
      AttackHero(*this, planned.value, hero, log);
  // A poisonous hit that the block fully absorbed does not poison.
  if (poison_on_hit_ > 0 && hero.IsAlive() && result.hp_lost > 0) {
    hero.AddPoison(poison_on_hit_);
    log.Add(hero.name() + " 中毒了（" + std::to_string(hero.poison()) +
            " 层）");
  }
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
    AttackHero(*this, planned.value, hero, log);
  } else if (planned.kind == IntentKind::kDefend) {
    GainBlock(planned.value);
    log.Add(name() + " 缩进硬壳，获得 " + std::to_string(planned.value) +
            " 点护盾");
  }
  attack_next_ = !attack_next_;
}

StoneGuard::StoneGuard(int max_hp, int block, int attack_damage,
                       std::string name)
    : Enemy(std::move(name), max_hp),
      block_(std::max(0, block)),
      attack_damage_(std::max(0, attack_damage)) {}

Intent StoneGuard::ChooseIntent(const Hero& /*hero*/) const {
  return step_ == 2 ? Intent{IntentKind::kAttack, attack_damage_}
                    : Intent{IntentKind::kDefend, block_};
}

void StoneGuard::ExecuteIntent(Hero& hero, BattleLog& log) {
  const Intent planned = intent();
  if (planned.kind == IntentKind::kAttack) {
    AttackHero(*this, planned.value, hero, log);
  } else if (planned.kind == IntentKind::kDefend) {
    GainBlock(planned.value);
    log.Add(name() + " 举起石盾，获得 " + std::to_string(planned.value) +
            " 点护盾");
  }
  step_ = (step_ + 1) % 3;
}

Brute::Brute(int max_hp, int attack_damage, int heavy_damage,
             std::string name, int heavy_stun)
    : Enemy(std::move(name), max_hp),
      attack_damage_(std::max(0, attack_damage)),
      heavy_damage_(std::max(0, heavy_damage)),
      heavy_stun_(std::max(0, heavy_stun)) {}

Intent Brute::ChooseIntent(const Hero& /*hero*/) const {
  const int damage = heavy_next_ ? heavy_damage_ : attack_damage_;
  return Intent{IntentKind::kAttack, damage};
}

void Brute::ExecuteIntent(Hero& hero, BattleLog& log) {
  const Intent planned = intent();
  if (planned.kind != IntentKind::kAttack) {
    log.Add(name() + " 没有行动");
    return;
  }
  AttackHero(*this, planned.value, hero, log);
  if (heavy_next_ && heavy_stun_ > 0 && hero.IsAlive()) {
    hero.AddStun(heavy_stun_);
    log.Add(hero.name() + " 被重击震晕了");
  }
  heavy_next_ = !heavy_next_;
}

std::unique_ptr<Enemy> MakeEnemy(const EnemySpec& spec) {
  std::unique_ptr<Enemy> enemy;
  switch (spec.kind) {
    case EnemyKind::kSlime:
    case EnemyKind::kBat:
    case EnemyKind::kSporeling:
      enemy = std::make_unique<Slime>(spec.max_hp, spec.value, spec.name,
                                      spec.poison_on_hit);
      break;
    case EnemyKind::kShellback:
      enemy = std::make_unique<Shellback>(spec.max_hp, spec.block,
                                          spec.value, spec.name);
      break;
    case EnemyKind::kStoneGuard:
      enemy = std::make_unique<StoneGuard>(spec.max_hp, spec.block,
                                           spec.value, spec.name);
      break;
    case EnemyKind::kSlimeKing:
      enemy = std::make_unique<Brute>(spec.max_hp, spec.value,
                                      spec.heavy_damage, spec.name,
                                      spec.heavy_stun);
      break;
  }
  if (enemy != nullptr) {
    enemy->set_tag(spec.tag);
  }
  return enemy;
}

}  // namespace sts::combat
