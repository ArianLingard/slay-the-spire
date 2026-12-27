// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/enemy.h"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <random>
#include <string>
#include <utility>

#include "combat/battle_log.h"
#include "combat/hero.h"

namespace sts::combat {

namespace {

// Attacks `hero` and logs the outcome. A fire attack burns rattan armor.
DamageResult AttackHero(Combatant& attacker, int damage, Hero& hero,
                        BattleLog& log, bool fire = false,
                        const std::string& special = "") {
  const DamageResult result = hero.TakeAttackDamage(damage, attacker, fire);
  const std::string verb = special.empty() ? "攻击" : "使用" + special + "攻击";
  if (result.dodged) {
    log.Add(attacker.name() + " " + verb + " " + hero.name() +
            "，被闪避了");
    return result;
  }
  std::string line = attacker.name() + " " + verb + " " + hero.name() +
                     "，伤害 " + std::to_string(result.damage) +
                     "（护盾吸收 " + std::to_string(result.blocked) +
                     "，损失生命 " + std::to_string(result.hp_lost);
  if (result.thorns > 0) {
    line += "；反伤 " + std::to_string(result.thorns) +
            " 点，攻击者护盾吸收 " +
            std::to_string(result.thorns_blocked) + "，损失生命 " +
            std::to_string(result.thorns_hp_lost);
  }
  if (result.weak_applied > 0) {
    line += "；攻击者获得 " + std::to_string(result.weak_applied) + " 层虚弱";
  }
  if (result.armor_burned) {
    line += "；藤甲被火焰烧毁";
  }
  if (result.invincible) {
    line += "；无敌，伤害无效";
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

std::string TagLine(const EnemySpec& spec) {
  std::string line = "【" + TagName(spec.tag) + "】";
  if (spec.flying) {
    line += "【飞行怪】";
  }
  if (spec.special_attacker) {
    line += "【特攻怪】";
  }
  return line;
}

Enemy::Enemy(std::string name, int max_hp)
    : Combatant(std::move(name), max_hp) {}

bool Enemy::Chance(int percent) {
  std::uniform_int_distribution<int> roll(0, 99);
  return roll(rng_) < percent;
}

FlightHit Enemy::OnIncomingAttack(int* damage) {
  FlightHit hit;
  if (flying_layers_ <= 0 || !IsAlive()) {
    return hit;
  }
  *damage /= 2;
  --flying_layers_;
  hit.halved = true;
  hit.layers_left = flying_layers_;
  if (flying_layers_ == 0) {
    // The last layer is gone: flying ends and the enemy is stunned. The
    // planned intent is kept; only the hunting net cancels it.
    AddStun(1);
    hit.broken = true;
  }
  return hit;
}

bool Enemy::BreakFlying() {
  if (!flying_ || flying_layers_ <= 0) {
    return false;
  }
  flying_layers_ = 0;
  AddStun(1);
  flight_interrupted_ = true;
  return true;
}

void Enemy::ChooseNextIntent(const Hero& hero) {
  SetIntent(ChooseIntent(hero));
}

void Enemy::TakeTurn(Hero& hero, BattleLog& log) {
  TakeTurn(std::vector<Hero*>{&hero}, log);
}

void Enemy::TakeTurn(const std::vector<Hero*>& heroes, BattleLog& log) {
  const bool was_poisoned = poison() > 0;
  TickPoison();
  if (was_poisoned) {
    log.Add(name() + " 中毒发作，本回合每段攻击伤害 -2（剩余 " +
            std::to_string(poison()) + " 回合）");
  }
  const int burn_damage = TickBurn();
  if (burn_damage > 0) {
    log.Add(name() + " 受到 " + std::to_string(burn_damage) +
            " 点灼烧伤害（剩余 " + std::to_string(burn()) + " 回合）");
  }
  if (!IsAlive()) {
    log.Add(name() + " 被烧倒了");
    return;
  }
  OnTurnStart();
  // A knock-down interrupts exactly this turn's action, even when freeze
  // already skips it.
  const bool knocked_down = flight_interrupted_;
  flight_interrupted_ = false;
  std::string skip_reason;
  const bool frozen = freeze() > 0;
  if (ConsumeSkipTurn()) {
    skip_reason = frozen ? "被冰冻" : "处于固守";
  }
  if (!skip_reason.empty()) {
    log.Add(name() + " " + skip_reason + "，无法行动");
  } else if (knocked_down) {
    log.Add(name() + " 被猎网击落，眩晕，意图已取消，本次行动被取消");
  } else {
    ExecuteIntent(heroes, log);
  }
  const int healed = TickRegeneration();
  if (healed > 0) {
    log.Add(name() + " 再生回复 " + std::to_string(healed) +
            " 点生命（当前生命 " + std::to_string(hp()) + "，剩余再生 " +
            std::to_string(regeneration()) + " 层）");
  }
  EndPoisonPenalty();
  TickTurnStatuses();
}

Slime::Slime(int max_hp, int attack_damage, std::string name)
    : Enemy(std::move(name), max_hp),
      attack_damage_(std::max(0, attack_damage)) {}

Intent Slime::ChooseIntent(const Hero& /*hero*/) {
  return Intent{IntentKind::kAttack, attack_damage_, ""};
}

void Slime::ExecuteIntent(const std::vector<Hero*>& heroes, BattleLog& log) {
  const Intent& planned = intent();
  if (planned.kind != IntentKind::kAttack) {
    log.Add(name() + " 没有行动");
    return;
  }
  for (Hero* hero : heroes) {
    if (hero != nullptr && hero->IsAlive()) {
      AttackHero(*this, planned.value, *hero, log);
    }
  }
}

Shellback::Shellback(int max_hp, int block, int attack_damage,
                     std::string name)
    : Enemy(std::move(name), max_hp),
      block_(std::max(0, block)),
      attack_damage_(std::max(0, attack_damage)) {}

Intent Shellback::ChooseIntent(const Hero& /*hero*/) {
  // 只在规划时检查，玩家出牌不改变本轮已公布的意图
  if (hp() <= max_hp() / 2) {
    return Intent{IntentKind::kAttack, attack_damage_ + kShellbackCounterBonus, "反扑"};
  }
  return attack_next_ ? Intent{IntentKind::kAttack, attack_damage_, ""}
                      : Intent{IntentKind::kDefend, block_, ""};
}

void Shellback::ExecuteIntent(const std::vector<Hero*>& heroes,
                              BattleLog& log) {
  const Intent planned = intent();
  if (planned.kind == IntentKind::kAttack) {
    for (Hero* hero : heroes) {
      if (hero != nullptr && hero->IsAlive()) {
        AttackHero(*this, planned.value, *hero, log, false, planned.special);
      }
    }
  } else if (planned.kind == IntentKind::kDefend) {
    GainBlock(planned.value);
    log.Add(name() + " 缩进硬壳，获得 " + std::to_string(planned.value) +
            " 点护盾");
  }
  attack_next_ = !attack_next_;
}

Orc::Orc(int max_hp, int attack_damage, int block, int heavy_damage,
         int heavy_stun, std::string name)
    : Enemy(std::move(name), max_hp),
      attack_damage_(std::max(0, attack_damage)),
      block_(std::max(0, block)),
      heavy_damage_(std::max(0, heavy_damage)),
      heavy_stun_(std::max(0, heavy_stun)) {}

Intent Orc::ChooseIntent(const Hero& /*hero*/) {
  switch (step_) {
    case 0:
      return Intent{IntentKind::kAttack, attack_damage_, ""};
    case 1:
      return Intent{IntentKind::kDefend, block_, ""};
    default:
      return Intent{IntentKind::kAttack, heavy_damage_, "重击"};
  }
}

void Orc::ExecuteIntent(const std::vector<Hero*>& heroes, BattleLog& log) {
  const Intent planned = intent();
  if (planned.kind == IntentKind::kDefend) {
    GainBlock(planned.value);
    log.Add(name() + " 举盾防御，获得 " + std::to_string(planned.value) +
            " 点护盾");
  } else if (planned.kind == IntentKind::kAttack) {
    for (Hero* hero : heroes) {
      if (hero == nullptr || !hero->IsAlive()) continue;
      const auto result =
          AttackHero(*this, planned.value, *hero, log, false, planned.special);
      if (!planned.special.empty() && heavy_stun_ > 0 && hero->IsAlive() &&
          result.hp_lost > 0) {
        hero->AddStun(heavy_stun_);
        log.Add(hero->name() + " 被重击震晕了");
      }
    }
  }
  step_ = (step_ + 1) % 3;
}

SpecialAttacker::SpecialAttacker(int max_hp, int attack_damage,
                                 Special special, std::string name)
    : Enemy(std::move(name), max_hp),
      attack_damage_(std::max(0, attack_damage)),
      special_(std::move(special)) {}

Intent SpecialAttacker::ChooseIntent(const Hero& /*hero*/) {
  // The cooldown counts the turns planned since the special attack: while it
  // lasts the enemy can only attack normally.
  if (cooldown_ > 0) {
    --cooldown_;
  } else if (Chance(kSpecialPercent)) {
    return Intent{IntentKind::kAttack, special_.damage, special_.name};
  }
  return Intent{IntentKind::kAttack, attack_damage_, ""};
}

void SpecialAttacker::ExecuteIntent(const std::vector<Hero*>& heroes,
                                    BattleLog& log) {
  const Intent planned = intent();
  if (planned.kind != IntentKind::kAttack) {
    log.Add(name() + " 没有行动");
    return;
  }
  if (planned.special.empty()) {
    for (Hero* hero : heroes) {
      if (hero != nullptr && hero->IsAlive()) {
        AttackHero(*this, planned.value, *hero, log);
      }
    }
    return;
  }
  cooldown_ = kCooldownTurns;
  for (Hero* hero : heroes) {
    if (hero == nullptr || !hero->IsAlive()) continue;
    const DamageResult result = AttackHero(*this, planned.value, *hero, log,
                                           special_.fire, planned.special);
    if (result.hp_lost == 0 || !hero->IsAlive()) {
      continue;
    }
    if (special_.fire) {
      hero->AddBurn(kFireBurnTurns);
      log.Add(hero->name() + " 被灼烧了（" + std::to_string(hero->burn()) +
              " 层）");
    }
    if (special_.poison > 0) {
      hero->AddPoison(special_.poison);
      log.Add(hero->name() + " 中毒了（" + std::to_string(hero->poison()) +
              " 层）");
    }
  }
}

std::unique_ptr<Enemy> MakeEnemy(const EnemySpec& spec, std::uint32_t seed) {
  std::unique_ptr<Enemy> enemy;
  switch (spec.kind) {
    case EnemyKind::kSlime:
    case EnemyKind::kBat:
    case EnemyKind::kSlimeKing:
      enemy = std::make_unique<Slime>(spec.max_hp, spec.value, spec.name);
      break;
    case EnemyKind::kShellback:
      enemy = std::make_unique<Shellback>(spec.max_hp, spec.block,
                                          spec.value, spec.name);
      break;
    case EnemyKind::kOrc:
      enemy = std::make_unique<Orc>(spec.max_hp, spec.value, spec.block,
                                    spec.special_damage, spec.special_stun,
                                    spec.name);
      break;
    case EnemyKind::kSporeling:
      enemy = std::make_unique<SpecialAttacker>(
          spec.max_hp, spec.value,
          SpecialAttacker::Special{"毒攻", spec.special_damage,
                                   spec.special_poison, false},
          spec.name);
      break;
    case EnemyKind::kDragon:
      enemy = std::make_unique<SpecialAttacker>(
          spec.max_hp, spec.value,
          SpecialAttacker::Special{"火攻", spec.special_damage,
                                   spec.special_poison, true},
          spec.name);
      break;
  }
  if (enemy != nullptr) {
    enemy->set_tag(spec.tag);
    enemy->set_flying(spec.flying);
    enemy->set_flying_max(spec.flying ? spec.flying_layers : 0);
    enemy->set_special_attacker(spec.special_attacker);
    enemy->set_on_death(spec.on_death);
    enemy->SeedRandom(seed);
  }
  return enemy;
}

}  // namespace sts::combat
