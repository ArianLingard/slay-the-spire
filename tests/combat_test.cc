// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

// Dependency-free tests for the combat and run layers. Build and run with
// scripts/run_tests.sh.

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "combat/battle.h"
#include "combat/card.h"
#include "combat/relic.h"
#include "gallery/card_catalog.h"
#include "gallery/deck_library.h"
#include "run/hero_roster.h"
#include "run/run.h"
#include "sandbox/enemy_catalog.h"
#include "sandbox/map_library.h"

namespace {

using sts::combat::AttackCard;
using sts::combat::Battle;
using sts::combat::BattleLog;
using sts::combat::BattlePhase;
using sts::combat::Card;
using sts::combat::CardCondition;
using sts::combat::CardKind;
using sts::combat::CardSpec;
using sts::combat::DefendCard;
using sts::combat::Deck;
using sts::combat::EffectCard;
using sts::combat::Enemy;
using sts::combat::EnemyKind;
using sts::combat::EnemySpec;
using sts::combat::Hero;
using sts::combat::IntentKind;
using sts::combat::MakeCard;
using sts::combat::Orc;
using sts::combat::PlayResult;
using sts::combat::Shellback;
using sts::combat::Slime;
using sts::combat::SpecialAttacker;
using sts::combat::Target;
using sts::combat::TargetScope;
using sts::run::DeckRecipeForHero;
using sts::run::DeckRecipeForSlot;
using sts::run::HeroForSlot;
using sts::run::Run;
using sts::run::RunState;
using sts::sandbox::EdgeResult;
using sts::sandbox::LevelType;
using sts::sandbox::MapDef;
using sts::sandbox::MapLibrary;

int g_failures = 0;
int g_checks = 0;

#define CHECK(condition)                                                \
  do {                                                                  \
    ++g_checks;                                                         \
    if (!(condition)) {                                                 \
      ++g_failures;                                                     \
      std::cerr << "  FAILED " << __FILE__ << ":" << __LINE__ << ": "   \
                << #condition << "\n";                                  \
    }                                                                   \
  } while (false)

using Cards = std::vector<std::unique_ptr<Card>>;
using Enemies = std::vector<std::unique_ptr<Enemy>>;

Cards Repeat(int count, int cost, int damage) {
  Cards cards;
  for (int i = 0; i < count; ++i) {
    cards.push_back(std::make_unique<AttackCard>("打击", cost, damage));
  }
  return cards;
}

Cards RepeatDefend(int count) {
  Cards cards;
  for (int i = 0; i < count; ++i) {
    cards.push_back(std::make_unique<DefendCard>("防御", 1, 5));
  }
  return cards;
}

// Returns the hand position of `name`, or hand_size() when it is not held.
std::size_t FindInHand(const Deck& deck, const std::string& name) {
  for (std::size_t i = 0; i < deck.hand().size(); ++i) {
    if (deck.hand()[i]->name() == name) {
      return i;
    }
  }
  return deck.hand().size();
}

Enemies Slimes(int count, int hp, int attack) {
  Enemies enemies;
  for (int i = 0; i < count; ++i) {
    enemies.push_back(std::make_unique<Slime>(
        hp, attack, "史莱姆" + std::to_string(i + 1)));
  }
  return enemies;
}

// A hero, a deck and a battle that borrows them, as a Run would set up.
struct Fixture {
  Fixture(Cards cards, Enemies enemies, int hero_hp = 80,
          std::uint32_t seed = 1)
      : hero("战士", hero_hp, 3),
        deck(std::move(cards), seed),
        battle(hero, deck, std::move(enemies)) {}

  Hero hero;
  Deck deck;
  Battle battle;
};

// Plays every affordable attack card on the first enemy, then ends the turn,
// until the battle is over or `max_turns` turns passed.
void AutoPlay(Battle* battle, int max_turns = 20) {
  for (int turn = 0; turn < max_turns && !battle->IsOver(); ++turn) {
    bool played = true;
    while (played && !battle->IsOver()) {
      played = false;
      for (int i = 0; i < battle->deck().hand_size(); ++i) {
        const Card* card = battle->deck().CardAt(i);
        if (card->target() == sts::combat::TargetSide::kEnemy &&
            battle->hero().CanAfford(card->cost())) {
          played = battle->TryPlayCard(i, Target::OnEnemy(0)) ==
                   PlayResult::kOk;
          break;
        }
      }
    }
    if (!battle->IsOver()) {
      battle->EndPlayerTurn();
    }
  }
}

// The base map of a fresh install: a start level with two branches.
MapDef DefaultMap() { return MapLibrary::CreateDefault().maps().front(); }

std::unique_ptr<Run> MakeRun(std::uint32_t seed) {
  return std::make_unique<Run>(seed, 0, DefaultMap());
}

int CountName(const std::vector<CardSpec>& recipe, const std::string& name) {
  int count = 0;
  for (const CardSpec& spec : recipe) {
    if (spec.name == name) {
      ++count;
    }
  }
  return count;
}

// ---- Combatant rules -------------------------------------------------

void TestBlockAbsorbsDamageFirst() {
  Hero hero("战士", 80, 3);
  hero.GainBlock(5);
  const auto result = hero.TakeDamage(6);
  CHECK(result.blocked == 5);
  CHECK(result.hp_lost == 1);
  CHECK(hero.hp() == 79);
  CHECK(hero.block() == 0);
}

void TestDamageEdgeCases() {
  Hero hero("战士", 10, 3);
  hero.GainBlock(-4);
  CHECK(hero.block() == 0);
  hero.TakeDamage(-3);
  CHECK(hero.hp() == 10);
  hero.TakeDamage(999);
  CHECK(hero.hp() == 0);
  CHECK(!hero.IsAlive());
}

void TestBlockClearsAtOwnTurnStart() {
  Hero hero("战士", 80, 3);
  hero.GainBlock(7);
  CHECK(hero.SpendEnergy(2));
  hero.OnTurnStart();
  CHECK(hero.block() == 0);
  CHECK(hero.energy() == hero.base_energy());
}

// ---- Deck ------------------------------------------------------------

void TestDrawReshufflesDiscard() {
  Hero hero("战士", 80, 10);
  Slime slime(1000, 6);
  BattleLog log;
  Deck deck(Repeat(5, 0, 1), 7);
  deck.Reset();
  CHECK(deck.Draw(5) == 5);
  CHECK(deck.draw_pile_size() == 0);
  for (int i = 0; i < 5; ++i) {
    CHECK(deck.PlayCard(0, hero, {&slime}, log));
  }
  CHECK(deck.discard_pile_size() == 5);
  CHECK(deck.Draw(3) == 3);
  CHECK(deck.draw_pile_size() == 2);
  CHECK(deck.hand_size() == 3);
  CHECK(deck.discard_pile_size() == 0);
}

void TestDrawStopsWhenBothPilesEmpty() {
  Deck deck(Repeat(3, 1, 1), 7);
  deck.Reset();
  CHECK(deck.Draw(5) == 3);  // Fewer cards than asked: just what exists.
  CHECK(deck.Draw(1) == 0);
  CHECK(deck.hand_size() == 3);
}

void TestNoCardIsDrawnTwice() {
  Deck deck(Repeat(10, 1, 1), 3);
  deck.Reset();
  std::set<const Card*> seen;
  for (int round = 0; round < 6; ++round) {
    deck.Draw(4);
    for (const auto& card : deck.hand()) {
      seen.insert(card.get());
    }
    // Every card is in exactly one pile, so the hand holds distinct cards
    // and the total never changes.
    std::set<const Card*> in_hand;
    for (const auto& card : deck.hand()) {
      in_hand.insert(card.get());
    }
    CHECK(in_hand.size() == deck.hand().size());
    CHECK(deck.total_cards() == 10);
    deck.DiscardHand();
  }
  CHECK(seen.size() == 10);
}

// ---- Playing cards ---------------------------------------------------

void TestNotEnoughEnergyChangesNothing() {
  Fixture f(Repeat(5, 4, 6), Slimes(1, 44, 6));
  f.battle.Start();
  const int hand = f.deck.hand_size();
  const int energy = f.hero.energy();
  const std::size_t log_size = f.battle.log().entries().size();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) ==
        PlayResult::kNotEnoughEnergy);
  CHECK(f.deck.hand_size() == hand);
  CHECK(f.deck.discard_pile_size() == 0);
  CHECK(f.hero.energy() == energy);
  CHECK(f.battle.enemies()[0]->hp() == 44);
  CHECK(f.battle.log().entries().size() == log_size);
  CHECK(!f.battle.last_message().empty());
}

void TestInvalidIndexAndWrongPhase() {
  Fixture f(Repeat(5, 1, 6), Slimes(1, 44, 6));
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) ==
        PlayResult::kNotPlayerTurn);
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(99, Target::OnEnemy(0)) ==
        PlayResult::kInvalidHandIndex);
  CHECK(f.hero.energy() == 3);
  CHECK(f.deck.hand_size() == 5);
}

void TestWrongTargetSideIsRejected() {
  Cards cards;
  cards.push_back(std::make_unique<AttackCard>("打击", 1, 6));
  cards.push_back(std::make_unique<DefendCard>("防御", 1, 5));
  Fixture f(std::move(cards), Slimes(1, 44, 6));
  f.battle.Start();
  const int energy = f.hero.energy();
  for (std::size_t i = 0; i < 2; ++i) {
    const bool is_attack = f.deck.CardAt(i)->name() == "打击";
    const Target wrong = is_attack ? Target::OnHero() : Target::OnEnemy(0);
    CHECK(f.battle.TryPlayCard(i, wrong) == PlayResult::kInvalidTarget);
  }
  CHECK(f.hero.energy() == energy);
  CHECK(f.deck.hand_size() == 2);
  CHECK(f.deck.discard_pile_size() == 0);
  CHECK(f.battle.enemies()[0]->hp() == 44);
  CHECK(f.hero.block() == 0);
}

void TestMissingEnemyIndexIsRejected() {
  Fixture f(Repeat(5, 1, 6), Slimes(2, 20, 4));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(2)) ==
        PlayResult::kInvalidTarget);
  CHECK(f.hero.energy() == 3);
  CHECK(f.deck.hand_size() == 5);
  CHECK(f.battle.enemies()[0]->hp() == 20);
  CHECK(f.battle.enemies()[1]->hp() == 20);
}

void TestAttackHurtsOnlyTheChosenEnemy() {
  Fixture f(Repeat(5, 1, 6), Slimes(2, 20, 4));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(1)) == PlayResult::kOk);
  CHECK(f.deck.hand_size() == 4);
  CHECK(f.deck.discard_pile_size() == 1);
  CHECK(f.hero.energy() == 2);
  CHECK(f.battle.enemies()[0]->hp() == 20);
  CHECK(f.battle.enemies()[1]->hp() == 14);
}

void TestDefendCardAddsBlock() {
  Fixture f(RepeatDefend(5), Slimes(1, 44, 6));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.block() == 5);
  CHECK(f.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.block() == 10);
}

// ---- Turn loop and enemies ------------------------------------------

void TestEnemiesActInOrder() {
  Fixture f(Repeat(10, 1, 1), Slimes(2, 20, 6));
  f.battle.Start();
  CHECK(f.battle.turn() == 1);
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 80 - 12);
  CHECK(f.battle.phase() == BattlePhase::kPlayerTurn);
  CHECK(f.battle.turn() == 2);
  CHECK(f.hero.energy() == 3);
  CHECK(f.deck.hand_size() == 5);
  CHECK(f.deck.hand_size() + f.deck.draw_pile_size() +
            f.deck.discard_pile_size() == 10);
  // Entries: start, turn 1, play none, turn end, two attacks, turn 2.
  const auto& entries = f.battle.log().entries();
  std::size_t first = std::string::npos;
  std::size_t second = std::string::npos;
  for (std::size_t i = 0; i < entries.size(); ++i) {
    if (entries[i].find("史莱姆1 攻击") != std::string::npos) first = i;
    if (entries[i].find("史莱姆2 攻击") != std::string::npos) second = i;
  }
  CHECK(first != std::string::npos && second != std::string::npos);
  CHECK(first < second);
}

void TestBlockProtectsFromEnemyAttack() {
  Fixture f(RepeatDefend(5), Slimes(1, 44, 6));
  f.battle.Start();
  f.battle.TryPlayCard(0, Target::OnHero());
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 79);
  CHECK(f.hero.block() == 0);
}

void TestEnemiesHaveOwnIntents() {
  Enemies enemies;
  enemies.push_back(std::make_unique<Slime>(20, 6, "史莱姆"));
  enemies.push_back(std::make_unique<Shellback>(20, 7, 9, "甲壳虫"));
  Fixture f(Repeat(10, 1, 1), std::move(enemies));
  f.battle.Start();
  CHECK(f.battle.enemies()[0]->intent().kind == IntentKind::kAttack);
  CHECK(f.battle.enemies()[0]->intent().value == 6);
  CHECK(f.battle.enemies()[1]->intent().kind == IntentKind::kDefend);
  CHECK(f.battle.enemies()[1]->intent().value == 7);
}

void TestShellbackAlternatesGuardAndAttack() {
  Enemies enemies;
  enemies.push_back(std::make_unique<Shellback>(20, 7, 9, "甲壳虫"));
  Fixture f(Repeat(10, 1, 1), std::move(enemies));
  f.battle.Start();
  const Enemy& shell = *f.battle.enemies()[0];
  f.battle.EndPlayerTurn();  // Turn 1: guards.
  CHECK(f.hero.hp() == 80);
  CHECK(shell.block() == 7);
  CHECK(shell.intent().kind == IntentKind::kAttack);
  f.battle.EndPlayerTurn();  // Turn 2: clears block, then attacks.
  CHECK(f.hero.hp() == 71);
  CHECK(shell.block() == 0);
  CHECK(shell.intent().kind == IntentKind::kDefend);
}

void TestOrcCyclesAttackGuardAndHeavyAttack() {
  Enemies enemies;
  enemies.push_back(std::make_unique<Orc>(40, 8, 5, 12, 1));
  Fixture f(Repeat(10, 1, 1), std::move(enemies));
  f.battle.Start();
  const Enemy& orc = *f.battle.enemies()[0];
  CHECK(orc.intent().kind == IntentKind::kAttack);
  CHECK(orc.intent().value == 8);
  f.battle.EndPlayerTurn();  // Attack.
  CHECK(f.hero.hp() == 72);
  CHECK(orc.intent().kind == IntentKind::kDefend);
  f.battle.EndPlayerTurn();  // Guard.
  CHECK(orc.block() == 5);
  CHECK(f.hero.hp() == 72);
  CHECK(orc.intent().kind == IntentKind::kAttack);
  CHECK(orc.intent().value == 12);
  CHECK(orc.intent().special == "重击");  // Shown in the intent.
  CHECK(f.hero.stun() == 0);
  f.battle.EndPlayerTurn();  // Heavy attack stuns the hero.
  CHECK(f.hero.hp() == 60);
  CHECK(f.hero.stun() == 1);
  CHECK(orc.intent().special.empty());
  f.battle.EndPlayerTurn();  // Back to the plain attack, stun adds 2.
  CHECK(f.hero.hp() == 50);
  CHECK(f.hero.stun() == 0);
}

// Seeds `enemy` until its planned intent is (not) a special attack. The
// dice are seeded, so this finds a seed within a few tries.
bool SeedForIntent(Enemy& enemy, const Hero& hero, bool want_special) {
  for (std::uint32_t seed = 1; seed < 500; ++seed) {
    enemy.SeedRandom(seed);
    enemy.ChooseNextIntent(hero);
    if (enemy.intent().special.empty() != want_special) {
      return true;
    }
  }
  return false;
}

void TestSporelingSpecialAttackPoisons() {
  Hero hero("测试", 80, 3);
  BattleLog log;
  SpecialAttacker spore(12, 5, {"毒攻", 5, 1, false}, "孢子花");
  CHECK(SeedForIntent(spore, hero, true));
  CHECK(spore.intent().special == "毒攻");
  CHECK(spore.intent().value == 5);
  spore.TakeTurn(hero, log);
  CHECK(hero.hp() == 75);
  CHECK(hero.poison() == 1);
}
void TestBlockedPoisonHitDoesNotPoison() {
  Hero hero("测试", 80, 3);
  BattleLog log;
  SpecialAttacker spore(12, 5, {"毒攻", 5, 1, false}, "孢子花");
  CHECK(SeedForIntent(spore, hero, true));
  hero.GainBlock(10);
  spore.TakeTurn(hero, log);
  CHECK(hero.hp() == 80);  // The block took the whole hit.
  CHECK(hero.poison() == 0);
}

void TestSpecialAttackCoolsDownForTwoTurns() {
  Hero hero("测试", 200, 3);
  BattleLog log;
  int specials = 0;
  for (std::uint32_t seed = 1; seed < 40; ++seed) {
    SpecialAttacker spore(12, 5, {"毒攻", 5, 1, false}, "孢子花");
    spore.SeedRandom(seed);
    spore.ChooseNextIntent(hero);
    if (spore.intent().special.empty()) {
      continue;
    }
    ++specials;
    spore.TakeTurn(hero, log);
    // The next two plans are normal attacks whatever the dice say.
    spore.ChooseNextIntent(hero);
    CHECK(spore.intent().special.empty());
    spore.ChooseNextIntent(hero);
    CHECK(spore.intent().special.empty());
  }
  CHECK(specials > 5);  // About half of the seeds open with a special.
}

void TestDragonFireAttackBurnsRattanArmor() {
  Hero hero("测试", 80, 3);
  BattleLog log;
  const auto* entry = sts::sandbox::EnemyCatalog::Default().Find("fire_dragon");
  CHECK(entry != nullptr);
  auto dragon = sts::combat::MakeEnemy(entry->spec);
  CHECK(SeedForIntent(*dragon, hero, true));
  CHECK(dragon->intent().special == "火攻");
  hero.AddThornArmor(2);
  dragon->TakeTurn(hero, log);
  CHECK(hero.hp() == 65);
  CHECK(hero.thorn_armor() == 0);  // Fire burns the rattan armor away.
  CHECK(hero.burn() == 2);
}

void TestSpecialHitNeedsHpLoss() {
  for (int mode = 0; mode < 5; ++mode) {
    Hero hero("测试", 80, 3);
    BattleLog log;
    SpecialAttacker fire(40, 5, {"火攻", 5, 0, true}, "火龙");
    CHECK(SeedForIntent(fire, hero, true));
    hero.AddThornArmor(2);
    if (mode == 0) hero.GainBlock(4);
    if (mode == 1) hero.GainBlock(5);
    if (mode == 2) hero.GainBlock(6);
    if (mode == 3) hero.EnableDodgeNextAttack();
    if (mode == 4) hero.EnableInvincible();
    fire.TakeTurn(hero, log);
    CHECK(hero.hp() == (mode == 0 ? 79 : 80));
    CHECK(hero.thorn_armor() == (mode == 0 ? 0 : 2));
    CHECK(hero.burn() == (mode == 0 ? 2 : 0));
    CHECK(hero.TickBurn() == (mode == 0 ? 2 : 0));
    CHECK(hero.TickBurn() == (mode == 0 ? 2 : 0));
    CHECK(hero.TickBurn() == 0);
  }
  for (int block : {4, 5}) {
    Hero hero("测试", 80, 3);
    BattleLog log;
    sts::combat::Orc orc(40, 1, 1, 5, 1);
    for (int turn = 0; turn < 3; ++turn) {
      orc.ChooseNextIntent(hero);
      if (turn == 2) hero.GainBlock(block);
      orc.TakeTurn(hero, log);
    }
    CHECK(hero.stun() == (block == 4 ? 1 : 0));
    SpecialAttacker spore(12, 5, {"毒攻", 5, 1, false}, "孢子花");
    Hero target("测试", 80, 3);
    CHECK(SeedForIntent(spore, target, true));
    target.GainBlock(block);
    spore.TakeTurn(target, log);
    CHECK(target.poison() == (block == 4 ? 1 : 0));
  }
}

void TestTwoHeroBattle() {
  using sts::combat::Battle;
  using sts::combat::BattleHero;
  Hero a("战士", 80, 3);
  Hero b("猎人", 70, 3);
  Deck deck_a({}, 11);
  Deck deck_b({}, 22);
  const auto* strike = sts::gallery::CardCatalog::Default().Find("strike");
  const auto* defend = sts::gallery::CardCatalog::Default().Find("defend");
  CHECK(strike && defend);
  if (!strike || !defend) return;
  for (int i = 0; i < 12; ++i) {
    deck_a.AddCard(MakeCard(sts::gallery::ToCardSpec(*strike)));
    deck_b.AddCard(MakeCard(sts::gallery::ToCardSpec(*defend)));
  }
  sts::combat::RelicManager relics_a;
  sts::combat::RelicManager relics_b;
  relics_a.AddRelic(std::make_unique<sts::combat::MoltenBadge>());
  relics_b.AddRelic(std::make_unique<sts::combat::EmberCharm>());
  Enemies enemies = Slimes(1, 80, 6);
  Battle battle(std::vector<BattleHero>{{&a, &deck_a, &relics_a},
                                        {&b, &deck_b, &relics_b}},
                std::move(enemies));
  CHECK(battle.seats() == 2);
  battle.Start();
  // 两名英雄各自抽 5 张，首位行动的是座位 0。
  CHECK(deck_a.hand_size() == 5);
  CHECK(deck_b.hand_size() == 5);
  CHECK(battle.active_seat() == 0);
  CHECK(b.block() == 5);  // EmberCharm 开战护盾。
  CHECK(battle.TryPlayCard(1, 0, Target::OnEnemy(0)) ==
        PlayResult::kNotPlayerTurn);
  CHECK(battle.TryPlayCard(0, 0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(battle.enemies()[0]->hp() == 74);
  battle.EndPlayerTurn(0);
  CHECK(battle.phase() == BattlePhase::kPlayerTurn);
  CHECK(battle.active_seat() == 1);
  CHECK(battle.enemies()[0]->hp() == 74);  // 敌人还没行动。
  CHECK(battle.TryPlayCard(0, 0, Target::OnEnemy(0)) ==
        PlayResult::kNotPlayerTurn);
  CHECK(battle.TryPlayCard(1, 0, Target::OnHero()) == PlayResult::kOk);
  CHECK(b.block() == 10);
  battle.EndPlayerTurn(1);
  // 敌人的群攻打两名英雄：战士 6 伤，猎人护盾先吸收。
  CHECK(battle.turn() == 2);
  CHECK(battle.active_seat() == 0);
  // 战士的熔火徽章给了 2 点护盾，6 点伤害只掉 4 血；猎人的 10 点护盾全挡下。
  CHECK(a.hp() == 76);
  CHECK(b.hp() == 70);
  // 下一回合开始清盾并重新抽满 5 张。
  CHECK(deck_a.hand_size() == 5 && deck_b.hand_size() == 5);
  // 任一英雄倒下即失败。
  Hero fragile("脆皮", 2, 3);
  Deck deck_c({}, 33);
  for (int i = 0; i < 5; ++i) {
    deck_c.AddCard(MakeCard(sts::gallery::ToCardSpec(*strike)));
  }
  Hero strong("战士", 50, 3);
  Deck deck_d({}, 44);
  for (int i = 0; i < 5; ++i) {
    deck_d.AddCard(MakeCard(sts::gallery::ToCardSpec(*strike)));
  }
  Battle second(std::vector<BattleHero>{{&strong, &deck_d, nullptr},
                                        {&fragile, &deck_c, nullptr}},
                Slimes(1, 80, 6));
  second.Start();
  second.EndPlayerTurn(0);
  second.EndPlayerTurn(1);
  CHECK(second.phase() == BattlePhase::kDefeat);
  CHECK(fragile.hp() == 0);
  CHECK(strong.hp() == 44);
}

void TestAllyTargetCardsAndUltraInstinct() {
  using sts::combat::BattleHero;
  const auto& catalog = sts::gallery::CardCatalog::Default();
  const auto* defend = catalog.Find("defend");
  const auto* first_aid = catalog.Find("first_aid");
  const auto* regroup = catalog.Find("regroup");
  const auto* instinct = catalog.Find("ultra_instinct");
  CHECK(defend && first_aid && regroup && instinct);
  if (!defend || !first_aid || !regroup || !instinct) return;
  CHECK(defend->ally_target && first_aid->ally_target &&
        regroup->ally_target);
  CHECK(!instinct->ally_target && instinct->requires_spare_energy);
  const auto* strike = catalog.Find("strike");
  CHECK(strike && !strike->ally_target);
  if (!strike) return;

  // 蓝卡防御、绿卡急救、重整旗鼓可以施加在队友身上。
  Hero caster("护卫", 90, 3);
  Hero mate("武者", 70, 3);
  Deck deck_caster({}, 7);
  Deck deck_mate({}, 8);
  deck_caster.AddCard(MakeCard(sts::gallery::ToCardSpec(*defend)));
  deck_caster.AddCard(MakeCard(sts::gallery::ToCardSpec(*first_aid)));
  deck_caster.AddCard(MakeCard(sts::gallery::ToCardSpec(*regroup)));
  deck_caster.AddCard(MakeCard(sts::gallery::ToCardSpec(*strike)));
  deck_caster.AddCard(MakeCard(sts::gallery::ToCardSpec(*instinct)));
  for (int i = 0; i < 5; ++i) {
    deck_mate.AddCard(MakeCard(sts::gallery::ToCardSpec(*defend)));
  }
  Battle battle(std::vector<BattleHero>{{&caster, &deck_caster, nullptr},
                                        {&mate, &deck_mate, nullptr}},
                Slimes(1, 100, 6));
  battle.Start();
  CHECK(deck_caster.hand_size() == 5);
  mate.TakeDamage(20);
  mate.AddPoison(2);
  CHECK(mate.hp() == 50);

  // 防御指向队友：护盾加到队友身上，出牌者自己没有护盾。
  CHECK(battle.TryPlayCard(0, FindInHand(deck_caster, "防御"),
                           Target::OnHero(1)) == PlayResult::kOk);
  CHECK(mate.block() == 5);
  CHECK(caster.block() == 0);
  // 急救指向队友：队友回血。
  CHECK(battle.TryPlayCard(0, FindInHand(deck_caster, "急救"),
                           Target::OnHero(1)) == PlayResult::kOk);
  CHECK(mate.hp() == 54);
  // 重整旗鼓指向队友：清除队友的负面状态。
  CHECK(battle.TryPlayCard(0, FindInHand(deck_caster, "重整旗鼓"),
                           Target::OnHero(1)) == PlayResult::kOk);
  CHECK(mate.poison() == 0);
  // 不能施加给队友的牌指向队友时被拒绝，牌和能量都不变。
  const int energy_before = caster.energy();
  CHECK(battle.TryPlayCard(0, FindInHand(deck_caster, "自在极意"),
                           Target::OnHero(1)) == PlayResult::kInvalidTarget);
  CHECK(caster.energy() == energy_before);
  CHECK(FindInHand(deck_caster, "自在极意") < deck_caster.hand_size());
  // 打出后必须还有能量留存：3 点能量花 2 剩 1 点，可以打出。
  Hero rich("武者", 70, 3);
  Deck rich_deck({}, 13);
  for (int i = 0; i < 5; ++i) {
    rich_deck.AddCard(MakeCard(sts::gallery::ToCardSpec(*instinct)));
  }
  Battle loose(std::vector<BattleHero>{{&rich, &rich_deck, nullptr},
                                       {&mate, &deck_mate, nullptr}},
               Slimes(1, 100, 6));
  loose.Start();
  CHECK(loose.TryPlayCard(0, 0, Target::OnHero()) == PlayResult::kOk);
  CHECK(rich.energy() == 1);
  CHECK(rich.block() == 5);
  CHECK(rich.flow());

  // 只有 2 点能量时自在极意打不出去（打出后没有能量留存）。
  Hero poor("武者", 70, 2);
  Deck poor_deck({}, 9);
  for (int i = 0; i < 5; ++i) {
    poor_deck.AddCard(MakeCard(sts::gallery::ToCardSpec(*instinct)));
  }
  Hero ally("护卫", 90, 3);
  Deck ally_deck({}, 10);
  for (int i = 0; i < 5; ++i) {
    ally_deck.AddCard(MakeCard(sts::gallery::ToCardSpec(*defend)));
  }
  Battle tight(std::vector<BattleHero>{{&poor, &poor_deck, nullptr},
                                       {&ally, &ally_deck, nullptr}},
               Slimes(1, 100, 6));
  tight.Start();
  CHECK(poor.energy() == 2);
  CHECK(tight.TryPlayCard(0, 0, Target::OnHero()) ==
        PlayResult::kRequirementUnmet);
  CHECK(poor.energy() == 2);
  CHECK(poor_deck.hand_size() == 5);
  CHECK(poor.block() == 0);
  CHECK(!poor.flow());

  // 单体防御（DefendCard）同样可以给队友。
  Hero other("战士", 80, 3);
  Hero friend_hero("猎人", 70, 3);
  Deck other_deck({}, 11);
  Deck friend_deck({}, 12);
  CardSpec plain_defend;
  plain_defend.kind = CardKind::kPassive;
  plain_defend.name = "防御";
  plain_defend.cost = 1;
  plain_defend.block = 5;
  for (int i = 0; i < 5; ++i) {
    other_deck.AddCard(MakeCard(plain_defend));
    friend_deck.AddCard(MakeCard(plain_defend));
  }
  Battle third(std::vector<BattleHero>{{&other, &other_deck, nullptr},
                                       {&friend_hero, &friend_deck, nullptr}},
               Slimes(1, 100, 6));
  third.Start();
  CHECK(third.TryPlayCard(0, 0, Target::OnHero(1)) == PlayResult::kOk);
  CHECK(friend_hero.block() == 5);
  CHECK(other.block() == 0);
}

void TestFlyingLayersHalveAndBreak() {
  const auto& catalog = sts::sandbox::EnemyCatalog::Default();
  // 洞穴蝙蝠、孢子花都是普通怪；蝙蝠 1 层飞行，火龙 3 层。
  CHECK(catalog.Find("bat")->spec.tag == sts::combat::EnemyTag::kNormal);
  CHECK(catalog.Find("sporeling")->spec.tag == sts::combat::EnemyTag::kNormal);
  CHECK(catalog.Find("bat")->spec.flying_layers == 1);
  CHECK(catalog.Find("fire_dragon")->spec.flying_layers == 3);

  auto bat = sts::combat::MakeEnemy(catalog.Find("bat")->spec, 7);
  Hero hero("测试", 30, 3);
  BattleLog log;
  CHECK(bat->flying() && bat->flying_layers() == 0);
  bat->RefillFlying();
  CHECK(bat->flying_layers() == 1);
  bat->ChooseNextIntent(hero);
  // 每次受到攻击伤害减半并消耗 1 层；层数归零时眩晕，但意图保留。
  const auto hit = bat->TakeAttackDamage(4, hero);
  CHECK(hit.damage == 2);
  CHECK(hit.flight_halved && hit.flight_broken && hit.flight_layers == 0);
  CHECK(bat->flying_layers() == 0);
  CHECK(bat->stun() > 0);
  CHECK(!bat->intent_cancelled() && !bat->knocked_down());
  const int hp_before = hero.hp();
  bat->TakeTurn(hero, log);
  CHECK(hero.hp() == hp_before - 7);  // 飞行被击破不会取消意图，仍会攻击。
  CHECK(log.Last(1).size() == 1);
  if (log.Last(1).size() == 1) {
    CHECK(log.Last(1)[0].find("攻击") != std::string::npos);
  }
  // 没有层数时不再减伤，也不再打断（眩晕使此次伤害 +2）。
  const auto plain = bat->TakeAttackDamage(4, hero);
  CHECK(plain.damage == 6);
  CHECK(!plain.flight_halved && !plain.flight_broken);
  // 下一回合开局重新获得层数。
  bat->RefillFlying();
  CHECK(bat->flying_layers() == 1);

  // 只有猎网（BreakFlying）清除飞行时会取消意图并跳过本次行动。
  bat->ChooseNextIntent(hero);
  CHECK(bat->BreakFlying());
  CHECK(bat->flying_layers() == 0 && bat->stun() > 0);
  CHECK(bat->intent_cancelled() && bat->knocked_down());
  const int hp_net = hero.hp();
  bat->TakeTurn(hero, log);
  CHECK(hero.hp() == hp_net);
  CHECK(!bat->intent_cancelled() && !bat->knocked_down());
  if (log.Last(1).size() == 1) {
    CHECK(log.Last(1)[0].find("意图已取消") != std::string::npos);
  }

  // 冰冻也会取消敌人的意图；被冰冻后跳过行动，意图显示恢复。
  bat->RefillFlying();
  bat->ChooseNextIntent(hero);
  bat->AddFreeze(1);
  CHECK(bat->intent_cancelled());
  const int hp_frozen = hero.hp();
  bat->TakeTurn(hero, log);
  CHECK(hero.hp() == hp_frozen);
  CHECK(!bat->intent_cancelled());

  auto dragon = sts::combat::MakeEnemy(catalog.Find("fire_dragon")->spec, 7);
  dragon->RefillFlying();
  CHECK(dragon->flying_layers() == 3);
  CHECK(dragon->TakeAttackDamage(8, hero).flight_layers == 2);
  CHECK(dragon->TakeAttackDamage(8, hero).flight_layers == 1);
  const auto last = dragon->TakeAttackDamage(8, hero);
  CHECK(last.flight_broken && dragon->stun() > 0);
  CHECK(dragon->TakeAttackDamage(8, hero).damage == 10);  // 眩晕 +2。

  auto slime = sts::combat::MakeEnemy(catalog.Find("slime")->spec, 7);
  slime->RefillFlying();
  CHECK(!slime->flying() && slime->flying_layers() == 0);
  CHECK(slime->TakeAttackDamage(10, hero).damage == 10);
}

void TestFlyingRefillsEachRoundInBattle() {
  const auto& catalog = sts::sandbox::EnemyCatalog::Default();
  Enemies enemies;
  enemies.push_back(sts::combat::MakeEnemy(catalog.Find("fire_dragon")->spec, 3));
  Fixture f(Repeat(10, 1, 8), std::move(enemies));
  f.battle.Start();
  CHECK(f.battle.enemies()[0]->flying_layers() == 3);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->flying_layers() == 2);
  // 8 点伤害被飞行减半成 4。
  CHECK(f.battle.enemies()[0]->hp() == 70 - 4);
  f.battle.EndPlayerTurn();
  if (f.battle.phase() == BattlePhase::kPlayerTurn) {
    CHECK(f.battle.enemies()[0]->flying_layers() == 3);
  }
}

void TestSlimeKingSplitsIntoTwoSlimes() {
  const auto& catalog = sts::sandbox::EnemyCatalog::Default();
  Enemies enemies;
  enemies.push_back(sts::combat::MakeEnemy(catalog.Find("slime_king")->spec));
  Fixture f(Repeat(10, 1, 60), std::move(enemies));
  f.battle.Start();
  CHECK(f.battle.enemies()[0]->intent().value == 8);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.phase() == BattlePhase::kPlayerTurn);  // Not won yet.
  CHECK(f.battle.enemies().size() == 2);
  CHECK(f.battle.enemies()[0]->name() == "史莱姆甲");
  CHECK(f.battle.enemies()[1]->name() == "史莱姆乙");
  CHECK(f.battle.enemies()[0]->hp() == 15);
  CHECK(f.battle.enemies()[0]->on_death().empty());  // No further split.
  CHECK(f.battle.enemies()[0]->intent().value == 6);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.phase() == BattlePhase::kVictory);
  CHECK(f.battle.summary().enemies_defeated == 3);
}
void TestFrozenHeroCannotPlayAttackCards() {
  Cards cards;
  for (int i = 0; i < 3; ++i) {
    cards.push_back(std::make_unique<AttackCard>("打击", 1, 6));
  }
  for (int i = 0; i < 7; ++i) {
    cards.push_back(std::make_unique<DefendCard>("防御", 1, 5));
  }
  Fixture f(std::move(cards), Slimes(1, 50, 0));
  f.battle.Start();
  f.hero.AddFreeze(1);
  f.battle.EndPlayerTurn();  // Turn 2 begins frozen.
  CHECK(f.battle.attack_locked());
  CHECK(f.hero.freeze() == 0);
  const std::size_t strike = FindInHand(f.deck, "打击");
  const std::size_t defend = FindInHand(f.deck, "防御");
  if (strike < f.deck.hand().size()) {
    CHECK(f.battle.TryPlayCard(strike, Target::OnEnemy(0)) ==
          PlayResult::kAttackLocked);
    CHECK(f.battle.enemies()[0]->hp() == 50);
    CHECK(f.hero.energy() == 3);  // A refused play costs nothing.
  }
  if (defend < f.deck.hand().size()) {
    CHECK(f.battle.TryPlayCard(defend, Target::OnHero()) == PlayResult::kOk);
    CHECK(f.hero.block() == 5);
  }
  f.battle.EndPlayerTurn();  // The next turn is free again.
  CHECK(!f.battle.attack_locked());
}


void TestEnemyTagsAndGold() {
  CHECK(sts::combat::GoldForTag(sts::combat::EnemyTag::kMinion) == 1);
  CHECK(sts::combat::GoldForTag(sts::combat::EnemyTag::kNormal) == 2);
  CHECK(sts::combat::GoldForTag(sts::combat::EnemyTag::kElite) == 5);
  CHECK(sts::combat::GoldForTag(sts::combat::EnemyTag::kBoss) == 20);
  const auto& catalog = sts::sandbox::EnemyCatalog::Default();
  CHECK(catalog.Find("small_slime")->spec.tag ==
        sts::combat::EnemyTag::kMinion);
  CHECK(catalog.Find("stone_guard")->spec.tag ==
        sts::combat::EnemyTag::kElite);
  CHECK(catalog.Find("slime_king")->spec.tag ==
        sts::combat::EnemyTag::kElite);
  CHECK(catalog.Find("fire_dragon")->spec.tag ==
        sts::combat::EnemyTag::kBoss);
  CHECK(sts::combat::MakeEnemy(catalog.Find("fire_dragon")->spec)->tag() ==
        sts::combat::EnemyTag::kBoss);
  const std::string line =
      sts::combat::TagLine(catalog.Find("fire_dragon")->spec);
  CHECK(line.find("Boss怪") != std::string::npos);
  CHECK(line.find("飞行怪") != std::string::npos);
  CHECK(line.find("特攻怪") != std::string::npos);
  CHECK(sts::combat::TagLine(catalog.Find("slime")->spec) == "【普通怪】");
  CHECK(sts::combat::TagName(sts::combat::EnemyTag::kBoss) == "Boss怪");
}

void TestShellbackBlockAbsorbsHeroAttack() {
  Enemies enemies;
  enemies.push_back(std::make_unique<Shellback>(20, 7, 9, "甲壳虫"));
  Fixture f(Repeat(10, 1, 6), std::move(enemies));
  f.battle.Start();
  f.battle.EndPlayerTurn();  // Shellback now has 7 block.
  f.battle.TryPlayCard(0, Target::OnEnemy(0));
  CHECK(f.battle.enemies()[0]->block() == 1);
  CHECK(f.battle.enemies()[0]->hp() == 20);
}


// ---- Death, victory, defeat ------------------------------------------

void TestDeadEnemyIsRemovedAndBattleContinues() {
  Fixture f(Repeat(5, 1, 6), Slimes(2, 6, 4));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies().size() == 1);
  CHECK(f.battle.enemies()[0]->name() == "史莱姆2");
  CHECK(f.battle.phase() == BattlePhase::kPlayerTurn);
  // The survivor is now at index 0 and the removed one is gone.
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(1)) ==
        PlayResult::kInvalidTarget);
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 76);  // Only the living slime attacked.
}

void TestVictoryWhenAllEnemiesDead() {
  Fixture f(Repeat(5, 1, 6), Slimes(2, 6, 4));
  f.battle.Start();
  f.battle.TryPlayCard(0, Target::OnEnemy(0));
  CHECK(!f.battle.IsOver());
  f.battle.TryPlayCard(0, Target::OnEnemy(0));
  CHECK(f.battle.phase() == BattlePhase::kVictory);
  CHECK(f.battle.enemies().empty());
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) ==
        PlayResult::kBattleEnded);
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 80);  // Dead enemies never acted.
}

void TestDefeatStopsRemainingEnemies() {
  Enemies enemies;
  enemies.push_back(std::make_unique<Slime>(20, 100, "重击怪"));
  enemies.push_back(std::make_unique<Slime>(20, 6, "后排"));
  Fixture f(Repeat(5, 1, 1), std::move(enemies), 30);
  f.battle.Start();
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 0);
  CHECK(f.battle.phase() == BattlePhase::kDefeat);
  bool second_acted = false;
  for (const std::string& line : f.battle.log().entries()) {
    second_acted = second_acted || line.find("后排 攻击") != std::string::npos;
  }
  CHECK(!second_acted);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) ==
        PlayResult::kBattleEnded);
}

void TestSummaryCountsTheBattle() {
  Fixture f(Repeat(5, 1, 6), Slimes(2, 6, 4), 30);
  f.battle.Start();
  f.battle.EndPlayerTurn();
  f.battle.TryPlayCard(0, Target::OnEnemy(0));
  f.battle.TryPlayCard(0, Target::OnEnemy(0));
  CHECK(f.battle.phase() == BattlePhase::kVictory);
  const auto summary = f.battle.summary();
  CHECK(summary.turns == 2);
  CHECK(summary.cards_played == 2);
  CHECK(summary.enemies_defeated == 2);
  CHECK(summary.hero_hp_at_start == 30);
  CHECK(summary.hero_hp_lost == 8);
}

void TestSameSeedSameShuffle() {
  auto a = MakeRun(42);
  auto b = MakeRun(42);
  a->EnterLevel(0)->Start();
  b->EnterLevel(0)->Start();
  bool same =
      a->battle()->deck().hand_size() == b->battle()->deck().hand_size();
  for (int i = 0; same && i < a->battle()->deck().hand_size(); ++i) {
    same = a->battle()->deck().CardAt(i)->name() ==
           b->battle()->deck().CardAt(i)->name();
  }
  CHECK(same);
}

void TestLogOrder() {
  Fixture f(Repeat(5, 1, 6), Slimes(1, 44, 6));
  f.battle.Start();
  f.battle.TryPlayCard(0, Target::OnEnemy(0));
  f.battle.EndPlayerTurn();
  const auto& entries = f.battle.log().entries();
  CHECK(entries.size() == 6);
  CHECK(entries.front().find("战斗开始") != std::string::npos);
  CHECK(entries[2].find("使用「打击」") != std::string::npos);
  CHECK(entries[4].find("攻击") != std::string::npos);
}

// ---- Maps ------------------------------------------------------------

MapDef EmptyMap() { return MapDef(7, "测试"); }

// A map with one layer-1 battle level (id 0) against a small slime.
MapDef SingleLevelMap() {
  MapDef map = EmptyMap();
  const int start = map.AddNode("第一关", 1);
  map.FindMutable(start)->enemy_ids = {"small_slime"};
  return map;
}

void TestSwapRows() {
  MapDef map = EmptyMap();
  const int a = map.AddNode("甲", 1);
  const int b = map.AddNode("乙", 1);
  const int c = map.AddNode("丙", 2);
  map.AddEdge(a, c);
  CHECK(!map.SwapRows(a, b));
  map.FindMutable(a)->layout_y = 50;
  map.FindMutable(b)->layout_y = 175;
  map.FindMutable(c)->layout_y = 250;
  CHECK(!map.SwapRows(a, c));
  CHECK(!map.SwapRows(a, a));
  CHECK(!map.SwapRows(a, -1));
  CHECK(map.SwapRows(a, b));
  CHECK(map.Find(a)->layout_y == 175);
  CHECK(map.Find(b)->layout_y == 50);
  CHECK(map.Find(a)->next.at(0) == c);
  CHECK(map.Find(b)->next.empty());
  CHECK(map.SwapRows(b, a));
  CHECK(map.Find(a)->layout_y == 50);
}

void TestFitCrossings() {
  MapDef map = EmptyMap();
  auto add = [&](int layer, int y) {
    int id = map.AddNode("节点", layer);
    map.FindMutable(id)->layout_y = y;
    return id;
  };
  int a = add(1, 50), b = add(1, 150);
  int c = add(2, 150), d = add(2, 50);
  int e = add(3, 150), f = add(3, 50);
  map.AddEdge(a, c);
  map.AddEdge(b, d);
  map.AddEdge(c, e);
  map.AddEdge(d, f);
  // Changing layer 2 alone just moves the crossing into layer 3.
  CHECK(map.ReduceCrossings(250, 170));
  CHECK(map.Find(a)->layout_y == 50 && map.Find(b)->layout_y == 150);
  CHECK(map.Find(c)->layout_y == 50 && map.Find(d)->layout_y == 150);
  CHECK(map.Find(e)->layout_y == 50 && map.Find(f)->layout_y == 150);
  CHECK(map.Find(a)->next.at(0) == c);
  CHECK(!map.ReduceCrossings(250, 170));
  map.AddEdge(a, d);
  map.AddEdge(b, c);
  CHECK(!map.ReduceCrossings(250, 170));
  CHECK(map.Find(c)->layout_y == 50);
}

void TestLegacyShortcut() {
  MapLibrary loaded;
  CHECK(MapLibrary::Parse(
      "STS-MAPS 2\nmap=1\nnode=0\nlayer=1\ntype=rest\nnext=1\nnext=2\n"
      "node=1\nlayer=2\ntype=rest\nnext=2\nnode=2\nlayer=3\ntype=rest\n", &loaded));
  auto* map = loaded.FindMutable(1);
  CHECK(map->PlayProblem().find("跳层") != std::string::npos);
  CHECK(map->RemoveEdge(0, 2));
  CHECK(map->PlayProblem().empty());
  CHECK(map->AddEdge(0, 2) == EdgeResult::kSkippedLayer);
  CHECK(map->Find(0)->next.size() == 1);
}

void TestEditorDeletion() {
  MapLibrary library;
  const int id = library.AddMap("分支删除");
  auto* map = library.FindMutable(id);
  const int a = map->FirstLayer().front();
  const int b = map->AddNode("乙", 1);
  const int c = map->AddNode("丙", 2);
  const int d = map->AddNode("丁", 2);
  const int e = map->AddNode("戊", 3);
  map->AddEdge(a, c);
  map->AddEdge(a, d);
  map->AddEdge(b, c);
  map->AddEdge(c, e);
  map->AddEdge(d, e);
  CHECK(map->RemoveEdge(a, c));
  CHECK(map->ParentsOf(c) == std::vector<int>{b});
  CHECK(map->Find(a)->next == std::vector<int>{d});
  CHECK(map->RemoveNode(c));
  MapLibrary loaded;
  CHECK(MapLibrary::Parse(library.Serialize(), &loaded));
  const auto* copy = loaded.Find(id);
  CHECK(!copy->Find(c));
  CHECK(copy->Find(b)->next.empty());
  CHECK(copy->ParentsOf(e) == std::vector<int>{d});
}

void TestEdgeRules() {
  MapDef map = EmptyMap();
  const int a = map.AddNode("甲", 1);
  const int b = map.AddNode("乙", 1);
  const int c = map.AddNode("丙", 2);
  const int d = map.AddNode("丁", 3);
  CHECK(map.AddEdge(a, c) == EdgeResult::kOk);
  CHECK(map.AddEdge(b, c) == EdgeResult::kOk);  // Several predecessors.
  CHECK(map.AddEdge(c, d) == EdgeResult::kOk);
  CHECK(map.AddEdge(a, d) == EdgeResult::kSkippedLayer);
  CHECK(map.AddEdge(a, a) == EdgeResult::kSameNode);
  CHECK(map.AddEdge(a, b) == EdgeResult::kSameLayer);
  CHECK(map.AddEdge(c, a) == EdgeResult::kBackward);
  CHECK(map.AddEdge(d, a) == EdgeResult::kBackward);
  CHECK(map.AddEdge(a, c) == EdgeResult::kDuplicate);
  CHECK(map.AddEdge(a, 99) == EdgeResult::kMissingNode);
  CHECK(map.AddEdge(99, a) == EdgeResult::kMissingNode);
  // Rejected connections change nothing.
  CHECK(map.Find(a)->next.size() == 1);
  CHECK(map.ParentsOf(c).size() == 2);
  CHECK(map.ParentsOf(a).empty());
  CHECK(map.FirstLayer().size() == 2);
  CHECK(map.RemoveEdge(a, c));
  CHECK(!map.RemoveEdge(a, c));
  CHECK(map.ParentsOf(c).size() == 1);
}

void TestLayerLimits() {
  MapDef map = EmptyMap();
  CHECK(map.Find(map.AddNode("太低", 0))->layer == 1);
  CHECK(map.Find(map.AddNode("太高", 99))->layer == 2);  // One past the last.
  CHECK(!map.AddNodeWithId(50, "错", 0));
  CHECK(!map.AddNodeWithId(51, "错", sts::sandbox::kMaxLayers + 1));
  CHECK(!map.AddNodeWithId(-1, "错", 1));
  CHECK(map.AddNodeWithId(50, "对", 3));
  CHECK(!map.AddNodeWithId(50, "重复", 3));
  CHECK(map.AddNode("之后", 1) == 51);  // Ids continue after the highest.
}

void TestRemoveNodeDropsItsEdges() {
  MapDef map = EmptyMap();
  const int a = map.AddNode("甲", 1);
  const int b = map.AddNode("乙", 2);
  const int c = map.AddNode("丙", 3);
  map.AddEdge(a, b);
  map.AddEdge(b, c);
  CHECK(map.AddEdge(a, c) == EdgeResult::kSkippedLayer);
  CHECK(map.RemoveNode(b));
  CHECK(!map.RemoveNode(b));
  CHECK(map.Find(b) == nullptr);
  CHECK(map.Find(a)->next.empty());
  CHECK(map.ParentsOf(c).empty());
  CHECK(map.AddNode("新", 2) != b);  // Ids are not reused.
}

void TestDeletingALayerRenumbersTheRest() {
  MapDef map = EmptyMap();
  const int a = map.AddNode("甲", 1);
  const int b = map.AddNode("乙", 2);
  const int c = map.AddNode("丙", 3);
  const int d = map.AddNode("丁", 4);
  map.AddEdge(a, b);
  map.AddEdge(b, c);
  map.AddEdge(c, d);
  CHECK(map.LayerCount() == 4);
  CHECK(map.RemoveNode(b));  // The only level of layer 2.
  CHECK(map.LayerCount() == 3);
  CHECK(map.Find(a)->layer == 1);
  CHECK(map.Find(c)->layer == 2);  // Moved up.
  CHECK(map.Find(d)->layer == 3);
  // Connections still lead forward, and the survivors keep theirs.
  CHECK(map.Find(c)->next.size() == 1);
  CHECK(map.AddEdge(a, c) == EdgeResult::kOk);
  CHECK(map.AddEdge(c, a) == EdgeResult::kBackward);
  // A layer that still has a level stays where it is.
  const int c2 = map.AddNode("丙二", 2);
  CHECK(map.RemoveNode(c));
  CHECK(map.Find(c2)->layer == 2);
  CHECK(map.LayerCount() == 3);
  // Removing the last level of the last layer just shortens the map.
  CHECK(map.RemoveNode(d));
  CHECK(map.LayerCount() == 2);
  CHECK(map.RemoveNode(a));
  CHECK(map.Find(c2)->layer == 1);
}

void TestNewLevelCannotSkipALayer() {
  MapDef map = EmptyMap();
  CHECK(map.Find(map.AddNode("甲", 5))->layer == 1);   // Nothing yet.
  CHECK(map.Find(map.AddNode("乙", 5))->layer == 2);   // One past the last.
  CHECK(map.Find(map.AddNode("丙", 2))->layer == 2);   // Joining a layer.
  CHECK(map.LayerCount() == 2);
}

void TestParseClosesLayerGaps() {
  MapLibrary loaded;
  CHECK(MapLibrary::Parse(
      "STS-MAPS 2\nmap=1\nnode=0\nlayer=1\nnext=1\n"
      "node=1\nlayer=4\nnext=2\nnode=2\nlayer=9\n",
      &loaded));
  const MapDef* map = loaded.Find(1);
  CHECK(map->Find(0)->layer == 1);
  CHECK(map->Find(1)->layer == 2);
  CHECK(map->Find(2)->layer == 3);
}

void TestPlayProblems() {
  CHECK(DefaultMap().PlayProblem().empty());

  MapDef map = EmptyMap();
  CHECK(!map.PlayProblem().empty());  // No levels.
  const int first = map.AddNode("第一层", 1);
  const int deep = map.AddNode("深处", 2);
  map.FindMutable(deep)->enemy_ids = {"slime"};
  CHECK(!map.PlayProblem().empty());  // Layer 2 cannot be reached.
  map.AddEdge(first, deep);
  CHECK(!map.PlayProblem().empty());  // A battle without enemies.
  map.FindMutable(first)->enemy_ids = {"slime"};
  CHECK(map.PlayProblem().empty());
  map.FindMutable(deep)->enemy_ids = {"dragon"};
  CHECK(!map.PlayProblem().empty());  // Unknown enemy.
  // Non-battle levels need no enemies.
  map.FindMutable(deep)->type = LevelType::kShop;
  CHECK(map.PlayProblem().empty());
  // Two layer-1 levels are two branches, which is fine.
  const int other = map.AddNode("另一支", 1);
  map.FindMutable(other)->enemy_ids = {"slime"};
  CHECK(map.PlayProblem().empty());
}

void TestLibraryAddAndRemove() {
  MapLibrary library = MapLibrary::CreateDefault();
  CHECK(library.maps().size() == 1);
  const int id = library.AddMap("新地图");
  CHECK(library.maps().size() == 2);
  CHECK(library.Find(id)->PlayProblem().empty());  // Playable at once.
  CHECK(library.Find(id)->nodes().size() == 1);
  CHECK(library.Find(id)->nodes().front().layer == 1);
  CHECK(library.RemoveMap(id));
  CHECK(!library.RemoveMap(id));
  CHECK(library.Find(id) == nullptr);
  CHECK(library.AddMap("又一个") != id);  // Map ids are not reused.
}

void TestDefaultMapShape() {
  const MapDef map = DefaultMap();
  CHECK(map.nodes().size() == 3);
  CHECK(map.FirstLayer().size() == 2);  // Two branches to choose from.
  const auto* gate = map.Find(2);
  CHECK(gate != nullptr);
  CHECK(gate->layer == 2);
  CHECK(map.ParentsOf(2).size() == 2);  // The branches meet again.
  CHECK(gate->next.empty());
}

void TestChapterRoutes() {
  const auto map = MapLibrary::CreateChapter();
  CHECK(map.PlayProblem().empty());
  CHECK(map.nodes().size() == 4);
  CHECK(map.ParentsOf(3).size() == 2);
  for (int branch : {1, 2}) {
    Run run(7, 0, map);
    CHECK(run.EnterLevel(3) == nullptr);
    auto* battle = run.EnterLevel(0);
    CHECK(battle);
    if (!battle) return;
    // 固定高力量隔离流程测试，不改变实际关卡数值
    battle->GrantStrength(999, 12);
    battle->Start();
    AutoPlay(battle);
    const auto* first = run.Settle();
    CHECK(first && first->won);
    CHECK(run.available_levels() == std::vector<int>({1, 2}));
    const int before = run.deck().total_cards();
    CHECK(run.TakeRewardCard(0));
    CHECK(!run.TakeRewardCard(0));
    CHECK(run.deck().total_cards() == before + 1);
    if (branch == 1) {
      CHECK(run.OpenChest(1).has_value());
    } else {
      battle = run.EnterLevel(2);
      CHECK(battle);
      if (!battle) return;
      battle->GrantStrength(999, 12);
      battle->Start();
      AutoPlay(battle);
      const auto* elite = run.Settle();
      CHECK(elite && elite->won);
    }
    CHECK(run.available_levels() == std::vector<int>{3});
    CHECK(run.drops().size() == 1);
    auto copy = Run::Restore(run.Checkpoint(), 7);
    CHECK(copy && copy->available_levels() == std::vector<int>{3});
    if (!copy) return;
    CHECK(copy->drops() == run.drops());
    CHECK(copy->deck().total_cards() == before + 1);
    auto* boss = copy->EnterLevel(3);
    CHECK(boss);
    if (!boss) return;
    CHECK(boss->enemies().size() == 1);
    if (boss->enemies().empty()) return;
    CHECK(boss->enemies().at(0)->name() == "火龙");
    boss->GrantStrength(999, 12);
    boss->Start();
    AutoPlay(boss);
    const auto* final_result = copy->Settle();
    CHECK(final_result && final_result->won && final_result->run_finished);
    CHECK(copy->state() == RunState::kWon);
    CHECK(copy->reward_cards().empty());
    CHECK(copy->Checkpoint().empty());
  }
}

void TestShellbackThreshold() {
  Hero hero("测试", 40, 3);
  sts::combat::BattleLog log;
  const auto* entry = sts::sandbox::EnemyCatalog::Default().Find("shellback");
  CHECK(entry != nullptr);
  if (!entry) return;
  const auto& spec = entry->spec;
  Shellback shell(spec.max_hp, spec.block, spec.value);
  shell.TakeDamage(8);
  shell.ChooseNextIntent(hero);
  CHECK(shell.intent().kind == IntentKind::kDefend);
  shell.TakeDamage(1);
  CHECK(shell.intent().kind == IntentKind::kDefend);
  shell.TakeTurn(hero, log);
  CHECK(shell.block() == 6 && hero.hp() == 40);
  shell.ChooseNextIntent(hero);
  CHECK(shell.intent().kind == IntentKind::kAttack);
  CHECK(shell.intent().special == "反扑" && shell.intent().value == 6);
  const auto description = sts::sandbox::DescribeAction(spec);
  const auto expected = "反扑 " + std::to_string(shell.intent().value) + " 点";
  CHECK(description.find(expected) != std::string::npos);
  shell.TakeTurn(hero, log);
  CHECK(hero.hp() == 34);
}

void TestLibraryRoundTrip() {
  MapLibrary library = MapLibrary::CreateDefault();
  const int id = library.AddMap("含 \\ 特殊\n字符=的地图");
  MapDef* map = library.FindMutable(id);
  const int event = map->AddNode("事件\n第二行", 2);
  CHECK(sts::sandbox::kLevelTypeCount == 5);
  for (int i = 0; i < sts::sandbox::kLevelTypeCount; ++i) {
    CHECK(sts::sandbox::LevelTypeAt(i) != LevelType::kEvent);
  }
  map->FindMutable(event)->type = LevelType::kEvent;
  map->FindMutable(event)->layout_y = 173;
  map->FindMutable(event)->text = "描述 = 带\\和\n换行";
  const int chest = map->AddNode("宝箱", 3);
  map->FindMutable(chest)->type = LevelType::kChest;
  map->FindMutable(chest)->chest = sts::sandbox::ChestTemplate::kGolden;
  map->AddEdge(0, event);
  map->AddEdge(event, chest);
  CHECK(map->AddEdge(0, chest) == EdgeResult::kSkippedLayer);

  const std::string text = library.Serialize();
  MapLibrary loaded;
  CHECK(MapLibrary::Parse(text, &loaded));
  CHECK(loaded.Serialize() == text);
  CHECK(loaded.maps().size() == 2);
  const MapDef* copy = loaded.Find(id);
  CHECK(copy != nullptr);
  CHECK(copy->name() == map->name());
  CHECK(copy->Find(event)->text == map->Find(event)->text);
  CHECK(copy->Find(event)->title == map->Find(event)->title);
  CHECK(copy->Find(event)->type == LevelType::kEvent);
  CHECK(copy->Find(event)->layer == 2);
  CHECK(copy->Find(event)->layout_y == 173);
  CHECK(copy->Find(chest)->layout_y == -1);
  MapLibrary invalid;
  CHECK(!MapLibrary::Parse("STS-MAPS 2\nmap=1\nnode=0\nlayout_y=1\n", &invalid));
  CHECK(copy->Find(chest)->layer == 3);
  CHECK(copy->Find(chest)->chest == sts::sandbox::ChestTemplate::kGolden);
  CHECK(copy->ParentsOf(chest).size() == 1);
  CHECK(copy->PlayProblem().empty());
  // New maps get ids that are still free after loading.
  CHECK(loaded.Find(loaded.AddMap("再加")) != nullptr);
  CHECK(loaded.maps().size() == 3);
}

void TestEmptyLibraryRoundTrip() {
  MapLibrary empty;
  MapLibrary loaded = MapLibrary::CreateDefault();
  CHECK(MapLibrary::Parse(empty.Serialize(), &loaded));
  CHECK(loaded.maps().empty());
}

void TestLibraryRejectsBadText() {
  MapLibrary library = MapLibrary::CreateDefault();
  const std::string before = library.Serialize();
  CHECK(!MapLibrary::Parse("", &library));
  CHECK(!MapLibrary::Parse("not a library\n", &library));
  CHECK(!MapLibrary::Parse("STS-MAPS 2\nname=没有地图\n", &library));
  CHECK(!MapLibrary::Parse("STS-MAPS 2\nmap=1\nnode=0\nnext=5\n", &library));
  CHECK(!MapLibrary::Parse("STS-MAPS 2\nmap=1\nnode=0\ntype=huge\n", &library));
  CHECK(!MapLibrary::Parse("STS-MAPS 2\nmap=1\nnode=0\nlayer=0\n", &library));
  // A connection inside one layer, or backwards, is refused on loading.
  CHECK(!MapLibrary::Parse(
      "STS-MAPS 2\nmap=1\nnode=0\nlayer=1\nnext=1\nnode=1\nlayer=1\n",
      &library));
  CHECK(!MapLibrary::Parse(
      "STS-MAPS 2\nmap=1\nnode=0\nlayer=2\nnext=1\nnode=1\nlayer=1\n",
      &library));
  CHECK(library.Serialize() == before);  // A failed parse changes nothing.
}

void TestOldTreeFormatGainsLayers() {
  // The first file version had no layers; its start was an ordinary level.
  const std::string old_text =
      "STS-MAPS 1\nmap=3\nname=旧地图\n"
      "node=0\ntitle=起点\ntype=normal\nenemy=slime\nnext=1\nnext=2\n"
      "node=1\ntitle=甲\ntype=normal\nenemy=slime\n"
      "node=2\ntitle=乙\ntype=normal\nenemy=slime\nnext=3\n"
      "node=3\ntitle=丙\ntype=rest\n";
  MapLibrary loaded;
  CHECK(MapLibrary::Parse(old_text, &loaded));
  const MapDef* map = loaded.Find(3);
  CHECK(map != nullptr);
  CHECK(map->Find(0)->layer == 1);  // The old start became layer 1.
  CHECK(map->Find(1)->layer == 2);
  CHECK(map->Find(2)->layer == 2);
  CHECK(map->Find(3)->layer == 3);
  CHECK(map->ParentsOf(3).size() == 1);
  CHECK(map->PlayProblem().empty());
  CHECK(loaded.Serialize().find("STS-MAPS 2") == 0);
  // A cycle in the old format cannot be given layers.
  CHECK(!MapLibrary::Parse(
      "STS-MAPS 1\nmap=1\nnode=0\nnext=1\nnode=1\nnext=0\n", &loaded));
}

void TestEnemyCatalog() {
  const auto& catalog = sts::sandbox::EnemyCatalog::Default();
  CHECK(catalog.entries().size() == 8);
  CHECK(catalog.Find("slime") != nullptr);
  CHECK(catalog.Find("small_slime")->spec.max_hp == 8);
  CHECK(catalog.Find("shellback")->spec.kind == EnemyKind::kShellback);
  CHECK(catalog.Find("bat")->spec.kind == EnemyKind::kBat);
  CHECK(catalog.Find("sporeling")->spec.max_hp == 12);
  CHECK(catalog.Find("sporeling")->spec.name == "孢子花");
  CHECK(catalog.Find("bat")->spec.max_hp == 15);
  CHECK(catalog.Find("bat")->spec.tag == sts::combat::EnemyTag::kNormal);
  CHECK(catalog.Find("sporeling")->spec.tag == sts::combat::EnemyTag::kNormal);
  auto map = SingleLevelMap();
  auto* node = map.FindMutable(0);
  CHECK(map.PlayProblem().empty());
  node->enemy_ids = {"slime", "bat"};
  CHECK(map.PlayProblem().empty());  // 蝙蝠已是普通怪。
  node->type = LevelType::kEliteBattle;
  CHECK(!map.PlayProblem().empty());
  node->enemy_ids = {"slime", "small_slime", "sporeling"};
  CHECK(!map.PlayProblem().empty());
  node->enemy_ids = {"stone_guard", "sporeling"};
  CHECK(map.PlayProblem().empty());
  node->type = LevelType::kBossBattle;
  CHECK(!map.PlayProblem().empty());
  node->enemy_ids.push_back("fire_dragon");
  CHECK(map.PlayProblem().empty());
  node->enemy_ids = {"fire_dragon", "fire_dragon"};
  CHECK(!map.PlayProblem().empty());
  node->enemy_ids = {"fire_dragon", "bat", "bat", "bat", "bat"};
  CHECK(!map.PlayProblem().empty());
  CHECK(catalog.Find("shellback")->spec.value == 4);
  const auto& orc = catalog.Find("stone_guard")->spec;
  CHECK(orc.kind == EnemyKind::kOrc);
  CHECK(orc.name == "半兽人");
  CHECK(orc.max_hp == 40);
  CHECK(orc.value == 8 && orc.block == 5 && orc.special_damage == 12);
  CHECK(orc.special_stun == 1);
  const auto& king = catalog.Find("slime_king")->spec;
  CHECK(king.max_hp == 50 && king.value == 8);
  CHECK(king.on_death.size() == 2);
  const auto& dragon = catalog.Find("fire_dragon")->spec;
  CHECK(dragon.name == "火龙" && dragon.max_hp == 70);
  CHECK(dragon.value == 15 && dragon.special_damage == 15);
  CHECK(dragon.flying && dragon.special_attacker);
  CHECK(catalog.Find("bat")->spec.flying);
  CHECK(catalog.Find("sporeling")->spec.special_attacker);
  CHECK(!catalog.Find("slime")->spec.flying);
  CHECK(catalog.Find("dragon") == nullptr);
  for (const auto& entry : catalog.entries()) {
    CHECK(!sts::sandbox::DescribeAction(entry.spec).empty());
    CHECK(sts::combat::MakeEnemy(entry.spec)->max_hp() == entry.spec.max_hp);
  }
}

void TestEnemyPlacementFollowsTheLevelType() {
  using sts::combat::EnemyTag;
  using sts::sandbox::EnemyPlacementProblem;
  const auto& catalog = sts::sandbox::EnemyCatalog::Default();
  const sts::sandbox::EnemyEntry* boss = nullptr;
  for (const auto& entry : catalog.entries()) {
    const EnemyTag tag = entry.spec.tag;
    const bool low = tag == EnemyTag::kMinion || tag == EnemyTag::kNormal;
    CHECK(EnemyPlacementProblem(LevelType::kNormalBattle, {}, entry).empty() ==
          low);
    CHECK(EnemyPlacementProblem(LevelType::kEliteBattle, {}, entry).empty() ==
          (tag != EnemyTag::kBoss));
    CHECK(EnemyPlacementProblem(LevelType::kBossBattle, {}, entry).empty());
    CHECK(!EnemyPlacementProblem(LevelType::kShop, {}, entry).empty());
    if (tag == EnemyTag::kBoss) {
      boss = &entry;
    }
  }
  CHECK(boss != nullptr);  // A boss level needs a boss to offer.
  // One boss at most, but a replaced boss does not count (the caller leaves
  // it out of the list).
  CHECK(!EnemyPlacementProblem(LevelType::kBossBattle, {boss->id}, *boss)
             .empty());
  CHECK(EnemyPlacementProblem(LevelType::kBossBattle, {"slime"}, *boss)
            .empty());
  CHECK(!sts::sandbox::AllowedEnemyHint(LevelType::kNormalBattle).empty());
}

// ---- Run -------------------------------------------------------------

void TestRunStartsWithTheFirstLayer() {
  auto run = MakeRun(5);
  CHECK(run->state() == RunState::kChoosingLevel);
  CHECK(run->available_levels().size() == 2);  // Pick a branch at once.
  CHECK(run->EnterLevel(2) == nullptr);        // The gate is still locked.
  CHECK(run->EnterLevel(77) == nullptr);
  CHECK(run->state() == RunState::kChoosingLevel);
  CHECK(run->EnterLevel(0) != nullptr);
  CHECK(run->state() == RunState::kInBattle);
  CHECK(run->EnterLevel(1) == nullptr);  // Already in a battle.
  CHECK(run->Settle() == nullptr);       // Not finished yet.
}

void TestRunOnUnplayableMapOffersNothing() {
  Run run(5, 0, EmptyMap());
  CHECK(run.available_levels().empty());
  CHECK(run.EnterLevel(0) == nullptr);
}

// 第一层宝箱，第二层普通战斗，便于检查读档后不能再次开箱
MapDef ChestMap(sts::sandbox::ChestTemplate type) {
  auto map = SingleLevelMap();
  auto* chest = map.FindMutable(0);
  chest->type = LevelType::kChest;
  chest->chest = type;
  chest->enemy_ids.clear();
  const int next = map.AddNode("出口", 2);
  map.FindMutable(next)->enemy_ids = {"small_slime"};
  map.AddEdge(0, next);
  return map;
}

void TestChestRewards() {
  using sts::sandbox::ChestTemplate;
  bool with_relic = false;
  for (auto type : {ChestTemplate::kWooden, ChestTemplate::kIron,
                    ChestTemplate::kGolden}) {
    auto map = ChestMap(type);
    CHECK(map.PlayProblem().empty());
    for (int seed = 1; seed <= 24; ++seed) {
      Run run(seed, 1, map);
      CHECK(!run.PassLevel(0));
      CHECK(!run.OpenChest(-1) && !run.OpenChest(1));
      CHECK(run.gold() == 0 && run.drops().empty());
      const auto result = run.OpenChest(0);
      CHECK(result && result->type == type);
      if (!result) return;
      CHECK(run.gold() == result->gold && !result->pool_empty);
      const bool iron = type == ChestTemplate::kIron;
      CHECK(result->gold >= (type == ChestTemplate::kWooden ? 3 : iron ? 6 : 10));
      CHECK(result->gold <= (type == ChestTemplate::kWooden ? 6 : iron ? 10 : 16));
      CHECK(result->relic.has_value());
      if (result->relic) {
        using sts::combat::RelicRarity;
        const RelicRarity want = type == ChestTemplate::kWooden
                                     ? RelicRarity::kCommon
                                     : iron ? RelicRarity::kRare
                                            : RelicRarity::kLegendary;
        CHECK(result->relic->rarity == want);
        CHECK(run.HasRelic(result->relic->id));
        with_relic = true;
      }
      const auto data = run.Checkpoint();
      CHECK(!run.OpenChest(0) && !run.OpenChest(1));
      CHECK(run.Checkpoint() == data);
      auto restored = Run::Restore(data, 77);
      CHECK(restored && !restored->OpenChest(0));
      if (!restored) return;
      CHECK(restored->gold() == result->gold);
      CHECK(restored->drops() == run.drops());
      CHECK(restored->EnterLevel(1) != nullptr);
    }
  }
  CHECK(with_relic);
    // 模拟已经集齐所有掉落遗物的存档
  Run full(7, 1, ChestMap(ChestTemplate::kIron));
  auto save = full.Checkpoint();

  std::size_t start = 0;
  for (int i = 0; i < 5; ++i) {
    const auto end = save.find('\n', start);
    CHECK(end != std::string::npos);
    if (end == std::string::npos) return;
    start = end + 1;
  }

  const auto& pool = sts::combat::DropPool();
  std::string ids = std::to_string(pool.size());

  for (const auto& item : pool) {
    ids += " " + std::to_string(static_cast<int>(item.id));
  }

  save.replace(start, 1, ids);

  auto loaded = Run::Restore(save, 7);
  CHECK(loaded != nullptr);
  if (!loaded) return;

  // 遗物池耗尽后仍然发放金币
  const auto chest = loaded->OpenChest(0);

  CHECK(chest && chest->pool_empty && !chest->relic);
  CHECK(chest && chest->gold >= 6 && chest->gold <= 10 &&
        loaded->gold() == chest->gold);
  CHECK(loaded->drops().size() == pool.size());

  // 禁止重复领取
  CHECK(!loaded->OpenChest(0));
}

void TestChestChain() {
  auto map = EmptyMap();
  // 稀有遗物池共 6 件，连续 6 个铁宝箱可各抽一件。
  constexpr int count = 6;
  for (int i = 0; i < count; ++i) {
    const int id = map.AddNode("宝箱", i + 1);
    map.FindMutable(id)->type = LevelType::kChest;
    map.FindMutable(id)->chest = sts::sandbox::ChestTemplate::kIron;
    if (i) map.AddEdge(i - 1, id);
  }
  CHECK(map.PlayProblem().empty());
  Run run(42, 2, map);
  int total = 0;
  for (int id = 0; id < count; ++id) {
    const auto result = run.OpenChest(id);
    CHECK(result.has_value());
    if (!result) return;
    CHECK(!result->pool_empty);
    CHECK(result->relic.has_value());
    total += result->gold;
    CHECK(run.gold() == total);
    CHECK(!run.OpenChest(id));
  }
  CHECK(run.drops().size() == static_cast<std::size_t>(count));
  CHECK(run.state() == RunState::kWon && run.Checkpoint().empty());
}

void TestDropPool() {
  using namespace sts::combat;
  RelicManager manager;
  CHECK(DropPool().size() == 15);
  CHECK(!MakeDropRelic(RelicId::kEmberCharm));
  std::set<RelicId> ids;
  for (const auto& info : DropPool()) {
    CHECK(ids.insert(info.id).second);
    CHECK(!info.starter && !info.name.empty() && !info.description.empty());
    CHECK(manager.AddRelic(MakeDropRelic(info.id)));
    CHECK(!manager.AddRelic(MakeDropRelic(info.id)));
  }
  Hero hero("测试", 50, 3);
  hero.TakeDamage(10);
  Deck deck(Repeat(20, 0, 1), 1);
  Battle battle(hero, deck, Slimes(1, 200, 0), &manager);
  battle.Start();
  CHECK(hero.energy() == 5);
  CHECK(hero.hp() == 42 && hero.regeneration() == 2);
  CHECK(hero.dexterity() == 1 && hero.block() == 5);
  CHECK(hero.thorns() == 1 && hero.strength() == 1);
  CHECK(deck.hand_size() == 6);
  for (int i = 0; i < 3; ++i) {
    CHECK(battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  }
  CHECK(hero.strength() == 2);
  battle.EndPlayerTurn();
  CHECK(deck.hand_size() == 6 && hero.energy() == 4);
  battle.EndPlayerTurn();
  CHECK(deck.hand_size() == 5 && hero.energy() == 5);
  BattleLog log;
  hero.ClearBlock();
  manager.OnTurnEnd(hero, log);
  CHECK(hero.block() == 6);
  manager.OnTurnEnd(hero, log);
  CHECK(hero.block() == 6);
}

void TestDropSettlement() {
  for (auto type : {LevelType::kEliteBattle, LevelType::kBossBattle,
                    LevelType::kNormalBattle}) {
    auto map = SingleLevelMap();
    auto* node = map.FindMutable(0);
    node->type = type;
    if (type == LevelType::kEliteBattle) node->enemy_ids = {"stone_guard"};
    if (type == LevelType::kBossBattle) node->enemy_ids = {"fire_dragon"};
    const int next = map.AddNode("下一关", 2);
    map.FindMutable(next)->enemy_ids = {"small_slime"};
    map.AddEdge(0, next);
    CHECK(map.PlayProblem().empty());
    Run run(3, 0, map);
    auto* battle = run.EnterLevel(0);
    CHECK(battle != nullptr);
    if (!battle) return;
    battle->GrantStrength(999, 5);
    battle->Start();
    CHECK(!run.Settle());
    AutoPlay(battle);
    const auto* result = run.Settle();
    CHECK(result && result->won);
    if (!result || !result->won) return;
    const bool drops = type != LevelType::kNormalBattle;
    CHECK(result->relic_reward.has_value() == drops);
    const auto equipped = run.EquippedRelics();
    CHECK(equipped.size() == (drops ? 2u : 1u));
    if (result->relic_reward) {
      CHECK(!result->relic_reward->starter);
      CHECK(run.HasRelic(result->relic_reward->id));
      CHECK(!result->relic_reward->description.empty());
    }
    const auto gold = run.gold();
    CHECK(run.Settle() == result && run.gold() == gold);
    CHECK(run.drops().size() == (drops ? 1u : 0u));
    auto copy = Run::Restore(run.Checkpoint(), 7);
    CHECK(copy && copy->drops() == run.drops());
    if (copy && !run.drops().empty()) CHECK(copy->HasRelic(run.drops()[0]));
  }
}

void TestDropSave() {
  using namespace sts::combat;
  auto map = DefaultMap();
  const int fork = map.AddNode("岔路", 2);
  map.FindMutable(fork)->enemy_ids = {"small_slime"};
  map.AddEdge(0, fork);
  Run run(1, 0, map);
  auto data = run.Checkpoint();
  std::size_t pos = 0;
  for (int line = 0; line < 5; ++line) {
    pos = data.find('\n', pos + 1);
  }
  CHECK(pos != std::string::npos);
  if (pos == std::string::npos) return;
  auto old = data;
  old.erase(pos, 2);
  old.replace(0, 11, "SPIRE-RUN-1");
  auto legacy = Run::Restore(old, 3);
  CHECK(legacy && legacy->drops().empty());
  const auto with = [&](const std::string& record) {
    auto changed = data;
    changed.replace(pos + 1, 1, record);
    return Run::Restore(changed, 3);
  };
  CHECK(!with("2 101 101"));
  CHECK(!with("1 1"));
  CHECK(!with("1 9999"));
  CHECK(!with("-1"));
  CHECK(!with("16"));
  auto equipped = with("2 114 115");
  CHECK(equipped != nullptr);
  if (!equipped) return;
  auto* first = equipped->EnterLevel(0);
  CHECK(first != nullptr);
  if (!first) return;
  first->Start();
  first->EndPlayerTurn();
  AutoPlay(first);
  const int hp = equipped->hero().hp();
  const auto* result = equipped->Settle();
  CHECK(result && result->won);
  if (!result || !result->won) return;
  CHECK(result->compass_heal == std::min(3, 80 - hp));
  auto* normal = run.EnterLevel(0);
  normal->Start();
  AutoPlay(normal);
  const auto* base = run.Settle();
  CHECK(base && result->gold_earned == base->gold_earned + 2);
  map.FindMutable(0)->type = LevelType::kEliteBattle;
  map.FindMutable(0)->enemy_ids = {"stone_guard"};
  data = Run(1, 0, map).Checkpoint();
  std::string all = "15";
  for (const auto& item : DropPool()) {
    all += " " + std::to_string(static_cast<int>(item.id));
  }
  auto full = with(all);
  // 用同一份满池数据测试宝箱，避免构造超过地图层数上限的路线
  data = Run(1, 0, ChestMap(sts::sandbox::ChestTemplate::kGolden)).Checkpoint();
  auto rich = with(all);
  CHECK(rich != nullptr);
  if (!rich) return;
  auto chest = rich->OpenChest(0);
  CHECK(chest && !chest->relic && chest->pool_empty);
  CHECK(rich->gold() >= 10 && rich->gold() <= 16);
  CHECK(rich->drops().size() == DropPool().size());
  CHECK(full != nullptr);
  if (!full) return;
  auto* last = full->EnterLevel(0);
  CHECK(last != nullptr);
  if (!last) return;
  last->GrantStrength(999, 5);
  last->Start();
  AutoPlay(last);
  const auto* exhausted = full->Settle();
  CHECK(exhausted && exhausted->won && !exhausted->relic_reward);
  CHECK(full->drops().size() == 15);
  auto display = full->EquippedRelics();
  CHECK(display.size() == 16);
  display.clear();
  CHECK(full->EquippedRelics().size() == 16);
}

void TestStarterAssignments() {
  using sts::combat::RelicId;
  const RelicId ids[] = {RelicId::kMoltenBadge, RelicId::kEmberCharm,
                         RelicId::kQiDanTian, RelicId::kStarCrystal,
                         RelicId::kForestHeart};
  for (int slot = 0; slot < sts::run::kHeroSlotCount; ++slot) {
    Run run(5, slot, DefaultMap());
    auto copy = Run::Restore(run.Checkpoint(), 7);
    CHECK(copy != nullptr);
    if (!copy) return;
    for (auto id : ids) {
      CHECK(run.HasRelic(id) == (id == ids[slot]));
      CHECK(copy->HasRelic(id) == (id == ids[slot]));
    }
  }
  auto custom = HeroForSlot(1);
  custom.max_hp = 42;
  Run other(5, custom, DefaultMap());
  CHECK(!other.HasRelic(RelicId::kEmberCharm));
  custom = HeroForSlot(0);
  custom.card_ids = {"strike"};
  Run named(5, custom, DefaultMap());
  CHECK(!named.HasRelic(RelicId::kMoltenBadge));
  CHECK(named.EquippedRelics().empty());
}

// 测试遗物只记录回合结束事件，便于检查优先级和重复触发
class TurnEndProbe final : public sts::combat::Relic {
 public:
  TurnEndProbe(sts::combat::RelicId id, int priority, std::string name)
      : info_{id, sts::combat::RelicCategory::kDefense,
              sts::combat::RelicRarity::kCommon, name, "", false, priority} {}

  const sts::combat::RelicInfo& info() const override { return info_; }

  void OnTurnEnd(Hero&, BattleLog& log) override { log.Add(Name()); }

 private:
  sts::combat::RelicInfo info_;
};

void TestTurnEndOrder() {
  using sts::combat::RelicId;
  sts::combat::RelicManager manager;
  manager.AddRelic(std::make_unique<TurnEndProbe>(RelicId::kEmberCharm, 20, "B"));
  manager.AddRelic(std::make_unique<TurnEndProbe>(RelicId::kMoltenBadge, 10, "A"));
  manager.AddRelic(std::make_unique<TurnEndProbe>(RelicId::kStarCrystal, 20, "C"));
  Hero hero("测试", 30, 3);
  Deck deck(Repeat(5, 1, 6), 1);
  Battle battle(hero, deck, Slimes(1, 20, 0), &manager);
  battle.EndPlayerTurn();
  battle.Start();
  battle.EndPlayerTurn();
  std::string order;
  for (const auto& line : battle.log().entries()) {
    if (line == "A" || line == "B" || line == "C") order += line;
  }
  CHECK(order == "ABC");
}

void TestBadge() {
  sts::combat::RelicManager manager;
  CHECK(!manager.AddRelic(nullptr));
  CHECK(manager.AddRelic(std::make_unique<sts::combat::MoltenBadge>()));
  CHECK(!manager.AddRelic(std::make_unique<sts::combat::MoltenBadge>()));
  Hero hero("战士", 80, 3);
  CardSpec blade;
  blade.name = "群毒";
  blade.cost = 1;
  blade.damage = 1;
  blade.poison = 1;
  blade.scope = TargetScope::kAllEnemies;
  Cards cards;
  for (int i = 0; i < 5; ++i) cards.push_back(MakeCard(blade));
  Deck deck(std::move(cards), 1);
  Battle battle(hero, deck, Slimes(2, 100, 0), &manager);
  battle.Start();
  CHECK(battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kInvalidTarget);
  CHECK(hero.block() == 0);
  CHECK(hero.SpendEnergy(3));
  CHECK(battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kNotEnoughEnergy);
  CHECK(hero.block() == 0);
  hero.GainEnergy(3);
  CHECK(battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(hero.block() == 2);
  CHECK(battle.enemies()[0]->poison() == 1);
  CHECK(battle.enemies()[1]->poison() == 1);
  const auto lines = battle.log().Last(1);
  CHECK(lines.size() == 1);
  if (lines.size() == 1) {
    CHECK(lines[0] == "[遗物] 熔火徽章：获得2点护盾（当前2）");
  }
  CHECK(battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(hero.block() == 2);
  CHECK(battle.enemies()[0]->poison() == 2);
  battle.EndPlayerTurn();
  const int before = battle.enemies()[0]->poison();
  CHECK(battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(hero.block() == 2);
  CHECK(battle.enemies()[0]->poison() == before + 1);
}

void TestStarCrystal() {
  sts::combat::RelicManager manager;
  manager.AddRelic(std::make_unique<sts::combat::StarCrystal>());
  Hero hero("法师", 65, 3);
  for (const std::string id : {"frost", "spark", "quick_step", "first_aid"}) {
    const auto* entry = sts::gallery::CardCatalog::Default().Find(id);
    CHECK(entry != nullptr);
    if (!entry) return;
    const auto spec = sts::gallery::ToCardSpec(*entry);
    Cards cards;
    for (int i = 0; i < 6; ++i) cards.push_back(MakeCard(spec));
    Deck deck(std::move(cards), 1);
    Battle battle(hero, deck, Slimes(1, 100, 0), &manager);
    battle.Start();
    const Target target = spec.kind == CardKind::kSkill ? Target::OnHero()
                                                       : Target::OnEnemy(0);
    for (int i = 0; i < 2; ++i) {
      const auto result = battle.TryPlayCard(0, target);
      if (i == 0) {
        CHECK(battle.log().Last(1) == std::vector<std::string>{
            "[遗物] 星辉水晶：获得1点能量（当前" +
            std::to_string(4 - spec.cost) + "）"});
      }
      if (id == "quick_step") {
        CHECK(result == PlayResult::kAwaitingRedraw);
        CHECK(battle.TryPlayCard(0, target) == PlayResult::kAwaitingRedraw);
        CHECK(battle.ChooseRedraw(0));
      } else {
        CHECK(result == PlayResult::kOk);
      }
      CHECK(hero.energy() == 3 - spec.cost + (i == 0 ? 1 : 0));
      battle.EndPlayerTurn();
    }
  }
}

void TestForestHeart() {
  sts::combat::RelicManager manager;
  manager.AddRelic(std::make_unique<sts::combat::ForestHeart>());
  for (int loss : {0, 1, 8}) {
    Hero hero("猎人", 70, 3);
    hero.TakeDamage(loss);
    Deck deck(Repeat(5, 1, 6), 1);
    Battle battle(hero, deck, Slimes(1, 2, 0), &manager);
    battle.Start();
    CHECK(battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
    CHECK(battle.phase() == BattlePhase::kVictory);
    battle.EndPlayerTurn();
    CHECK(battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kBattleEnded);
    CHECK(hero.hp() == (loss == 8 ? 65 : 70));
    const int healed = loss == 8 ? 3 : loss;
    CHECK(battle.log().Last(1) == std::vector<std::string>{
        "[遗物] 森林之心：恢复" + std::to_string(healed) +
        "点生命（当前" + std::to_string(hero.hp()) + "/70）"});
  }
  Hero hero("猎人", 1, 3);
  Deck deck(Repeat(5, 1, 6), 1);
  Battle battle(hero, deck, Slimes(1, 20, 10), &manager);
  battle.Start();
  battle.EndPlayerTurn();
  CHECK(battle.phase() == BattlePhase::kDefeat);
  CHECK(hero.hp() == 0);
}

void TestGuardStarterRelic() {
  Run guard(5, 1, DefaultMap());
  Battle* first = guard.EnterLevel(0);
  CHECK(first != nullptr);
  if (!first) return;
  first->Start();
  CHECK(guard.hero().block() == 5);
  first->Start();
  CHECK(guard.hero().block() == 5);
  first->EndPlayerTurn();
  CHECK(guard.hero().block() == 0);
  AutoPlay(first);
  const auto* result = guard.Settle();
  CHECK(result && result->won);
  if (!result || !result->won) return;
  auto restored = Run::Restore(guard.Checkpoint(), 7);
  CHECK(restored != nullptr);
  if (!restored) return;
  for (Run* run : {&guard, restored.get()}) {
    Battle* next = run->EnterLevel(2);
    CHECK(next != nullptr);
    if (!next) return;
    next->Start();
    CHECK(run->hero().block() == 5);
  }

  Run warrior(5, 0, DefaultMap());
  warrior.EnterLevel(0)->Start();
  CHECK(warrior.hero().block() == 0);
}

void TestRunWinOpensTheSuccessors() {
  auto run = MakeRun(5);
  run->EnterLevel(0)->Start();
  AutoPlay(run->battle());
  CHECK(run->battle()->phase() == BattlePhase::kVictory);
  const int hp_after = run->hero().hp();
  const auto* settlement = run->Settle();
  CHECK(settlement != nullptr);
  CHECK(settlement->won);
  CHECK(!settlement->run_finished);
  CHECK(settlement->hero_hp == hp_after);
  CHECK(run->state() == RunState::kChoosingLevel);
  CHECK(run->available_levels().size() == 1);  // Only the gate follows.
  CHECK(run->available_levels().front() == 2);
  CHECK(run->cleared_levels().size() == 1);
  CHECK(run->Settle() == settlement);  // Idempotent.
  CHECK(run->cleared_levels().size() == 1);
  // The other branch is not on the path any more.
  CHECK(run->EnterLevel(1) == nullptr);
}

void TestHeroHpAndDeckCarryOver() {
  auto run = MakeRun(5);
  run->EnterLevel(0)->Start();
  AutoPlay(run->battle());
  run->Settle();
  const int hp_after_first = run->hero().hp();
  CHECK(run->hero().block() == 0);
  CHECK(run->hero().energy() == run->hero().base_energy());

  auto* second = run->EnterLevel(2);
  CHECK(second != nullptr);
  CHECK(run->hero().hp() == hp_after_first);  // Not healed between levels.
  second->Start();
  CHECK(second->summary().hero_hp_at_start == hp_after_first);
  // All ten cards are gathered again: hand + draw pile hold the whole deck.
  CHECK(run->deck().total_cards() == 10);
  CHECK(run->deck().hand_size() + run->deck().draw_pile_size() == 10);
  CHECK(run->deck().discard_pile_size() == 0);
  CHECK(second->enemies().size() == 1);
}

void TestDuplicateEnemiesGetSuffixes() {
  auto run = MakeRun(5);
  auto* forest = run->EnterLevel(0);
  CHECK(forest != nullptr);
  CHECK(forest->enemies().size() == 2);
  CHECK(forest->enemies()[0]->name() != forest->enemies()[1]->name());
  CHECK(forest->enemies()[0]->name().find("小史莱姆") == 0);
}

void TestRunWonAfterLastLevel() {
  auto run = MakeRun(11);
  run->EnterLevel(0)->Start();
  AutoPlay(run->battle());
  run->Settle();
  CHECK(run->EnterLevel(2) != nullptr);
  run->battle()->Start();
  AutoPlay(run->battle());
  if (run->battle()->phase() == BattlePhase::kVictory) {
    const auto* settlement = run->Settle();
    CHECK(settlement->run_finished);
    CHECK(run->state() == RunState::kWon);
    CHECK(run->available_levels().empty());
    CHECK(run->EnterLevel(1) == nullptr);
  } else {
    CHECK(run->Settle()->run_finished);
    CHECK(run->state() == RunState::kLost);
  }
}

void TestRunLostWhenHeroDies() {
  auto run = MakeRun(5);
  run->EnterLevel(1)->Start();  // Shellback and a small slime.
  for (int i = 0; i < 30 && !run->battle()->IsOver(); ++i) {
    run->battle()->EndPlayerTurn();  // Never play a card.
  }
  CHECK(run->battle()->phase() == BattlePhase::kDefeat);
  const auto* settlement = run->Settle();
  CHECK(settlement != nullptr);
  CHECK(!settlement->won);
  CHECK(settlement->run_finished);
  CHECK(run->state() == RunState::kLost);
  CHECK(run->available_levels().empty());
  CHECK(run->EnterLevel(0) == nullptr);
}

void TestNonBattleLevelsArePassedThrough() {
  MapDef map = SingleLevelMap();
  const int rest = map.AddNode("商店", 2);
  map.FindMutable(rest)->type = LevelType::kShop;
  const int event = map.AddNode("事件", 3);
  map.FindMutable(event)->type = LevelType::kEvent;
  map.AddEdge(0, rest);
  map.AddEdge(rest, event);
  CHECK(map.PlayProblem().empty());

  Run run(3, 0, map);
  CHECK(!run.PassLevel(0));  // A battle is not passed through.
  run.EnterLevel(0)->Start();
  AutoPlay(run.battle());
  CHECK(run.battle()->phase() == BattlePhase::kVictory);
  run.Settle();
  CHECK(run.EnterLevel(rest) == nullptr);  // Nothing to fight there.
  CHECK(!run.PassLevel(event));            // Not reachable yet.
  CHECK(run.PassLevel(rest));
  CHECK(run.state() == RunState::kChoosingLevel);
  CHECK(run.PassLevel(event));
  CHECK(run.state() == RunState::kWon);
  CHECK(run.cleared_levels().size() == 3);
}

// A battle level, a shop and a last battle, with a settled first win.
std::unique_ptr<Run> RunAtShop(std::uint32_t seed, int* rest_id) {
  MapDef map = SingleLevelMap();
  map.FindMutable(0)->enemy_ids = {"small_slime", "slime"};
  *rest_id = map.AddNode("商店", 2);
  map.FindMutable(*rest_id)->type = LevelType::kShop;
  const int last = map.AddNode("终点", 3);
  map.FindMutable(last)->enemy_ids = {"small_slime"};
  map.AddEdge(0, *rest_id);
  map.AddEdge(*rest_id, last);
  auto run = std::make_unique<Run>(seed, 0, map);
  run->EnterLevel(0)->Start();
  AutoPlay(run->battle());
  run->Settle();
  return run;
}

void TestRunCheckpoint() {
  int shop = 0;
  auto run = RunAtShop(7, &shop);
  CHECK(run->TakeRewardCard(1));
  const auto after_win = Run::Restore(run->Checkpoint(), 12);
  CHECK(after_win != nullptr);
  if (!after_win) return;
  CHECK(after_win->hero_slot() == 0);
  CHECK(after_win->hero().hp() == run->hero().hp());
  CHECK(after_win->gold() == run->gold());
  CHECK(after_win->deck().total_cards() == run->deck().total_cards());
  CHECK(after_win->reward_cards().empty());
  CHECK(after_win->cleared_levels() == run->cleared_levels());
  CHECK(after_win->current_level() == 0);
  CHECK(!after_win->EnterLevel(0));
  CHECK(after_win->EnterShop(shop));
  after_win->AddGold(30);
  CHECK(after_win->Buy(sts::run::ShopItem::kStrengthPotion).ok);
  CHECK(after_win->Buy(sts::run::ShopItem::kAdrenaline).ok);
  CHECK(after_win->LeaveShop());
  CHECK(after_win->AtShopStop());
  CHECK(!after_win->EnterLevel(2));
  const auto paused = Run::Restore(after_win->Checkpoint(), 10);
  CHECK(paused && paused->AtShopStop());
  CHECK(after_win->EnterShop(shop));
  CHECK(!after_win->AdvanceShop());
  CHECK(after_win->LeaveShop());
  CHECK(after_win->AdvanceShop());
  CHECK(!after_win->AdvanceShop());
  const int last = after_win->available_levels().front();
  const auto data = after_win->Checkpoint(last);
  const auto resume = Run::Restore(data, 9);
  CHECK(resume != nullptr);
  if (!resume) return;
  CHECK(resume->strength_potion_pending());
  CHECK(resume->gold() == after_win->gold());
  CHECK(resume->deck().AllCardNames() == after_win->deck().AllCardNames());
  CHECK(resume->resume_level() == last);
  CHECK(resume->EnterLevel(last) != nullptr);
  CHECK(resume->Checkpoint().empty());
  resume->battle()->Start();
  AutoPlay(resume->battle());
  CHECK(resume->Settle() != nullptr);
  CHECK(resume->Checkpoint().empty());
  CHECK(!Run::Restore(data.substr(0, data.size() / 2), 7));
  CHECK(!Run::Restore("FINISHED\n", 7));
  CHECK(after_win->Checkpoint(0).empty());
}

void TestCustomCheckpoint() {
  auto map = SingleLevelMap();
  const int alt = map.AddNode("分支", 1);
  map.FindMutable(alt)->enemy_ids = {"small_slime"};
  map.set_name("快照 = 地图");
  auto hero = sts::run::HeroForSlot(2);
  hero.name = "自定义 \"英雄\"";
  hero.card_ids = {"strike", "strike", "adrenaline"};
  Run run(7, hero, map);
  const auto data = run.Checkpoint(alt);
  map.RemoveNode(alt);
  auto copy = Run::Restore(data, 1);
  CHECK(copy != nullptr);
  if (!copy) return;
  CHECK(copy->hero_slot() == -1);
  CHECK(copy->hero_template().card_ids == hero.card_ids);
  CHECK(copy->hero().name() == hero.name);
  CHECK(copy->map().name() == "快照 = 地图");
  CHECK(copy->available_levels().size() == 2);
  CHECK(copy->resume_level() == alt);
  CHECK(copy->Checkpoint() == data);
}

void TestVictoryPaysGoldByEnemyTag() {
  int rest = 0;
  auto run = RunAtShop(7, &rest);
  const auto* settlement = run->Settle();
  CHECK(settlement->won);
  CHECK(settlement->gold_earned == 3);  // 杂鱼怪 1 + 普通怪 2.
  CHECK(settlement->gold_total == 3);
  CHECK(run->gold() == 3);
}

void TestRelicRecommendations() {
  sts::run::RewardCard card;
  CHECK(card.Weight() == 1);
  card.reason = "职业";
  CHECK(card.Weight() == 2);
  card.synergy = "遗物";
  CHECK(card.Weight() == 3);
  card.reason.clear();
  CHECK(card.Weight() == 2);

  // 自定义卡组只缺三张牌，避免依赖随机抽取顺序
  auto hero = HeroForSlot(0);
  for (const auto& entry : sts::gallery::CardCatalog::Default().entries()) {
    if (entry.kind == CardKind::kConsumable || entry.id == "impact" ||
        entry.id == "iron_wall" || entry.id == "heavy_blade") continue;
    hero.card_ids.push_back(entry.id);
  }
  Run base(7, hero, DefaultMap());
  auto data = base.Checkpoint();
  // SPIRE-RUN-2 第六行记录掉落遗物，测试只修改内存字符串
  std::size_t pos = 0;
  for (int i = 0; i < 5; ++i) {
    pos = data.find('\n', pos + 1);
    CHECK(pos != std::string::npos);
    if (pos == std::string::npos) return;
  }
    // 根据遗物编号构造测试存档
  auto restore = [&](const std::string& ids) {
    auto copy = data;
    copy.replace(pos + 1, 1, ids);
    return Run::Restore(copy, 7);
  };

  // 拒绝重复遗物和不存在的遗物编号
  CHECK(!restore("2 104 104"));
  CHECK(!restore("1 999"));

  // 检查三张候选牌的推荐理由
  auto check = [&](const std::string& ids, std::string impact,
                   std::string wall, std::string heavy) {
    auto run = restore(ids);
    CHECK(run != nullptr);
    if (!run) return;
    auto* battle = run->EnterLevel(0);
    CHECK(battle != nullptr);
    if (!battle) return;
    battle->GrantStrength(999, 10);
    battle->Start();
    AutoPlay(battle);
    const auto* result = run->Settle();
    CHECK(result && result->won);
    CHECK(run->reward_cards().size() == 3);
    for (const auto& reward : run->reward_cards()) {
      CHECK(reward.reason.empty());
            const auto& name = reward.card_id == "impact" ? impact :
                         reward.card_id == "iron_wall" ? wall : heavy;

      CHECK(reward.Weight() == (name.empty() ? 1 : 2));

      if (name.empty()) {
        CHECK(reward.synergy.empty());
      } else {
        CHECK(reward.synergy.find(name) != std::string::npos);
      }
    }
  };

  // 参数依次为存档遗物、冲击、铜墙铁壁、重击的预期推荐理由
  check("0", "", "", "");
  check("3 104 108 110", "旧手札", "流云绸", "铸铁印");
  check("2 105 101", "赤羽笔", "朝露电池", "朝露电池");
  check("3 111 105 102", "星图卷", "潮汐钟", "潮汐钟");
  check("5 111 110 101 102 103", "旧手札", "曜石核心", "曜石核心");
}

void TestRewardPreferences() {
  const auto& catalog = sts::gallery::CardCatalog::Default();
  for (int slot = 0; slot < sts::run::kHeroSlotCount; ++slot) {
    bool recommended = false;
    bool other = false;
    for (int seed = 1; seed <= 24; ++seed) {
      Run run(seed, slot, DefaultMap());
      auto* battle = run.EnterLevel(0);
      if (!battle) {
        CHECK(false);
        return;
      }
      battle->GrantStrength(999, 5);
      battle->Start();
      AutoPlay(battle);
      const auto* result = run.Settle();
      CHECK(result && result->won && run.reward_cards().size() == 3);
      std::set<std::string> ids;
      for (const auto& reward : run.reward_cards()) {
        CHECK(ids.insert(reward.card_id).second);
        const auto* entry = catalog.Find(reward.card_id);
        CHECK(entry && entry->kind != CardKind::kConsumable);
        if (reward.reason.empty()) other = true;
        else recommended = true;
        if (slot == 3 && entry) {
          CHECK(!reward.reason.empty() == (entry->kind == CardKind::kSkill ||
                entry->burn > 0 || entry->freeze > 0));
        }
      }
    }
    CHECK(recommended && other);
  }
}

void TestSmallRewardPool() {
  for (int count = 0; count <= 2; ++count) {
    auto hero = HeroForSlot(0);
    for (const auto& entry : sts::gallery::CardCatalog::Default().entries()) {
      if (entry.kind == CardKind::kConsumable) continue;
      if (count >= 1 && entry.id == "heavy_blade") continue;
      if (count == 2 && entry.id == "first_aid") continue;
      hero.card_ids.push_back(entry.id);
    }
    Run run(7, hero, DefaultMap());
    auto* battle = run.EnterLevel(0);
    CHECK(battle != nullptr);
    if (!battle) return;
    battle->GrantStrength(999, 10);
    battle->Start();
    AutoPlay(battle);
    const auto* result = run.Settle();
    CHECK(result && result->won);
    CHECK(run.reward_cards().size() == static_cast<std::size_t>(count));
    for (const auto& reward : run.reward_cards()) CHECK(reward.reason.empty());
    CHECK(!run.TakeRewardCard(count));
    if (count > 0) {
      CHECK(run.TakeRewardCard(0));
      CHECK(!run.TakeRewardCard(0));
    }
  }
}

void TestRewardCardsAreNewAndTakenOnce() {
  int rest = 0;
  auto run = RunAtShop(7, &rest);
  CHECK(run->reward_cards().size() == 3);
  const auto names = run->deck().AllCardNames();
  for (const auto& reward : run->reward_cards()) {
    const auto* entry =
        sts::gallery::CardCatalog::Default().Find(reward.card_id);
    CHECK(entry != nullptr);
    CHECK(std::find(names.begin(), names.end(), entry->name) == names.end());
  }
  CHECK(run->reward_cards()[0].card_id != run->reward_cards()[1].card_id);
  const int before = run->deck().total_cards();
  CHECK(!run->TakeRewardCard(3));
  CHECK(run->TakeRewardCard(2));  // Any one of the three.
  CHECK(!run->TakeRewardCard(2));
  CHECK(!run->TakeRewardCard(0));  // But only one.
  CHECK(run->deck().total_cards() == before + 1);
  // Entering the next level closes the offer.
  CHECK(run->EnterShop(rest));
  CHECK(run->reward_cards().empty());
}

void TestShopStockRoundTripAndPurchases() {
  using sts::run::ShopItem;
  MapLibrary library;
  const int id = library.AddMap("独立商店");
  auto* map = library.FindMutable(id);
  const int second = map->AddNode("空店", 2);
  map->AddEdge(0, second);
  auto* first = map->FindMutable(0);
  first->type = LevelType::kShop;
  first->enemy_ids.clear();
  first->shop_stock.reset();
  first->shop_stock.set(static_cast<std::size_t>(ShopItem::kGoldenBell));
  auto* empty = map->FindMutable(second);
  empty->type = LevelType::kShop;
  empty->shop_stock.reset();
  MapLibrary loaded;
  CHECK(MapLibrary::Parse(library.Serialize(), &loaded));
  CHECK(loaded.Serialize() == library.Serialize());
  Run run(7, 0, *loaded.Find(id));
  run.AddGold(40);
  CHECK(run.EnterShop(0));
  CHECK(run.ShopOffers(ShopItem::kGoldenBell));
  CHECK(!run.ShopOffers(ShopItem::kRattanArmor));
  const int before = run.deck().total_cards();
  CHECK(!run.Buy(ShopItem::kRattanArmor).ok);
  CHECK(run.gold() == 40);
  CHECK(run.Buy(ShopItem::kGoldenBell).ok);
  CHECK(run.gold() == 30);
  CHECK(run.deck().total_cards() == before + 1);
  CHECK(run.LeaveShop());
  CHECK(run.AdvanceShop());
  CHECK(run.EnterShop(second));
  CHECK(!run.Buy(ShopItem::kGoldenBell).ok);
  CHECK(!run.Buy(static_cast<ShopItem>(99)).ok);
  CHECK(run.gold() == 30);
  CHECK(run.LeaveShop());
  CHECK(run.AdvanceShop());
  CHECK(run.state() == RunState::kWon);
  const std::string old = "STS-MAPS 2\nmap=1\nnode=0\ntype=rest\n";
  CHECK(MapLibrary::Parse(old, &loaded));
  CHECK(loaded.Find(1)->Find(0)->shop_stock.all());
  CHECK(!MapLibrary::Parse(old + "shop_stock=00002x\n", &loaded));
  // 只有 6 位的旧文件缺少的猎网按已上架补齐。
  CHECK(MapLibrary::Parse(old + "shop_stock=010101\n", &loaded));
  CHECK(loaded.Find(1)->Find(0)->shop_stock.to_string() == "01010111");
}

void TestShopNeedsARestPointAndGold() {
  int rest = 0;
  auto run = RunAtShop(7, &rest);
  CHECK(!run->Buy(sts::run::ShopItem::kHealPotion).ok);  // Not at a rest.
  CHECK(!run->EnterShop(0));  // A battle level is no shop.
  CHECK(run->EnterShop(rest));
  CHECK(run->shop_level() == rest);
  const auto poor = run->Buy(sts::run::ShopItem::kRattanArmor);
  CHECK(!poor.ok);  // 3 gold, the armor costs 6.
  CHECK(run->gold() == 3);
  CHECK(sts::run::ShopPrice(sts::run::ShopItem::kHealPotion) == 4);
  CHECK(sts::run::ShopPrice(sts::run::ShopItem::kStrengthPotion) == 8);
  CHECK(sts::run::ShopPrice(sts::run::ShopItem::kMagicPotion) == 8);
  CHECK(sts::run::ShopPrice(sts::run::ShopItem::kRattanArmor) == 6);
  CHECK(sts::run::ShopPrice(sts::run::ShopItem::kAdrenaline) == 4);
  CHECK(sts::run::ShopPrice(sts::run::ShopItem::kGoldenBell) == 10);
  CHECK(sts::run::ShopPrice(sts::run::ShopItem::kHuntingNet) == 10);
  CHECK(sts::run::ShopPrice(sts::run::ShopItem::kBloodPact) == 10);
  CHECK(run->LeaveShop());
  CHECK(run->AdvanceShop());
  CHECK(run->shop_level() == -1);
  CHECK(run->cleared_levels().size() == 2);
}

void TestShopItemsWork() {
  int rest = 0;
  auto run = RunAtShop(7, &rest);
  CHECK(run->EnterShop(rest));
  run->AddGold(40);
  const int gold = run->gold();

  // Heal potion: refused at full hp, otherwise heals 10% of the maximum.
  const int hp = run->hero().hp();
  const int max_hp = run->hero().max_hp();
  const auto heal = run->Buy(sts::run::ShopItem::kHealPotion);
  if (hp >= max_hp) {
    CHECK(!heal.ok);
    CHECK(run->gold() == gold);
  } else {
    CHECK(heal.ok);
    CHECK(run->gold() == gold - 4);
    CHECK(run->hero().hp() == std::min(max_hp, hp + max_hp / 10));
  }
  const int gold2 = run->gold();

  // Rattan armor: one more card, 6 gold.
  const int cards = run->deck().total_cards();
  CHECK(run->Buy(sts::run::ShopItem::kRattanArmor).ok);
  CHECK(run->gold() == gold2 - 6);
  CHECK(run->deck().total_cards() == cards + 1);

  // Magic potion: one of the three spell cards, and the message names it.
  const auto magic = run->Buy(sts::run::ShopItem::kMagicPotion);
  CHECK(magic.ok);
  CHECK(run->gold() == gold2 - 14);
  CHECK(run->deck().total_cards() == cards + 2);
  CHECK(magic.message.find("冰霜") != std::string::npos ||
        magic.message.find("火花") != std::string::npos ||
        magic.message.find("雷击") != std::string::npos);

  // Strength potion: waits for the next battle, one at a time.
  CHECK(run->Buy(sts::run::ShopItem::kStrengthPotion).ok);
  CHECK(run->strength_potion_pending());
  CHECK(!run->Buy(sts::run::ShopItem::kStrengthPotion).ok);
  CHECK(run->gold() == gold2 - 22);
  CHECK(run->LeaveShop());
  CHECK(run->AdvanceShop());
  const int strength_before = run->hero().strength();
  auto* battle = run->EnterLevel(2);
  CHECK(battle != nullptr);
  CHECK(!run->strength_potion_pending());
  battle->Start();
  CHECK(run->hero().strength() == strength_before + 1);
}

void TestShopSellsAdrenalineAndGoldenBell() {
  int shop = 0;
  auto run = RunAtShop(7, &shop);
  CHECK(run->EnterShop(shop));
  const int cards = run->deck().total_cards();
  CHECK(!run->Buy(sts::run::ShopItem::kGoldenBell).ok);  // Too poor.
  run->AddGold(20);
  const int gold = run->gold();
  CHECK(run->Buy(sts::run::ShopItem::kAdrenaline).ok);
  CHECK(run->Buy(sts::run::ShopItem::kGoldenBell).ok);
  CHECK(run->gold() == gold - 14);
  CHECK(run->deck().total_cards() == cards + 2);
  const auto names = run->deck().AllCardNames();
  CHECK(std::find(names.begin(), names.end(), "肾上腺素") != names.end());
  CHECK(std::find(names.begin(), names.end(), "金钟罩") != names.end());
  // 猎网上架，10 金币，可反复购买加入牌组。
  run->AddGold(10);
  CHECK(run->Buy(sts::run::ShopItem::kHuntingNet).ok);
  CHECK(run->deck().total_cards() == cards + 3);
  const auto names2 = run->deck().AllCardNames();
  CHECK(std::find(names2.begin(), names2.end(), "猎网") != names2.end());
  CHECK(std::string(sts::run::ShopItemName(sts::run::ShopItem::kHuntingNet)) ==
        "猎网");
  CHECK(sts::run::ShopPrice(sts::run::ShopItem::kHuntingNet) == 10);
  // 血之契约上架，10 金币，加入牌组且费用为 0。
  run->AddGold(10);
  CHECK(run->Buy(sts::run::ShopItem::kBloodPact).ok);
  CHECK(run->deck().total_cards() == cards + 4);
  const auto names3 = run->deck().AllCardNames();
  CHECK(std::find(names3.begin(), names3.end(), "血之契约") != names3.end());
  CHECK(std::string(sts::run::ShopItemName(sts::run::ShopItem::kBloodPact)) ==
        "血之契约");
  // 新地图的商店默认八件商品全部上架。
  auto map = SingleLevelMap();
  map.FindMutable(0)->type = LevelType::kShop;
  CHECK(map.FindMutable(0)->shop_stock.count() == 8);
}

void TestVoodooHitsEveryEnemyAndPoisons() {
  auto* entry = sts::gallery::CardCatalog::Default().Find("poisoned_blade");
  CHECK(entry != nullptr);
  if (!entry) return;
  Cards cards;
  for (int i = 0; i < 4; ++i) {
    cards.push_back(MakeCard(sts::gallery::ToCardSpec(*entry)));
  }
  Fixture f(std::move(cards), Slimes(2, 50, 5));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 48);
  CHECK(f.battle.enemies()[1]->hp() == 48);
  CHECK(f.battle.enemies()[0]->poison() == 2);
  CHECK(f.battle.enemies()[1]->poison() == 2);
  f.battle.EndPlayerTurn();
  // 两只敌人都中毒：本回合攻击各 5 - 2 = 3。
  CHECK(f.hero.hp() == 74);
  CHECK(f.battle.enemies()[0]->poison() == 1);
  CHECK(f.battle.enemies()[1]->poison() == 1);
  CHECK(f.battle.enemies()[0]->hp() == 48);  // 中毒不扣血。
}

void TestQiDanTianStoresEnergyAsStrength() {
  sts::combat::RelicManager manager;
  CHECK(manager.AddRelic(std::make_unique<sts::combat::QiDanTian>()));
  Hero hero("武者", 70, 3);
  Deck deck(Repeat(8, 1, 1), 1);
  Battle battle(hero, deck, Slimes(1, 50, 5), &manager);
  battle.Start();
  CHECK(battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(hero.energy() == 2);
  battle.EndPlayerTurn();  // 剩余 2 能量 -> 下回合力量 +4。
  CHECK(battle.turn() == 2);
  CHECK(hero.strength() == 4);
  const auto lines = battle.log().entries();
  bool found = false;
  for (const auto& line : lines) {
    if (line.find("[遗物] 气沉丹田：留存2点能量，下回合力量+4") == 0) found = true;
  }
  CHECK(found);
  CHECK(battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(battle.enemies()[0]->hp() == 44);  // 49 - (1 + 4 力量)。
  CHECK(hero.energy() == 2);
  battle.EndPlayerTurn();
  CHECK(hero.strength() == 8);  // 力量累积。
}

void TestStrengthPotionLastsFiveTurns() {
  Enemies enemies;
  enemies.push_back(std::make_unique<Slime>(500, 1));
  Fixture f(Repeat(10, 1, 1), std::move(enemies));
  f.battle.GrantStrength(1, 5);
  f.battle.Start();
  CHECK(f.hero.strength() == 1);
  for (int i = 0; i < 4; ++i) {
    f.battle.EndPlayerTurn();
  }
  CHECK(f.battle.turn() == 5);
  CHECK(f.hero.strength() == 1);  // Turn 5 still has the bonus.
  f.battle.EndPlayerTurn();
  CHECK(f.battle.turn() == 6);
  CHECK(f.hero.strength() == 0);
}

// ---- Heroes and preset decks ----------------------------------------

void TestHeroRoster() {
  const char* const names[] = {"战士", "护卫", "武者", "法师", "猎人"};
  const int max_hp[] = {80, 90, 70, 65, 70};
  CHECK(sts::run::kHeroSlotCount == 5);
  for (int slot = 0; slot < sts::run::kHeroSlotCount; ++slot) {
    const sts::run::HeroTemplate hero = HeroForSlot(slot);
    CHECK(hero.name == names[slot]);
    CHECK(hero.max_hp == max_hp[slot]);
    CHECK(hero.base_energy == 3);
    CHECK(hero.deck_id == slot + 1);
    CHECK(!hero.role.empty());
  }
  // Out-of-range slots fall back to the first hero.
  CHECK(HeroForSlot(-1).name == "战士");
  CHECK(HeroForSlot(99).name == "战士");
}

void TestPresetDecksMatchHeroes() {
  const auto& decks = sts::gallery::PresetDecks();
  CHECK(decks.size() == 5);
  for (std::size_t i = 0; i < decks.size(); ++i) {
    CHECK(decks[i].id == static_cast<int>(i) + 1);
    CHECK(decks[i].name == HeroForSlot(static_cast<int>(i)).name);
    CHECK(decks[i].card_ids.size() == 10);
  }
}

void TestDeckRecipes() {
  CHECK(DeckRecipeForSlot(0).size() == 10);
  CHECK(CountName(DeckRecipeForSlot(0), "打击") == 4);
  CHECK(CountName(DeckRecipeForSlot(0), "防御") == 4);
  CHECK(CountName(DeckRecipeForSlot(0), "劈砍") == 1);
  CHECK(CountName(DeckRecipeForSlot(0), "重击") == 1);

  CHECK(DeckRecipeForSlot(1).size() == 10);
  CHECK(CountName(DeckRecipeForSlot(1), "打击") == 4);
  CHECK(CountName(DeckRecipeForSlot(1), "防御") == 4);
  CHECK(CountName(DeckRecipeForSlot(1), "盾击") == 1);
  CHECK(CountName(DeckRecipeForSlot(1), "急救") == 1);

  CHECK(DeckRecipeForSlot(2).size() == 10);
  CHECK(CountName(DeckRecipeForSlot(2), "打击") == 5);
  CHECK(CountName(DeckRecipeForSlot(2), "防御") == 3);
  CHECK(CountName(DeckRecipeForSlot(2), "七伤拳") == 1);
  CHECK(CountName(DeckRecipeForSlot(2), "自在极意") == 1);

  CHECK(DeckRecipeForSlot(3).size() == 10);
  CHECK(CountName(DeckRecipeForSlot(3), "打击") == 3);
  CHECK(CountName(DeckRecipeForSlot(3), "防御") == 4);
  CHECK(CountName(DeckRecipeForSlot(3), "冰霜") == 1);
  CHECK(CountName(DeckRecipeForSlot(3), "火花") == 1);
  CHECK(CountName(DeckRecipeForSlot(3), "雷击") == 1);

  CHECK(DeckRecipeForSlot(4).size() == 10);
  CHECK(CountName(DeckRecipeForSlot(4), "打击") == 4);
  CHECK(CountName(DeckRecipeForSlot(4), "防御") == 4);
  CHECK(CountName(DeckRecipeForSlot(4), "巫毒") == 1);
  CHECK(CountName(DeckRecipeForSlot(4), "茹毛饮血") == 1);
}

void TestDeckLibraryRemovesCustomDecks() {
  sts::gallery::DeckLibrary library;
  CHECK(library.AddDeck("甲", {"strike"}));
  CHECK(library.AddDeck("乙", {"defend", "defend"}));
  CHECK(library.custom_decks().size() == 2);
  const int first_id = library.custom_decks()[0].id;
  const int second_id = library.custom_decks()[1].id;

  CHECK(library.RemoveDeck(first_id));
  CHECK(library.custom_decks().size() == 1);
  CHECK(library.custom_decks()[0].name == "乙");
  CHECK(library.custom_decks()[0].id == second_id);
  CHECK(!library.RemoveDeck(first_id));

  // Remaining ids survive a save/load round trip, and new decks continue
  // after the largest id instead of reusing the deleted one.
  sts::gallery::DeckLibrary parsed;
  CHECK(sts::gallery::DeckLibrary::Parse(library.Serialize(), &parsed));
  CHECK(parsed.custom_decks().size() == 1);
  CHECK(parsed.custom_decks()[0].name == "乙");
  CHECK(parsed.custom_decks()[0].id == second_id);
  CHECK(parsed.AddDeck("丙", {"strike"}));
  CHECK(parsed.custom_decks().back().id == second_id + 1);
}

void TestDeckLibraryUpdatesCustomDecks() {
  sts::gallery::DeckLibrary library;
  CHECK(library.AddDeck("甲", {"strike"}));
  CHECK(library.AddDeck("乙", {"defend", "defend"}));
  const int first_id = library.custom_decks()[0].id;
  const int second_id = library.custom_decks()[1].id;

  // Updating keeps the id, the description and the neighbouring decks.
  CHECK(library.UpdateDeck(first_id, "甲改", {"strike", "strike", "cleave"}));
  CHECK(library.custom_decks().size() == 2);
  CHECK(library.custom_decks()[0].id == first_id);
  CHECK(library.custom_decks()[0].name == "甲改");
  CHECK(library.custom_decks()[0].description == "玩家自建的卡组。");
  CHECK(library.custom_decks()[0].card_ids.size() == 3);
  CHECK(library.custom_decks()[0].card_ids[2] == "cleave");
  CHECK(library.custom_decks()[1].id == second_id);
  CHECK(library.custom_decks()[1].name == "乙");

  // Bad updates change nothing.
  CHECK(!library.UpdateDeck(first_id, "", {"strike"}));
  CHECK(!library.UpdateDeck(first_id, "甲改", {}));
  CHECK(!library.UpdateDeck(999, "丙", {"strike"}));
  CHECK(library.custom_decks()[0].name == "甲改");
  CHECK(library.custom_decks()[0].card_ids.size() == 3);

  // The updated deck survives a save/load round trip.
  sts::gallery::DeckLibrary parsed;
  CHECK(sts::gallery::DeckLibrary::Parse(library.Serialize(), &parsed));
  CHECK(parsed.custom_decks().size() == 2);
  CHECK(parsed.custom_decks()[0].id == first_id);
  CHECK(parsed.custom_decks()[0].name == "甲改");
  CHECK(parsed.custom_decks()[0].card_ids.size() == 3);
  CHECK(parsed.custom_decks()[0].card_ids[2] == "cleave");
  CHECK(parsed.AddDeck("丙", {"strike"}));
  CHECK(parsed.custom_decks().back().id == second_id + 1);
}

void TestCardCatalogCarriesNumbers() {
  const auto* entry = sts::gallery::CardCatalog::Default().Find("heavy_blade");
  CHECK(entry != nullptr);
  CHECK(entry->cost == 2);
  CHECK(entry->damage == 8);
  CHECK(entry->stun == 1);
  CHECK(entry->description == "8伤 眩晕");
  const CardSpec spec = sts::gallery::ToCardSpec(*entry);
  CHECK(spec.name == "重击");
  CHECK(spec.damage == 8);
  CHECK(spec.stun == 1);
}

void TestMakeCardChoosesTheRightClass() {
  CardSpec plain;
  plain.kind = CardKind::kActive;
  plain.name = "打击";
  plain.cost = 1;
  plain.damage = 6;
  CHECK(dynamic_cast<AttackCard*>(MakeCard(plain).get()) != nullptr);

  CardSpec defend;
  defend.kind = CardKind::kPassive;
  defend.name = "防御";
  defend.cost = 1;
  defend.block = 5;
  CHECK(dynamic_cast<DefendCard*>(MakeCard(defend).get()) != nullptr);

  CardSpec heavy;
  heavy.kind = CardKind::kActive;
  heavy.name = "重击";
  heavy.cost = 2;
  heavy.damage = 8;
  heavy.stun = 1;
  CHECK(dynamic_cast<EffectCard*>(MakeCard(heavy).get()) != nullptr);

  // A catalog card always carries a short face text, so it must stay an
  // EffectCard instead of collapsing into a plain AttackCard.
  CardSpec described;
  described.kind = CardKind::kActive;
  described.name = "打击";
  described.cost = 1;
  described.damage = 6;
  described.description = "6伤";
  CHECK(dynamic_cast<EffectCard*>(MakeCard(described).get()) != nullptr);
}

void TestRunBuildsTheSelectedHero() {
  Run guard(9, 1, DefaultMap());
  CHECK(guard.hero().name() == "护卫");
  CHECK(guard.hero().max_hp() == 90);
  CHECK(guard.hero().hp() == 90);
  CHECK(guard.hero().energy() == 3);
  CHECK(guard.deck().total_cards() == 10);

  Run martial(9, 2, DefaultMap());
  CHECK(martial.hero().name() == "武者");
  CHECK(martial.hero().max_hp() == 70);
  CHECK(martial.hero().energy() == 3);
  CHECK(martial.deck().total_cards() == 10);

  Run hunter(9, 4, DefaultMap());
  CHECK(hunter.hero().name() == "猎人");
  CHECK(hunter.deck().total_cards() == 10);

  Run mage(9, 3, DefaultMap());
  CHECK(mage.hero().name() == "法师");
  CHECK(mage.hero().max_hp() == 65);
}

void TestDeckRecipeForCustomHero() {
  sts::run::HeroTemplate hero;
  hero.name = "测试者";
  hero.card_ids = {"strike", "strike", "defend", "spark", "quick_step"};
  const std::vector<CardSpec> recipe = DeckRecipeForHero(hero);
  CHECK(recipe.size() == 5);
  CHECK(CountName(recipe, "打击") == 2);
  CHECK(CountName(recipe, "防御") == 1);
  CHECK(CountName(recipe, "火花") == 1);
  CHECK(CountName(recipe, "疾走") == 1);

  // A card list with only unknown ids falls back to the warrior deck.
  sts::run::HeroTemplate broken;
  broken.card_ids = {"missing"};
  CHECK(DeckRecipeForHero(broken).size() == 10);

  // Without a card list the preset deck of deck_id is used.
  sts::run::HeroTemplate preset;
  preset.deck_id = 2;
  CHECK(CountName(DeckRecipeForHero(preset), "盾击") == 1);
}

void TestRunBuildsACustomHero() {
  sts::run::HeroTemplate hero;
  hero.name = "旅人";
  hero.role = "测试定位";
  hero.max_hp = 120;
  hero.base_energy = 4;
  hero.card_ids = {"strike", "strike", "defend"};
  Run custom(7, hero, DefaultMap());
  CHECK(custom.hero().name() == "旅人");
  CHECK(custom.hero().max_hp() == 120);
  CHECK(custom.hero().hp() == 120);
  CHECK(custom.hero().energy() == 4);
  CHECK(custom.deck().total_cards() == 3);
  CHECK(custom.hero_slot() == -1);
  CHECK(custom.hero_template().name == "旅人");
  CHECK(custom.hero_template().card_ids.size() == 3);

  Run preset(7, 0, DefaultMap());
  CHECK(preset.hero_template().name == "战士");
  CHECK(preset.hero_slot() == 0);
}

// ---- Vulnerable and poison ------------------------------------------

void TestVulnerableAmplifiesDamage() {
  Hero hero("测试", 30, 3);
  hero.AddVulnerable(1);
  const auto boosted = hero.TakeDamage(5);  // floor(5 * 1.5) = 7.
  CHECK(boosted.damage == 7);
  CHECK(boosted.blocked == 0);
  CHECK(boosted.hp_lost == 7);
  CHECK(hero.hp() == 23);

  hero.TickVulnerable();
  CHECK(hero.vulnerable() == 0);
  const auto normal = hero.TakeDamage(5);
  CHECK(normal.damage == 5);
  CHECK(hero.hp() == 18);
}

void TestVulnerableAppliesBeforeBlock() {
  Hero hero("测试", 30, 3);
  hero.AddVulnerable(2);
  hero.GainBlock(4);
  const auto result = hero.TakeDamage(7);  // 7 -> 10, block 4, hp 6.
  CHECK(result.damage == 10);
  CHECK(result.blocked == 4);
  CHECK(result.hp_lost == 6);
  CHECK(hero.hp() == 24);
  CHECK(hero.block() == 0);
}

void TestHeroVulnerableCoversTheEnemyPhase() {
  Fixture f(Repeat(10, 1, 1), Slimes(1, 20, 6));
  f.battle.Start();
  f.hero.AddVulnerable(1);
  f.battle.EndPlayerTurn();  // 6 -> 9 damage, then the stack wears off.
  CHECK(f.hero.hp() == 71);
  CHECK(f.hero.vulnerable() == 0);
}

void TestPoisonReducesAttackDamage() {
  Hero hero("测试", 10, 3);
  hero.GainBlock(6);
  hero.AddPoison(2);
  CHECK(hero.TickPoison() == 0);
  CHECK(hero.hp() == 10);  // Poison no longer costs hp.
  CHECK(hero.block() == 6);
  CHECK(hero.poison() == 1);
  CHECK(hero.poison_penalty());
  // While poisoned, each hit deals 2 less damage.
  Hero attacker("攻", 30, 3);
  attacker.AddPoison(1);
  attacker.TickPoison();
  Hero target("守", 30, 3);
  CHECK(target.TakeAttackDamage(6, attacker).damage == 4);
  hero.TickPoison();
  CHECK(hero.poison() == 0);
  CHECK(hero.poison_penalty());  // Still applies this turn.
  hero.EndPoisonPenalty();
  CHECK(!hero.poison_penalty());
}

void TestBurnTicksAndExpires() {
  Hero hero("测试", 10, 3);
  hero.GainBlock(6);
  hero.AddBurn(2);
  CHECK(hero.TickBurn() == 2);
  CHECK(hero.hp() == 8);
  CHECK(hero.block() == 6);
  CHECK(hero.burn() == 1);
  CHECK(hero.TickBurn() == 2);
  CHECK(hero.hp() == 6);
  CHECK(hero.burn() == 0);
  CHECK(hero.TickBurn() == 0);
}

void TestClearStatuses() {
  Hero hero("测试", 30, 3);
  hero.AddStrength(2);
  hero.AddDexterity(1);
  hero.AddVulnerable(2);
  hero.AddWeak(1);
  hero.AddFrail(2);
  hero.AddPoison(3);
  hero.AddRegeneration(4);
  hero.AddThorns(2);
  hero.AddTurnThorns(3);
  hero.AddDamageReduction(2);
  hero.EnableEvasion();
  hero.AddWeakRetaliation(1);
  hero.AddBurn(2);
  hero.AddFreeze(1);
  hero.AddStun(1);
  hero.AddFortify(1);
  hero.AddFocus(2);
  hero.EnableFlow(0);
  hero.AddThornArmor(2);
  hero.ClearStatuses();
  CHECK(hero.strength() == 0);
  CHECK(hero.dexterity() == 0);
  CHECK(hero.vulnerable() == 0);
  CHECK(hero.weak() == 0);
  CHECK(hero.frail() == 0);
  CHECK(hero.poison() == 0);
  CHECK(hero.regeneration() == 0);
  CHECK(hero.thorns() == 0);
  CHECK(hero.damage_reduction() == 0);
  CHECK(hero.evasion() == 0);
  CHECK(hero.weak_retaliation() == 0);
  CHECK(hero.burn() == 0);
  CHECK(hero.freeze() == 0);
  CHECK(hero.stun() == 0);
  CHECK(hero.fortify() == 0);
  CHECK(hero.focus() == 0);
  CHECK(!hero.flow());
  CHECK(hero.thorn_armor() == 0);
}

void TestVulnerableAffectsLaterAttacks() {
  CardSpec heavy;
  heavy.kind = CardKind::kActive;
  heavy.name = "重击";
  heavy.cost = 1;
  heavy.damage = 8;
  heavy.vulnerable = 2;
  CardSpec strike;
  strike.kind = CardKind::kActive;
  strike.name = "打击";
  strike.cost = 1;
  strike.damage = 6;

  Cards cards;
  cards.push_back(MakeCard(heavy));
  cards.push_back(MakeCard(strike));
  Fixture f(std::move(cards), Slimes(1, 44, 6));
  f.battle.Start();

  std::size_t index = 0;
  while (f.deck.CardAt(index)->name() != "重击") {
    ++index;
  }
  CHECK(f.battle.TryPlayCard(index, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 36);
  CHECK(f.battle.enemies()[0]->vulnerable() == 2);

  index = 0;
  while (f.deck.CardAt(index)->name() != "打击") {
    ++index;
  }
  CHECK(f.battle.TryPlayCard(index, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 27);  // 6 -> 9 damage.

  f.battle.EndPlayerTurn();
  CHECK(f.battle.enemies()[0]->vulnerable() == 1);  // Ticked after its turn.
  CHECK(f.hero.hp() == 74);
}

void TestMultiHitAndDraw() {
  CardSpec twin;
  twin.kind = CardKind::kActive;
  twin.name = "双射";
  twin.cost = 1;
  twin.damage = 2;
  twin.hits = 2;
  twin.draw = 1;
  Cards cards;
  for (int i = 0; i < 6; ++i) {
    cards.push_back(MakeCard(twin));
  }
  Fixture f(std::move(cards), Slimes(1, 50, 6));
  f.battle.Start();
  CHECK(f.deck.hand_size() == 5);
  CHECK(f.deck.draw_pile_size() == 1);

  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 46);  // 2 damage twice.
  CHECK(f.deck.draw_pile_size() == 0);
  CHECK(f.deck.hand_size() == 5);  // 4 left + 1 drawn.
  CHECK(f.deck.discard_pile_size() == 1);
}

void TestEffectCardBlock() {
  CardSpec bash;
  bash.kind = CardKind::kActive;
  bash.name = "盾击";
  bash.cost = 1;
  bash.damage = 4;
  bash.block = 4;
  Cards cards;
  cards.push_back(MakeCard(bash));
  Fixture f(std::move(cards), Slimes(1, 44, 6));
  f.battle.Start();

  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 40);
  CHECK(f.hero.block() == 4);
}

void TestEffectCardRandomDiscard() {
  CardSpec step;
  step.kind = CardKind::kSkill;
  step.name = "疾走";
  step.cost = 0;
  step.draw = 1;
  step.discard = 1;
  Cards cards;
  for (int i = 0; i < 6; ++i) {
    cards.push_back(MakeCard(step));
  }
  Fixture f(std::move(cards), Slimes(1, 44, 6));
  f.battle.Start();
  CHECK(f.deck.hand_size() == 5);
  CHECK(f.deck.draw_pile_size() == 1);

  CHECK(f.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.energy() == 3);  // A zero-cost card spends nothing.
  CHECK(f.deck.draw_pile_size() == 0);
  CHECK(f.deck.hand_size() == 4);  // 5 - 1 + 1 drawn - 1 discarded.
  CHECK(f.deck.discard_pile_size() == 2);  // The discarded and the played.
}

void TestShieldWallCountsEarlierSkills() {
  CardSpec wall;
  wall.kind = CardKind::kSkill;
  wall.name = "盾墙";
  wall.cost = 1;
  wall.block = 8;
  wall.condition = CardCondition::kSkillPlayedThisTurn;
  wall.bonus_block = 4;
  CardSpec defend;
  defend.kind = CardKind::kSkill;
  defend.name = "防御";
  defend.cost = 1;
  defend.block = 5;

  Cards cards;
  cards.push_back(MakeCard(wall));
  cards.push_back(MakeCard(defend));
  Fixture f(std::move(cards), Slimes(1, 44, 6));
  f.battle.Start();
  CHECK(f.deck.hand_size() == 2);

  std::size_t index = FindInHand(f.deck, "防御");
  CHECK(index < f.deck.hand().size());
  CHECK(f.battle.TryPlayCard(index, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.block() == 5);

  index = FindInHand(f.deck, "盾墙");
  CHECK(index < f.deck.hand().size());
  CHECK(f.battle.TryPlayCard(index, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.block() == 17);  // 5 + 8 + the 4-point bonus.

  Cards plain_cards;
  plain_cards.push_back(MakeCard(wall));
  Fixture plain(std::move(plain_cards), Slimes(1, 44, 6));
  plain.battle.Start();
  CHECK(plain.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(plain.hero.block() == 8);  // No earlier skill, no bonus.
}

void TestComboShotCountsEarlierAttacks() {
  CardSpec combo;
  combo.kind = CardKind::kActive;
  combo.name = "连击";
  combo.cost = 1;
  combo.damage = 5;
  combo.condition = CardCondition::kAttackPlayedThisTurn;
  combo.bonus_damage = 3;
  CardSpec strike;
  strike.kind = CardKind::kActive;
  strike.name = "打击";
  strike.cost = 1;
  strike.damage = 6;

  Cards cards;
  cards.push_back(MakeCard(combo));
  cards.push_back(MakeCard(strike));
  Fixture f(std::move(cards), Slimes(1, 50, 6));
  f.battle.Start();

  std::size_t index = FindInHand(f.deck, "打击");
  CHECK(index < f.deck.hand().size());
  CHECK(f.battle.TryPlayCard(index, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 44);

  index = FindInHand(f.deck, "连击");
  CHECK(index < f.deck.hand().size());
  CHECK(f.battle.TryPlayCard(index, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 36);  // 5 + 3 damage.

  Cards plain_cards;
  plain_cards.push_back(MakeCard(combo));
  Fixture plain(std::move(plain_cards), Slimes(1, 50, 6));
  plain.battle.Start();
  CHECK(plain.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(plain.battle.enemies()[0]->hp() == 45);  // No earlier attack.
}

void TestVowStrikeComparesCurrentHp() {
  CardSpec vow;
  vow.kind = CardKind::kActive;
  vow.name = "誓约斩";
  vow.cost = 1;
  vow.damage = 7;
  vow.condition = CardCondition::kTargetHpAboveHero;
  vow.bonus_damage = 3;

  Cards high_cards;
  high_cards.push_back(MakeCard(vow));
  Fixture high(std::move(high_cards), Slimes(1, 90, 6));
  high.battle.Start();
  CHECK(high.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(high.battle.enemies()[0]->hp() == 80);  // 90 > 80, so 10 damage.

  Cards low_cards;
  low_cards.push_back(MakeCard(vow));
  Fixture low(std::move(low_cards), Slimes(1, 40, 6));
  low.battle.Start();
  CHECK(low.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(low.battle.enemies()[0]->hp() == 33);  // 40 < 80, so 7 damage.
}

void TestArcaneBlastDrawsWithSkillInHand() {
  CardSpec blast;
  blast.kind = CardKind::kActive;
  blast.name = "奥术冲击";
  blast.cost = 1;
  blast.damage = 8;
  blast.condition = CardCondition::kHandHasSkill;
  blast.bonus_draw = 1;
  CardSpec defend;
  defend.kind = CardKind::kSkill;
  defend.name = "防御";
  defend.cost = 1;
  defend.block = 5;

  Cards cards;
  cards.push_back(MakeCard(blast));
  cards.push_back(MakeCard(defend));
  cards.push_back(MakeCard(defend));
  Fixture f(std::move(cards), Slimes(1, 44, 6));
  f.battle.Start();
  CHECK(f.deck.hand_size() == 3);

  std::size_t index = FindInHand(f.deck, "防御");
  CHECK(index < f.deck.hand().size());
  CHECK(f.battle.TryPlayCard(index, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.deck.hand_size() == 2);
  CHECK(f.deck.discard_pile_size() == 1);

  index = FindInHand(f.deck, "奥术冲击");
  CHECK(index < f.deck.hand().size());
  CHECK(f.battle.TryPlayCard(index, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 36);
  CHECK(f.deck.hand_size() == 2);        // One card left, then the bonus draw.
  CHECK(f.deck.discard_pile_size() == 1);  // The played blast.
  CHECK(f.deck.total_cards() == 3);
}

void TestArcaneBlastWithoutSkillInHand() {
  CardSpec blast;
  blast.kind = CardKind::kActive;
  blast.name = "奥术冲击";
  blast.cost = 1;
  blast.damage = 8;
  blast.condition = CardCondition::kHandHasSkill;
  blast.bonus_draw = 1;
  CardSpec strike;
  strike.kind = CardKind::kActive;
  strike.name = "打击";
  strike.cost = 1;
  strike.damage = 6;

  Cards cards;
  cards.push_back(MakeCard(blast));
  cards.push_back(MakeCard(strike));
  cards.push_back(MakeCard(strike));
  Fixture f(std::move(cards), Slimes(1, 50, 6));
  f.battle.Start();

  std::size_t index = FindInHand(f.deck, "打击");
  CHECK(index < f.deck.hand().size());
  CHECK(f.battle.TryPlayCard(index, Target::OnEnemy(0)) == PlayResult::kOk);

  index = FindInHand(f.deck, "奥术冲击");
  CHECK(index < f.deck.hand().size());
  CHECK(f.battle.TryPlayCard(index, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 36);
  CHECK(f.deck.hand_size() == 1);  // The other strike; no bonus draw.
  CHECK(f.deck.discard_pile_size() == 2);
}

void TestConditionCountersResetEachTurn() {
  CardSpec wall;
  wall.kind = CardKind::kSkill;
  wall.name = "盾墙";
  wall.cost = 1;
  wall.block = 8;
  wall.condition = CardCondition::kSkillPlayedThisTurn;
  wall.bonus_block = 4;
  CardSpec defend;
  defend.kind = CardKind::kSkill;
  defend.name = "防御";
  defend.cost = 1;
  defend.block = 5;

  Cards cards;
  cards.push_back(MakeCard(wall));
  cards.push_back(MakeCard(defend));
  Fixture f(std::move(cards), Slimes(1, 44, 6));
  f.battle.Start();

  std::size_t index = FindInHand(f.deck, "防御");
  CHECK(index < f.deck.hand().size());
  CHECK(f.battle.TryPlayCard(index, Target::OnHero()) == PlayResult::kOk);
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 79);  // 6 attack, 5 blocked.

  index = FindInHand(f.deck, "盾墙");
  CHECK(index < f.deck.hand().size());
  CHECK(f.battle.TryPlayCard(index, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.block() == 8);  // Last turn's skill does not count.
}

void TestCatalogCarriesNewStatuses() {
  const auto& catalog = sts::gallery::CardCatalog::Default();

  const auto* cleave = catalog.Find("cleave");
  CHECK(cleave != nullptr);
  CHECK(cleave->scope == TargetScope::kTargetAndBehind);
  CHECK(sts::gallery::ToCardSpec(*cleave).scope ==
        TargetScope::kTargetAndBehind);

  const auto* lightning = catalog.Find("lightning");
  CHECK(lightning != nullptr);
  CHECK(lightning->scope == TargetScope::kAllEnemies);

  const auto* frost = catalog.Find("frost");
  CHECK(frost != nullptr);
  CHECK(frost->freeze == 1);
  CHECK(frost->description == "4伤 冰冻");
  CHECK(frost->detail.find("下一回合无法行动") != std::string::npos);

  const auto* spark = catalog.Find("spark");
  CHECK(spark != nullptr);
  CHECK(spark->burn == 2);
  CHECK(spark->fire);

  const auto* armor = catalog.Find("rattan_armor");
  CHECK(armor != nullptr);
  CHECK(armor->thorn_armor == 2);
  CHECK(armor->kind == CardKind::kConsumable);
  CHECK(armor->block == 10);

  const auto* wall = catalog.Find("iron_wall");
  CHECK(wall != nullptr);
  CHECK(wall->fortify == 1);
  CHECK(wall->block == 20);

  const auto* focus = catalog.Find("focus");
  CHECK(focus != nullptr);
  CHECK(focus->focus == 2);
  CHECK(focus->damage == 9);

  const auto* flow = catalog.Find("ultra_instinct");
  CHECK(flow != nullptr);
  CHECK(flow->flow);
  CHECK(flow->cost == 2);

  const auto* quick = catalog.Find("quick_step");
  CHECK(quick != nullptr);
  CHECK(quick->redraw_choice);
  CHECK(quick->cost == 0);

  const auto* frenzy = catalog.Find("frenzy");
  CHECK(frenzy != nullptr);
  CHECK(frenzy->refresh_hand);
  CHECK(frenzy->cost == 1);

  const auto* regroup = catalog.Find("regroup");
  CHECK(regroup != nullptr);
  CHECK(regroup->purify);
  CHECK(regroup->cost == 1);

  const auto* adrenaline = catalog.Find("adrenaline");
  CHECK(adrenaline != nullptr);
  CHECK(adrenaline->refill_energy);
  CHECK(adrenaline->kind == CardKind::kConsumable);

  const auto* pact = catalog.Find("blood_pact");
  CHECK(pact != nullptr);
  CHECK(pact->cost == 0 && pact->kind == CardKind::kConsumable);

  const auto* net = catalog.Find("hunting_net");
  CHECK(net != nullptr);
  CHECK(net->kind == CardKind::kConsumable);
  CHECK(net->cost == 1 && net->damage == 0 && net->stun == 0);
  CHECK(net->break_flying);

  const auto* voodoo = catalog.Find("poisoned_blade");
  CHECK(voodoo != nullptr);
  CHECK(voodoo->name == "巫毒");
  CHECK(voodoo->kind == CardKind::kActive && voodoo->cost == 1);
  CHECK(voodoo->damage == 2 && voodoo->poison == 2);
  CHECK(voodoo->scope == sts::combat::TargetScope::kAllEnemies);

  const auto* feast = catalog.Find("blood_feast");
  CHECK(feast != nullptr);
  CHECK(feast->kind == CardKind::kActive);
  CHECK(feast->cost == 2 && feast->damage == 4);
  CHECK(feast->heal == 4 && feast->energy_gain == 1);

  const auto* bell = catalog.Find("golden_bell");
  CHECK(bell != nullptr);
  CHECK(bell->kind == CardKind::kConsumable);
  CHECK(bell->cost == 3 && bell->invincible);
  CHECK(catalog.entries().size() == 26);
}

Cards CopiesFromCatalog(const std::string& id) {
  Cards cards;
  const auto* entry = sts::gallery::CardCatalog::Default().Find(id);
  CHECK(entry != nullptr);
  if (entry != nullptr) {
    for (int i = 0; i < 10; ++i) {
      cards.push_back(MakeCard(sts::gallery::ToCardSpec(*entry)));
    }
  }
  return cards;
}

void TestCardKindsAndConsumableLifetime() {
  const auto& catalog = sts::gallery::CardCatalog::Default();
  for (const auto& entry : catalog.entries()) {
    const auto card = MakeCard(sts::gallery::ToCardSpec(entry));
    CHECK(card->kind() == entry.kind);
    CHECK(card->exhaust() == (entry.kind == CardKind::kConsumable));
  }
  for (const char* id : {"defend", "iron_wall", "ultra_instinct"}) {
    CHECK(catalog.Find(id)->kind == CardKind::kPassive);
  }
  for (const char* id : {"quick_step", "frenzy", "first_aid", "regroup"}) {
    CHECK(catalog.Find(id)->kind == CardKind::kSkill);
  }
  for (const char* id : {"blood_pact", "adrenaline", "rattan_armor", "golden_bell"}) {
    const auto* entry = catalog.Find(id);
    CHECK(entry->kind == CardKind::kConsumable);
    Cards copies;
    copies.push_back(MakeCard(sts::gallery::ToCardSpec(*entry)));
    copies.push_back(MakeCard(sts::gallery::ToCardSpec(*entry)));
    Fixture f(std::move(copies), Slimes(1, 50, 0));
    f.battle.Start();
    CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kInvalidTarget);
    CHECK(f.deck.total_cards() == 2);
    CHECK(f.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
    CHECK(f.deck.exhaust_pile_size() == 1);
    CHECK(f.deck.total_cards() == 1);
    CHECK(f.deck.AllCardNames().size() == 1);
    f.battle.EndPlayerTurn();
    CHECK(f.deck.hand_size() == 1);
    f.deck.DiscardHand();
    f.deck.Reset();
    CHECK(f.deck.Draw(5) == 1);
    CHECK(f.deck.exhaust_pile_size() == 0);
  }
  for (int seed = 1; seed <= 32; ++seed) {
    int shop = 0;
    auto run = RunAtShop(seed, &shop);
    CHECK(run->reward_cards().size() == 3);
    for (const auto& reward : run->reward_cards()) {
      CHECK(catalog.Find(reward.card_id)->kind != CardKind::kConsumable);
    }
  }
}

void TestHandAndHealthScaling() {
  Fixture f(CopiesFromCatalog("impact"), Slimes(2, 50, 0));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(1)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[1]->hp() == 40);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(1)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[1]->hp() == 32);
  CHECK(f.battle.enemies()[0]->hp() == 50);
  CHECK(f.hero.energy() == 1);
  Fixture low(CopiesFromCatalog("last_stand"), Slimes(1, 50, 0));
  low.battle.Start();
  low.hero.TakeDamage(63);
  for (int hp : {17, 16, 15}) {
    CHECK(low.hero.hp() == hp);
    const int before = low.battle.enemies()[0]->hp();
    CHECK(low.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
    CHECK(low.battle.enemies()[0]->hp() == before - (hp < 16 ? 12 : 6));
    low.hero.TakeDamage(1);
  }
}

void TestPreviousLossCards() {
  Fixture f(CopiesFromCatalog("revenge"), Slimes(2, 50, 5));
  f.hero.TakeDamage(2);  // Before battle.
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 50);
  CHECK(f.hero.energy() == 1);
  f.hero.TakeDamage(4);
  f.hero.Heal(3);
  f.hero.GainBlock(6);
  f.hero.AddBurn(1);
  f.battle.EndPlayerTurn();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(1)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[1]->hp() == 42);  // 4 + (10 - 6).
  f.hero.GainBlock(10);
  f.battle.EndPlayerTurn();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 48);  // Only the burn tick (2).
  Fixture pact(CopiesFromCatalog("blood_pact"), Slimes(1, 50, 5));
  pact.battle.Start();
  pact.hero.TakeDamage(10);
  CHECK(pact.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(pact.hero.hp() == 70);
  pact.battle.EndPlayerTurn();
  pact.hero.TakeDamage(3);
  CHECK(pact.battle.TryPlayCard(0, Target::OnEnemy(0)) ==
        PlayResult::kInvalidTarget);
  CHECK(pact.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(pact.hero.hp() == 77);
  CHECK(pact.hero.energy() == 3);  // 血之契约 0 费。
  pact.battle.EndPlayerTurn();
  pact.hero.Heal(6);
  CHECK(pact.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(pact.hero.hp() == 80);
}

void TestGoldenBellIgnoresDamageUntilTheNextTurn() {
  const auto* bell = sts::gallery::CardCatalog::Default().Find("golden_bell");
  Cards cards;
  for (int i = 0; i < 10; ++i) {
    cards.push_back(MakeCard(sts::gallery::ToCardSpec(*bell)));
  }
  Fixture f(std::move(cards), Slimes(1, 50, 20));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.invincible());
  CHECK(f.deck.exhaust_pile_size() == 1);  // Consumable is used once.
  f.hero.AddPoison(1);
  f.battle.EndPlayerTurn();
  // The 20 damage attack and the poison tick at the next turn did nothing.
  CHECK(f.hero.hp() == 80);
  CHECK(f.hero.poison() == 0);
  CHECK(!f.hero.invincible());  // It ended when the new turn began.
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 60);  // Now the attack lands.
}

void TestBloodFeastHitsHealsAndGivesEnergy() {
  const auto* feast =
      sts::gallery::CardCatalog::Default().Find("blood_feast");
  Cards cards;
  for (int i = 0; i < 10; ++i) {
    cards.push_back(MakeCard(sts::gallery::ToCardSpec(*feast)));
  }
  Fixture f(std::move(cards), Slimes(1, 50, 0));
  f.battle.Start();
  f.hero.TakeDamage(10);
  CHECK(f.battle.TryPlayCard(0, Target::OnHero()) ==
        PlayResult::kInvalidTarget);  // It hits an enemy.
  CHECK(f.hero.energy() == 3);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 46);
  CHECK(f.hero.hp() == 74);
  CHECK(f.hero.energy() == 2);  // 3 - 2 + 1.
}

void TestHuntingNetClearsFlying() {
  const auto& enemies_catalog = sts::sandbox::EnemyCatalog::Default();
  const auto* net = sts::gallery::CardCatalog::Default().Find("hunting_net");
  CHECK(net != nullptr);
  CHECK(net->kind == CardKind::kConsumable && net->cost == 1);
  Cards cards;
  cards.push_back(MakeCard(sts::gallery::ToCardSpec(*net)));
  cards.push_back(MakeCard(sts::gallery::ToCardSpec(*net)));
  Enemies enemies;
  enemies.push_back(sts::combat::MakeEnemy(
      enemies_catalog.Find("bat")->spec, 3));
  enemies.push_back(sts::combat::MakeEnemy(
      enemies_catalog.Find("fire_dragon")->spec, 4));
  enemies.push_back(sts::combat::MakeEnemy(
      enemies_catalog.Find("slime")->spec, 5));
  Fixture f(std::move(cards), std::move(enemies));
  f.battle.Start();
  CHECK(f.battle.enemies()[0]->flying_layers() == 1);
  CHECK(f.battle.enemies()[1]->flying_layers() == 3);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.hero.energy() == 2);  // 3 - 1.
  CHECK(f.battle.enemies()[0]->flying_layers() == 0);
  CHECK(f.battle.enemies()[1]->flying_layers() == 0);
  CHECK(f.battle.enemies()[0]->stun() > 0);
  CHECK(f.battle.enemies()[1]->stun() > 0);
  CHECK(f.battle.enemies()[0]->hp() == 15);  // No damage.
  CHECK(f.battle.enemies()[2]->hp() ==
        enemies_catalog.Find("slime")->spec.max_hp);  // The slime is not flying.
  // 消耗牌：打出后进入消耗堆，不在弃牌堆里。
  CHECK(f.battle.deck().discard_pile_size() == 0);
  CHECK(f.battle.deck().exhaust_pile_size() == 1);
  // 意图被打断：轮到敌人时双方都不行动。
  const int hero_hp = f.hero.hp();
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == hero_hp - 6);  // Only the slime attacks.
}

void TestInvincibleSkipsPoisonAndBurnDamage() {
  Hero hero("测试", 30, 3);
  hero.AddPoison(2);
  hero.AddBurn(2);
  hero.EnableInvincible();
  CHECK(hero.TickPoison() == 0);
  CHECK(hero.TickBurn() == 0);
  CHECK(hero.hp() == 30);
  CHECK(hero.poison() == 1 && hero.burn() == 1);  // The stacks still tick.
  const sts::combat::DamageResult result = hero.TakeDamage(10);
  CHECK(result.invincible && hero.hp() == 30);
  hero.OnTurnStart();
  CHECK(!hero.invincible());
}

void TestConditionalCardDescription() {
  CardSpec vow;
  vow.kind = CardKind::kActive;
  vow.name = "誓约斩";
  vow.cost = 1;
  vow.damage = 7;
  vow.condition = CardCondition::kTargetHpAboveHero;
  vow.bonus_damage = 3;
  const std::unique_ptr<Card> card = MakeCard(vow);
  CHECK(card->Description().find("若目标生命高于你，额外造成 3 点伤害") !=
        std::string::npos);
}

void TestPoisonReducesEnemyAttack() {
  CardSpec blade;
  blade.kind = CardKind::kActive;
  blade.name = "毒刃";
  blade.cost = 1;
  blade.damage = 2;
  blade.poison = 1;
  Cards cards;
  cards.push_back(MakeCard(blade));
  Fixture f(std::move(cards), Slimes(1, 50, 6));
  f.battle.Start();

  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 48);
  CHECK(f.battle.enemies()[0]->poison() == 1);

  f.battle.EndPlayerTurn();
  CHECK(f.battle.enemies()[0]->hp() == 48);  // Poison no longer deals hp.
  CHECK(f.battle.enemies()[0]->poison() == 0);
  CHECK(f.hero.hp() == 76);  // 6 - 2.
}

void TestPoisonDoesNotKillDuringItsTurn() {
  Fixture f(Repeat(10, 1, 1), Slimes(1, 2, 6));
  f.battle.Start();
  f.battle.enemies()[0]->AddPoison(5);
  f.battle.EndPlayerTurn();
  CHECK(f.battle.phase() == BattlePhase::kPlayerTurn);
  CHECK(f.battle.enemies()[0]->hp() == 2);
  CHECK(f.hero.hp() == 76);  // 6 - 2 attack penalty.
  CHECK(f.battle.enemies()[0]->poison() == 4);
}

void TestHeroPoisonAtTurnStart() {
  Fixture f(Repeat(10, 1, 6), Slimes(1, 20, 0));
  f.battle.Start();
  f.hero.AddPoison(2);
  f.battle.EndPlayerTurn();
  // 中毒的 2 回合里每段攻击 -2，不扣生命；第 4 回合恢复正常。
  CHECK(f.battle.turn() == 2);
  CHECK(f.hero.hp() == 80);
  CHECK(f.hero.poison_penalty());
  CHECK(!f.battle.attack_locked());
  CHECK(f.deck.hand_size() == 5);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 16);  // 6 - 2.
  f.battle.EndPlayerTurn();
  CHECK(f.battle.turn() == 3);
  CHECK(f.hero.hp() == 80);
  CHECK(f.hero.poison_penalty());
  CHECK(!f.battle.attack_locked());
  f.battle.EndPlayerTurn();
  CHECK(f.battle.turn() == 4);
  CHECK(f.hero.hp() == 80);
  CHECK(!f.hero.poison_penalty());
  CHECK(!f.battle.attack_locked());
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 10);
}

void TestHeroSurvivesPoisonAtTurnStart() {
  Fixture f(Repeat(10, 1, 1), Slimes(1, 20, 0), 1);
  f.battle.Start();
  f.hero.AddPoison(100);
  f.battle.EndPlayerTurn();
  CHECK(f.battle.phase() == BattlePhase::kPlayerTurn);
  CHECK(f.hero.hp() == 1);  // Poison does not cost hp.
  CHECK(f.hero.poison_penalty());
  CHECK(f.battle.turn() == 2);  // The poison tick happens after turn += 1.
}

void TestFreezeSkipsTheEnemyTurn() {
  CardSpec frost;
  frost.kind = CardKind::kActive;
  frost.name = "冰霜";
  frost.cost = 1;
  frost.damage = 4;
  frost.freeze = 1;
  Cards cards;
  cards.push_back(MakeCard(frost));
  Fixture f(std::move(cards), Slimes(1, 20, 6));
  f.battle.Start();

  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 16);
  CHECK(f.battle.enemies()[0]->freeze() == 1);

  f.battle.EndPlayerTurn();
  CHECK(f.battle.enemies()[0]->freeze() == 0);
  CHECK(f.hero.hp() == 80);  // The frozen slime skipped its attack.
}

void TestBurnTicksForTwoEnemyTurns() {
  CardSpec spark;
  spark.kind = CardKind::kActive;
  spark.name = "火花";
  spark.cost = 1;
  spark.damage = 4;
  spark.burn = 2;
  spark.fire = true;
  Cards cards;
  cards.push_back(MakeCard(spark));
  Fixture f(std::move(cards), Slimes(1, 50, 6));
  f.battle.Start();

  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 46);
  CHECK(f.battle.enemies()[0]->burn() == 2);

  f.battle.EndPlayerTurn();
  CHECK(f.battle.enemies()[0]->hp() == 44);  // First burn tick: 2 hp.
  CHECK(f.hero.hp() == 74);                  // The slime still attacks.
  CHECK(f.battle.enemies()[0]->burn() == 1);

  f.battle.EndPlayerTurn();
  CHECK(f.battle.enemies()[0]->hp() == 42);  // Second and last tick.
  CHECK(f.battle.enemies()[0]->burn() == 0);
  CHECK(f.hero.hp() == 68);
}

void TestStunAddsDamageForOneRound() {
  CardSpec heavy;
  heavy.kind = CardKind::kActive;
  heavy.name = "重击";
  heavy.cost = 2;
  heavy.damage = 8;
  heavy.stun = 1;
  CardSpec strike;
  strike.kind = CardKind::kActive;
  strike.name = "打击";
  strike.cost = 1;
  strike.damage = 6;
  Cards cards;
  cards.push_back(MakeCard(heavy));
  for (int i = 0; i < 4; ++i) {
    cards.push_back(MakeCard(strike));
  }
  Fixture f(std::move(cards), Slimes(1, 100, 0));
  f.battle.Start();

  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "重击"),
                             Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 92);  // No stun yet.
  CHECK(f.battle.enemies()[0]->stun() == 1);
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "打击"),
                             Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 84);  // 6 + 2 from stun.

  f.battle.EndPlayerTurn();
  CHECK(f.battle.enemies()[0]->stun() == 1);  // Covers the next turn.
  CHECK(f.battle.turn() == 2);
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "打击"),
                             Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 76);
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "打击"),
                             Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 68);

  f.battle.EndPlayerTurn();
  CHECK(f.battle.enemies()[0]->stun() == 0);  // Expired.
  CHECK(f.battle.turn() == 3);
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "打击"),
                             Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 62);  // Base damage again.
}

void TestFocusAddsThreeDamageForTwoTurns() {
  Hero hero("战士", 30, 3);
  Slime slime(100, 0);
  hero.AddFocus(2);
  CHECK(slime.TakeAttackDamage(6, hero).damage == 9);
  hero.TickFocus();
  CHECK(hero.focus() == 1);
  CHECK(slime.TakeAttackDamage(6, hero).damage == 9);
  hero.TickFocus();
  CHECK(hero.focus() == 0);
  CHECK(slime.TakeAttackDamage(6, hero).damage == 6);
}

void TestFocusCardAppliesAfterItsDamage() {
  CardSpec card;
  card.kind = CardKind::kActive;
  card.name = "全神贯注";
  card.cost = 1;
  card.damage = 9;
  card.focus = 2;
  Cards cards;
  cards.push_back(MakeCard(card));
  Fixture f(std::move(cards), Slimes(1, 50, 0));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 41);  // Focus applies afterwards.
  CHECK(f.hero.focus() == 2);
}

void TestFlowDodgesTheFirstAttack() {
  CardSpec flow;
  flow.kind = CardKind::kSkill;
  flow.name = "自在极意";
  flow.cost = 1;
  flow.block = 5;
  flow.flow = true;
  Cards cards;
  for (int i = 0; i < 10; ++i) {
    cards.push_back(MakeCard(flow));
  }
  Fixture f(std::move(cards), Slimes(1, 50, 6));
  f.battle.Start();

  CHECK(f.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.block() == 5);
  CHECK(f.hero.flow());

  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 80);  // The flow dodge avoided the attack.
  CHECK(!f.hero.flow());
  CHECK(!f.hero.dodge_next_attack());
  CHECK(f.hero.block() == 0);  // Cleared at the new turn's start.
}

void TestFlowSurvivesAnotherCard() {
  CardSpec flow;
  flow.kind = CardKind::kSkill;
  flow.name = "自在极意";
  flow.cost = 1;
  flow.flow = true;
  CardSpec strike;
  strike.kind = CardKind::kActive;
  strike.name = "打击";
  strike.cost = 1;
  strike.damage = 6;
  Cards cards;
  cards.push_back(MakeCard(flow));
  cards.push_back(MakeCard(flow));
  for (int i = 0; i < 3; ++i) {
    cards.push_back(MakeCard(strike));
  }
  Fixture f(std::move(cards), Slimes(1, 100, 6));
  f.battle.Start();

  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "自在极意"),
                             Target::OnHero()) == PlayResult::kOk);
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "打击"),
                             Target::OnEnemy(0)) == PlayResult::kOk);
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 80);  // 心流不再要求本回合不再出牌，照样闪避。
}

void TestThornArmorBurnsAwayOnFire() {
  Hero hero("战士", 30, 3);
  Slime slime(50, 6);
  hero.AddThornArmor(2);

  auto result = hero.TakeAttackDamage(6, slime);
  CHECK(!result.armor_burned);
  CHECK(hero.thorn_armor() == 2);
  CHECK(slime.hp() == 48);  // 2 thorns.
  CHECK(hero.hp() == 24);

  result = hero.TakeAttackDamage(6, slime, true);
  CHECK(result.armor_burned);
  CHECK(hero.thorn_armor() == 0);
  CHECK(slime.hp() == 48);  // The armor falls off before retaliating.
  CHECK(hero.hp() == 18);
}

void TestRattanArmorExhausts() {
  CardSpec armor;
  armor.kind = CardKind::kConsumable;
  armor.name = "藤甲";
  armor.cost = 2;
  armor.block = 10;
  armor.thorn_armor = 2;
  CardSpec spark;
  spark.kind = CardKind::kActive;
  spark.name = "火花";
  spark.cost = 1;
  spark.damage = 4;
  spark.burn = 2;
  spark.fire = true;
  Cards cards;
  cards.push_back(MakeCard(armor));
  cards.push_back(MakeCard(spark));
  Fixture f(std::move(cards), Slimes(1, 50, 0));
  f.battle.Start();

  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "藤甲"),
                             Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.block() == 10);
  CHECK(f.hero.thorn_armor() == 2);
  CHECK(f.deck.exhaust_pile_size() == 1);
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "火花"),
                             Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 46);
  CHECK(f.deck.exhaust_pile_size() == 1);
  CHECK(f.deck.discard_pile_size() == 1);
}

void TestAdrenalineRefillsEnergy() {
  CardSpec adrenaline;
  adrenaline.kind = CardKind::kConsumable;
  adrenaline.name = "肾上腺素";
  adrenaline.cost = 0;
  adrenaline.refill_energy = true;
  CardSpec strike;
  strike.kind = CardKind::kActive;
  strike.name = "打击";
  strike.cost = 1;
  strike.damage = 6;
  Cards cards;
  cards.push_back(MakeCard(adrenaline));
  for (int i = 0; i < 4; ++i) {
    cards.push_back(MakeCard(strike));
  }
  Fixture f(std::move(cards), Slimes(1, 100, 0));
  f.battle.Start();

  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "打击"),
                             Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "打击"),
                             Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.hero.energy() == 1);
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "肾上腺素"),
                             Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.energy() == 3);
  CHECK(f.deck.exhaust_pile_size() == 1);
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "打击"),
                             Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.hero.energy() == 2);
}

void TestQuickStepAsksForARedraw() {
  CardSpec quick;
  quick.kind = CardKind::kSkill;
  quick.name = "疾走";
  quick.cost = 0;
  quick.redraw_choice = true;
  Cards cards;
  for (int i = 0; i < 6; ++i) {
    cards.push_back(MakeCard(quick));
  }
  Fixture f(std::move(cards), Slimes(1, 100, 0));
  f.battle.Start();
  CHECK(f.deck.hand_size() == 5);
  CHECK(f.deck.draw_pile_size() == 1);

  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "疾走"),
                             Target::OnHero()) == PlayResult::kAwaitingRedraw);
  CHECK(f.battle.awaiting_redraw());
  CHECK(f.deck.hand_size() == 4);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) ==
        PlayResult::kAwaitingRedraw);

  // The turn cannot end until the redraw choice is made.
  f.battle.EndPlayerTurn();
  CHECK(f.battle.turn() == 1);
  CHECK(f.battle.phase() == BattlePhase::kPlayerTurn);

  CHECK(!f.battle.ChooseRedraw(9));  // Out of range.
  CHECK(f.battle.ChooseRedraw(0));
  CHECK(!f.battle.awaiting_redraw());
  CHECK(f.deck.hand_size() == 4);
  CHECK(f.deck.draw_pile_size() == 0);
  CHECK(f.deck.discard_pile_size() == 2);  // The chosen card and 疾走.
}

void TestSevenWoundsHurtsItself() {
  CardSpec seven;
  seven.kind = CardKind::kActive;
  seven.name = "七伤拳";
  seven.cost = 2;
  seven.damage = 12;
  seven.self_damage = 4;
  Cards cards;
  for (int i = 0; i < 5; ++i) {
    cards.push_back(MakeCard(seven));
  }
  Fixture f(std::move(cards), Slimes(1, 50, 0));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 38);
  CHECK(f.hero.hp() == 76);
}

void TestFirstAidHeals() {
  CardSpec aid;
  aid.kind = CardKind::kSkill;
  aid.name = "急救";
  aid.cost = 1;
  aid.heal = 4;
  Cards cards;
  for (int i = 0; i < 5; ++i) {
    cards.push_back(MakeCard(aid));
  }
  Fixture f(std::move(cards), Slimes(1, 20, 0));
  f.battle.Start();
  f.hero.TakeDamage(10);
  CHECK(f.hero.hp() == 70);
  CHECK(f.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.hp() == 74);
}

void TestIronWallLocksOnlyActiveCards() {
  const auto& catalog = sts::gallery::CardCatalog::Default();
  Cards cards;
  for (const char* id : {"iron_wall", "strike", "defend", "first_aid", "adrenaline"}) {
    cards.push_back(MakeCard(sts::gallery::ToCardSpec(*catalog.Find(id))));
  }
  Fixture f(std::move(cards), Slimes(1, 50, 6));
  f.battle.Start();
  auto play = [&](const char* name) {
    return f.battle.TryPlayCard(FindInHand(f.deck, name), Target::OnHero());
  };
  CHECK(play("铜墙铁壁") == PlayResult::kOk);
  CHECK(f.hero.block() == 20);
  f.battle.EndPlayerTurn();
  CHECK(f.battle.turn() == 2);
  CHECK(f.hero.block() == 14);
  CHECK(f.hero.energy() == 3);
  CHECK(f.deck.hand_size() == 5);
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "打击"), Target::OnEnemy(0)) ==
        PlayResult::kAttackLocked);
  CHECK(f.hero.energy() == 3);
  CHECK(play("防御") == PlayResult::kOk);
  CHECK(f.hero.block() == 19);
  CHECK(play("急救") == PlayResult::kOk);
  CHECK(play("肾上腺素") == PlayResult::kOk);
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 80);
  CHECK(f.hero.block() == 0);
  CHECK(!f.battle.attack_locked());
  CHECK(f.battle.TryPlayCard(FindInHand(f.deck, "打击"), Target::OnEnemy(0)) ==
        PlayResult::kOk);
}

void TestRegroupClearsNegativeStatuses() {
  Fixture f(CopiesFromCatalog("regroup"), Slimes(1, 20, 0));
  f.battle.Start();
  f.hero.AddPoison(2);
  f.hero.AddBurn(2);
  f.hero.AddWeak(2);
  f.hero.AddFreeze(1);
  CHECK(f.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.energy() == 2);
  CHECK(f.hero.poison() == 0);
  CHECK(f.hero.burn() == 0);
  CHECK(f.hero.weak() == 0);
  CHECK(f.hero.freeze() == 0);
}

// ---- Strength, dexterity, weak, frail -------------------------------

void TestDamagePipelineOrder() {
  Hero hero("战士", 30, 3);
  Slime slime(100, 0);
  hero.AddStrength(2);
  hero.AddWeak(1);
  slime.AddVulnerable(1);
  const auto result = slime.TakeAttackDamage(6, hero);
  // (6 + 2) * 3 / 4 = 6; 6 * 3 / 2 = 9.
  CHECK(result.damage == 9);
  CHECK(slime.hp() == 91);
}

// 测试余烬护符的护盾效果和战斗日志
void TestEmberCharm() {
  sts::combat::EmberCharm charm;
  sts::combat::Relic& relic = charm;

  // 检查遗物基础信息
  const auto& info = relic.info();

  CHECK(info.id == sts::combat::RelicId::kEmberCharm);
  CHECK(info.category == sts::combat::RelicCategory::kDefense);
  CHECK(info.rarity == sts::combat::RelicRarity::kCommon);
  CHECK(info.starter);
  CHECK(info.priority == 10);

  CHECK(relic.Name() == "余烬护符");
  CHECK(relic.Description() == "战斗开始时获得5点基础护盾");

  struct Case {
    int initial_block;
    int dexterity;
    int frail;
    int expected_block;
  };

  // 初始护盾、敏捷、脆弱、预期最终护盾
  const Case cases[] = {
      {0, 0, 0, 5}, {0, 2, 0, 7}, {0, 0, 1, 3}, {0, 3, 1, 6}, {4, 0, 0, 9},
  };

  for (const auto& c : cases) {
    Hero hero("护卫", 90, 3);
    BattleLog log;

    hero.GainBlock(c.initial_block);
    hero.AddDexterity(c.dexterity);
    hero.AddFrail(c.frail);

    relic.OnBattleStart(hero, log);

    CHECK(hero.block() == c.expected_block);

    const int gained = c.expected_block - c.initial_block;

    CHECK(log.entries().size() == 1 &&
          log.entries().front() ==
              "[遗物] 余烬护符：获得" + std::to_string(gained) +
              "点护盾（当前" + std::to_string(c.expected_block) + "）");
  }
}

void TestBlockPipelineOrder() {
  Hero hero("战士", 30, 3);
  hero.AddDexterity(2);
  hero.GainBlock(5);
  CHECK(hero.block() == 7);
  hero.AddFrail(1);
  hero.GainBlock(8);
  CHECK(hero.block() == 14);  // 7 + (8 + 2) * 3 / 4.
}

void TestDamageReductionAndEvasion() {
  Hero hero("战士", 30, 3);
  Slime slime(50, 6);
  hero.AddDamageReduction(2);
  auto result = hero.TakeAttackDamage(5, slime);
  CHECK(result.damage == 3);
  CHECK(hero.hp() == 27);
  CHECK(hero.damage_reduction() == 0);

  result = hero.TakeAttackDamage(5, slime);
  CHECK(result.damage == 5);
  CHECK(hero.hp() == 22);

  hero.GainBlock(5);
  hero.EnableEvasion();
  result = hero.TakeAttackDamage(8, slime);
  CHECK(result.blocked == 8);
  CHECK(result.hp_lost == 0);
  CHECK(hero.block() == 0);
  CHECK(hero.evasion() == 0);

  hero.GainBlock(5);
  result = hero.TakeAttackDamage(8, slime);
  CHECK(result.blocked == 5);
  CHECK(result.hp_lost == 3);
  CHECK(hero.hp() == 19);
}

void TestThornsRetaliate() {
  Hero hero("战士", 30, 3);
  Slime slime(50, 6);
  slime.AddThorns(4);
  auto result = slime.TakeAttackDamage(6, hero);
  CHECK(result.damage == 6);
  CHECK(result.thorns == 4);
  CHECK(result.thorns_hp_lost == 4);
  CHECK(hero.hp() == 26);
  CHECK(slime.hp() == 44);

  // Thorns trigger even when the attack is fully blocked.
  slime.GainBlock(10);
  result = slime.TakeAttackDamage(3, hero);
  CHECK(result.blocked == 3);
  CHECK(result.thorns == 4);
  CHECK(hero.hp() == 22);
}

void TestTurnEffectsClearAtTurnStart() {
  Hero hero("战士", 30, 3);
  hero.AddTurnThorns(4);
  hero.AddDamageReduction(2);
  hero.EnableEvasion();
  hero.AddWeakRetaliation(1);
  CHECK(hero.thorns() == 4);
  CHECK(hero.damage_reduction() == 2);
  CHECK(hero.evasion() == 1);
  CHECK(hero.weak_retaliation() == 1);
  hero.OnTurnStart();
  CHECK(hero.thorns() == 0);
  CHECK(hero.damage_reduction() == 0);
  CHECK(hero.evasion() == 0);
  CHECK(hero.weak_retaliation() == 0);
}

void TestRegenerationHealsAndTicks() {
  Hero hero("战士", 30, 3);
  hero.TakeDamage(10);
  hero.AddRegeneration(5);
  CHECK(hero.TickRegeneration() == 5);
  CHECK(hero.hp() == 25);
  CHECK(hero.regeneration() == 4);

  hero.AddRegeneration(10);
  CHECK(hero.TickRegeneration() == 5);  // Capped by the missing hp.
  CHECK(hero.hp() == 30);
  CHECK(hero.regeneration() == 13);
}

void TestWeakRetaliationSurvivesEnemyTurn() {
  Fixture f(Repeat(10, 1, 1), Slimes(1, 20, 6));
  f.battle.Start();
  f.hero.AddWeakRetaliation(1);
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 74);
  // Weak applied during the enemy's own attack must not vanish at once.
  CHECK(f.battle.enemies()[0]->weak() == 1);
}

void TestHeroWeakTicksAfterPlayerTurn() {
  Fixture f(Repeat(10, 1, 6), Slimes(1, 100, 6));
  f.hero.AddWeak(1);  // Applied before the turn starts, so it is not masked.
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 96);  // 6 * 3 / 4 = 4.
  f.battle.EndPlayerTurn();
  CHECK(f.hero.weak() == 0);
  CHECK(f.hero.hp() == 74);
}

void TestEnemyWeakTicksAfterItsTurn() {
  Fixture f(Repeat(10, 1, 1), Slimes(1, 100, 8));
  f.battle.Start();
  f.battle.enemies()[0]->AddWeak(1);
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 74);  // 8 * 3 / 4 = 6.
  CHECK(f.battle.enemies()[0]->weak() == 0);
}

void TestThornArmorCardRetaliates() {
  CardSpec armor;
  armor.kind = CardKind::kSkill;
  armor.name = "荆棘甲";
  armor.cost = 1;
  armor.block = 4;
  armor.turn_thorns = 4;
  Cards cards;
  for (int i = 0; i < 10; ++i) {
    cards.push_back(MakeCard(armor));
  }
  Fixture f(std::move(cards), Slimes(1, 50, 6));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnHero()) == PlayResult::kOk);
  CHECK(f.hero.block() == 4);
  f.battle.EndPlayerTurn();
  CHECK(f.hero.hp() == 78);                // 6 damage, 4 blocked.
  CHECK(f.battle.enemies()[0]->hp() == 46);  // 4 thorns.
}

void TestLightningHitsAllEnemies() {
  CardSpec lightning;
  lightning.kind = CardKind::kActive;
  lightning.name = "雷击";
  lightning.cost = 1;
  lightning.damage = 9;
  lightning.scope = TargetScope::kAllEnemies;
  Cards cards;
  for (int i = 0; i < 10; ++i) {
    cards.push_back(MakeCard(lightning));
  }
  Fixture f(std::move(cards), Slimes(2, 44, 0));
  f.battle.Start();
  CHECK(dynamic_cast<const EffectCard*>(f.deck.CardAt(0)) != nullptr);
  CHECK(f.deck.CardAt(0)->Description().find("对所有敌人造成 9 点伤害") !=
        std::string::npos);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.enemies().size() == 2);
  CHECK(f.battle.enemies()[0]->hp() == 35);
  CHECK(f.battle.enemies()[1]->hp() == 35);
}

void TestCleaveHitsTheEnemyBehind() {
  CardSpec cleave;
  cleave.kind = CardKind::kActive;
  cleave.name = "劈砍";
  cleave.cost = 2;
  cleave.damage = 6;
  cleave.scope = TargetScope::kTargetAndBehind;
  Cards cards;
  for (int i = 0; i < 10; ++i) {
    cards.push_back(MakeCard(cleave));
  }
  Fixture f(std::move(cards), Slimes(3, 44, 0));
  f.battle.Start();
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(1)) == PlayResult::kOk);
  CHECK(f.battle.enemies()[0]->hp() == 44);  // In front of the target.
  CHECK(f.battle.enemies()[1]->hp() == 38);  // The chosen enemy.
  CHECK(f.battle.enemies()[2]->hp() == 38);  // The one behind it.
}

void TestThornsCanDefeatTheHero() {
  Fixture f(Repeat(10, 1, 6), Slimes(1, 20, 0), 10);
  f.battle.Start();
  f.battle.enemies()[0]->AddThorns(20);
  CHECK(f.battle.TryPlayCard(0, Target::OnEnemy(0)) == PlayResult::kOk);
  CHECK(f.battle.phase() == BattlePhase::kDefeat);
  CHECK(f.hero.hp() == 0);
}

struct TestCase {
  const char* name;
  void (*run)();
};

}  // namespace

int main() {
  const TestCase tests[] = {
      {"block absorbs damage first", TestBlockAbsorbsDamageFirst},
      {"damage edge cases", TestDamageEdgeCases},
      {"block clears at own turn start", TestBlockClearsAtOwnTurnStart},
      {"draw reshuffles discard", TestDrawReshufflesDiscard},
      {"draw stops when both piles empty", TestDrawStopsWhenBothPilesEmpty},
      {"no card is drawn twice", TestNoCardIsDrawnTwice},
      {"not enough energy changes nothing",
       TestNotEnoughEnergyChangesNothing},
      {"invalid index and wrong phase", TestInvalidIndexAndWrongPhase},
      {"wrong target side is rejected", TestWrongTargetSideIsRejected},
      {"missing enemy index is rejected", TestMissingEnemyIndexIsRejected},
      {"attack hurts only the chosen enemy",
       TestAttackHurtsOnlyTheChosenEnemy},
      {"defend card adds block", TestDefendCardAddsBlock},
      {"enemies act in order", TestEnemiesActInOrder},
      {"block protects from attack", TestBlockProtectsFromEnemyAttack},
      {"enemies have their own intents", TestEnemiesHaveOwnIntents},
      {"shellback alternates guard and attack",
       TestShellbackAlternatesGuardAndAttack},
      {"shellback block absorbs hero attack",
       TestShellbackBlockAbsorbsHeroAttack},
      {"dead enemy is removed, battle goes on",
       TestDeadEnemyIsRemovedAndBattleContinues},
      {"victory when all enemies dead", TestVictoryWhenAllEnemiesDead},
      {"defeat stops remaining enemies", TestDefeatStopsRemainingEnemies},
      {"summary counts the battle", TestSummaryCountsTheBattle},
      {"same seed same shuffle", TestSameSeedSameShuffle},
      {"orc cycles attack, guard and heavy attack",
       TestOrcCyclesAttackGuardAndHeavyAttack},
      {"sporeling special attack poisons", TestSporelingSpecialAttackPoisons},
      {"special attack cools down for two turns",
       TestSpecialAttackCoolsDownForTwoTurns},
      {"dragon fire attack burns rattan armor",
       TestDragonFireAttackBurnsRattanArmor},
      {"special effects require HP loss", TestSpecialHitNeedsHpLoss},
      {"two-hero battle", TestTwoHeroBattle},
      {"ally target cards and ultra instinct", TestAllyTargetCardsAndUltraInstinct},
      {"flying layers halve and break", TestFlyingLayersHalveAndBreak},
      {"flying refills each round", TestFlyingRefillsEachRoundInBattle},
      {"slime king splits into two slimes", TestSlimeKingSplitsIntoTwoSlimes},
      {"blocked poison hit does not poison",
       TestBlockedPoisonHitDoesNotPoison},
      {"frozen hero cannot play attack cards",
       TestFrozenHeroCannotPlayAttackCards},
      {"enemy tags and gold", TestEnemyTagsAndGold},
      {"victory pays gold by enemy tag", TestVictoryPaysGoldByEnemyTag},
      {"run checkpoint", TestRunCheckpoint},
      {"custom hero checkpoint", TestCustomCheckpoint},
      {"relic recommendations", TestRelicRecommendations},
      {"reward preferences", TestRewardPreferences},
      {"small reward pool", TestSmallRewardPool},
      {"reward cards are new and taken once",
       TestRewardCardsAreNewAndTakenOnce},
      {"shop needs a rest point and gold", TestShopNeedsARestPointAndGold},
      {"per-node shop stock and persistence", TestShopStockRoundTripAndPurchases},
      {"shop items work", TestShopItemsWork},
      {"strength potion lasts five turns", TestStrengthPotionLastsFiveTurns},
      {"voodoo hits every enemy and poisons", TestVoodooHitsEveryEnemyAndPoisons},
      {"qi dan tian stores energy as strength",
       TestQiDanTianStoresEnergyAsStrength},
      {"shop sells adrenaline and golden bell",
       TestShopSellsAdrenalineAndGoldenBell},
      {"card kinds and consumable lifetime", TestCardKindsAndConsumableLifetime},
      {"hand and health scaling", TestHandAndHealthScaling},
      {"previous loss cards", TestPreviousLossCards},
      {"golden bell ignores damage until the next turn",
       TestGoldenBellIgnoresDamageUntilTheNextTurn},
      {"blood feast hits, heals and gives energy",
       TestBloodFeastHitsHealsAndGivesEnergy},
      {"hunting net cannot be dodged by flyers",
       TestHuntingNetClearsFlying},
      {"invincible skips poison and burn damage",
       TestInvincibleSkipsPoisonAndBurnDamage},
      {"enemy placement follows the level type",
       TestEnemyPlacementFollowsTheLevelType},
      {"log order", TestLogOrder},
      {"legacy shortcut", TestLegacyShortcut},
      {"edge rules", TestEdgeRules},
      {"editor deletion", TestEditorDeletion},
      {"swap rows", TestSwapRows},
      {"fit crossings", TestFitCrossings},
      {"layer limits", TestLayerLimits},
      {"remove node drops its edges", TestRemoveNodeDropsItsEdges},
      {"deleting a layer renumbers the rest",
       TestDeletingALayerRenumbersTheRest},
      {"new level cannot skip a layer", TestNewLevelCannotSkipALayer},
      {"parse closes layer gaps", TestParseClosesLayerGaps},
      {"play problems", TestPlayProblems},
      {"library add and remove", TestLibraryAddAndRemove},
      {"default map shape", TestDefaultMapShape},
      {"chapter routes", TestChapterRoutes},
      {"shellback threshold", TestShellbackThreshold},
      {"library round trip", TestLibraryRoundTrip},
      {"empty library round trip", TestEmptyLibraryRoundTrip},
      {"library rejects bad text", TestLibraryRejectsBadText},
      {"old tree format gains layers", TestOldTreeFormatGainsLayers},
      {"enemy catalog", TestEnemyCatalog},
      {"run starts with the first layer", TestRunStartsWithTheFirstLayer},
      {"run on unplayable map offers nothing",
       TestRunOnUnplayableMapOffersNothing},
      {"chest rewards", TestChestRewards},
      {"chest chain", TestChestChain},
      {"drop pool", TestDropPool},
      {"drop settlement", TestDropSettlement},
      {"drop save", TestDropSave},
      {"starter assignments", TestStarterAssignments},
      {"turn end order", TestTurnEndOrder},
      {"badge", TestBadge},
      {"star crystal", TestStarCrystal},
      {"forest heart", TestForestHeart},
      {"guard starter relic", TestGuardStarterRelic},
      {"run win opens the successors", TestRunWinOpensTheSuccessors},
      {"hero hp and deck carry over", TestHeroHpAndDeckCarryOver},
      {"duplicate enemies get suffixes", TestDuplicateEnemiesGetSuffixes},
      {"run won after last level", TestRunWonAfterLastLevel},
      {"run lost when hero dies", TestRunLostWhenHeroDies},
      {"non-battle levels are passed through",
       TestNonBattleLevelsArePassedThrough},
      {"hero roster", TestHeroRoster},
      {"preset decks match heroes", TestPresetDecksMatchHeroes},
      {"deck recipes", TestDeckRecipes},
      {"deck library removes custom decks",
       TestDeckLibraryRemovesCustomDecks},
      {"deck library updates custom decks",
       TestDeckLibraryUpdatesCustomDecks},
      {"card catalog carries numbers", TestCardCatalogCarriesNumbers},
      {"make card chooses the right class", TestMakeCardChoosesTheRightClass},
      {"run builds the selected hero", TestRunBuildsTheSelectedHero},
      {"deck recipe for a custom hero", TestDeckRecipeForCustomHero},
      {"run builds a custom hero", TestRunBuildsACustomHero},
      {"vulnerable amplifies damage", TestVulnerableAmplifiesDamage},
      {"vulnerable applies before block", TestVulnerableAppliesBeforeBlock},
      {"hero vulnerable covers the enemy phase",
       TestHeroVulnerableCoversTheEnemyPhase},
      {"poison ignores block", TestPoisonReducesAttackDamage},
      {"burn ticks and expires", TestBurnTicksAndExpires},
      {"clear statuses", TestClearStatuses},
      {"vulnerable affects later attacks", TestVulnerableAffectsLaterAttacks},
      {"multi hit and draw", TestMultiHitAndDraw},
      {"effect card block", TestEffectCardBlock},
      {"effect card random discard", TestEffectCardRandomDiscard},
      {"shield wall counts earlier skills", TestShieldWallCountsEarlierSkills},
      {"combo shot counts earlier attacks", TestComboShotCountsEarlierAttacks},
      {"vow strike compares current hp", TestVowStrikeComparesCurrentHp},
      {"arcane blast draws with a skill in hand",
       TestArcaneBlastDrawsWithSkillInHand},
      {"arcane blast without a skill in hand",
       TestArcaneBlastWithoutSkillInHand},
      {"condition counters reset each turn",
       TestConditionCountersResetEachTurn},
      {"card catalog carries new statuses",
       TestCatalogCarriesNewStatuses},
      {"conditional card description", TestConditionalCardDescription},
      {"poison reduces enemy attack",
       TestPoisonReducesEnemyAttack},
      {"poison kills enemy during its turn",
       TestPoisonDoesNotKillDuringItsTurn},
      {"hero poison at turn start", TestHeroPoisonAtTurnStart},
      {"hero survives poison at turn start",
       TestHeroSurvivesPoisonAtTurnStart},
      {"freeze skips the enemy turn", TestFreezeSkipsTheEnemyTurn},
      {"burn ticks for two enemy turns", TestBurnTicksForTwoEnemyTurns},
      {"stun adds damage for one round", TestStunAddsDamageForOneRound},
      {"focus adds three damage for two turns",
       TestFocusAddsThreeDamageForTwoTurns},
      {"focus card applies after its damage",
       TestFocusCardAppliesAfterItsDamage},
      {"flow dodges the first attack", TestFlowDodgesTheFirstAttack},
      {"flow survives another card", TestFlowSurvivesAnotherCard},
      {"thorn armor burns away on fire", TestThornArmorBurnsAwayOnFire},
      {"rattan armor exhausts", TestRattanArmorExhausts},
      {"adrenaline refills energy", TestAdrenalineRefillsEnergy},
      {"quick step asks for a redraw", TestQuickStepAsksForARedraw},
      {"seven wounds hurts itself", TestSevenWoundsHurtsItself},
      {"first aid heals", TestFirstAidHeals},
      {"iron wall locks only active cards",
       TestIronWallLocksOnlyActiveCards},
      {"regroup clears negative statuses",
       TestRegroupClearsNegativeStatuses},
      {"damage pipeline order", TestDamagePipelineOrder},
      {"ember charm", TestEmberCharm},
      {"block pipeline order", TestBlockPipelineOrder},
      {"damage reduction and evasion", TestDamageReductionAndEvasion},
      {"thorns retaliate", TestThornsRetaliate},
      {"turn effects clear at turn start", TestTurnEffectsClearAtTurnStart},
      {"regeneration heals and ticks", TestRegenerationHealsAndTicks},
      {"weak retaliation survives the enemy turn",
       TestWeakRetaliationSurvivesEnemyTurn},
      {"hero weak ticks after the player turn",
       TestHeroWeakTicksAfterPlayerTurn},
      {"enemy weak ticks after its turn", TestEnemyWeakTicksAfterItsTurn},
      {"thorn armor card retaliates", TestThornArmorCardRetaliates},
      {"lightning hits all enemies", TestLightningHitsAllEnemies},
      {"cleave hits the enemy behind", TestCleaveHitsTheEnemyBehind},
      {"thorns can defeat the hero", TestThornsCanDefeatTheHero},
  };
  for (const TestCase& test : tests) {
    const int before = g_failures;
    test.run();
    std::cout << (g_failures == before ? "[ OK ] " : "[FAIL] ") << test.name
              << "\n";
  }
  std::cout << g_checks << " checks, " << g_failures << " failures\n";
  return g_failures == 0 ? 0 : 1;
}
