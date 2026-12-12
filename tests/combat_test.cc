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
#include "run/run.h"

namespace {

using sts::combat::AttackCard;
using sts::combat::Battle;
using sts::combat::BattleLog;
using sts::combat::BattlePhase;
using sts::combat::Card;
using sts::combat::DefendCard;
using sts::combat::Deck;
using sts::combat::Enemy;
using sts::combat::EnemyKind;
using sts::combat::EnemySpec;
using sts::combat::Hero;
using sts::combat::IntentKind;
using sts::combat::PlayResult;
using sts::combat::Shellback;
using sts::combat::Slime;
using sts::combat::Target;
using sts::run::Run;
using sts::run::RunState;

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
    CHECK(deck.PlayCard(0, hero, slime, log));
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
  Run a(42);
  Run b(42);
  a.EnterLevel(0)->Start();
  b.EnterLevel(0)->Start();
  bool same = a.battle()->deck().hand_size() == b.battle()->deck().hand_size();
  for (int i = 0; same && i < a.battle()->deck().hand_size(); ++i) {
    same = a.battle()->deck().CardAt(i)->name() ==
           b.battle()->deck().CardAt(i)->name();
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

// ---- Run and level map ----------------------------------------------

void TestLevelMapShape() {
  const auto map = sts::run::LevelMap::CreateDefault();
  CHECK(map.nodes().size() == 3);
  const auto* start = map.Find(map.start_id());
  CHECK(start != nullptr);
  CHECK(start->next.size() == 2);
  for (int id : start->next) {
    const auto* branch = map.Find(id);
    CHECK(branch != nullptr);
    CHECK(branch->next.empty());
    CHECK(branch->depth == 1);
  }
  CHECK(map.Find(99) == nullptr);
}

void TestRunOnlyAllowsAvailableLevels() {
  Run run(5);
  CHECK(run.state() == RunState::kChoosingLevel);
  CHECK(run.available_levels().size() == 1);
  CHECK(run.EnterLevel(1) == nullptr);  // Branches are locked at first.
  CHECK(run.EnterLevel(77) == nullptr);
  CHECK(run.state() == RunState::kChoosingLevel);
  CHECK(run.EnterLevel(0) != nullptr);
  CHECK(run.state() == RunState::kInBattle);
  CHECK(run.EnterLevel(0) == nullptr);  // Already in a battle.
  CHECK(run.Settle() == nullptr);       // Not finished yet.
}

void TestRunWinChoosesNextLevel() {
  Run run(5);
  run.EnterLevel(0)->Start();
  AutoPlay(run.battle());
  CHECK(run.battle()->phase() == BattlePhase::kVictory);
  const int hp_after = run.hero().hp();
  const auto* settlement = run.Settle();
  CHECK(settlement != nullptr);
  CHECK(settlement->won);
  CHECK(!settlement->run_finished);
  CHECK(settlement->hero_hp == hp_after);
  CHECK(run.state() == RunState::kChoosingLevel);
  CHECK(run.available_levels().size() == 2);
  CHECK(run.cleared_levels().size() == 1);
  CHECK(run.Settle() == settlement);  // Idempotent.
  CHECK(run.cleared_levels().size() == 1);
}

void TestHeroHpAndDeckCarryOver() {
  Run run(5);
  run.EnterLevel(0)->Start();
  AutoPlay(run.battle());
  run.Settle();
  const int hp_after_first = run.hero().hp();
  CHECK(hp_after_first < 30 || run.battle()->summary().hero_hp_lost == 0);
  CHECK(run.hero().block() == 0);
  CHECK(run.hero().energy() == run.hero().base_energy());

  auto* second = run.EnterLevel(2);
  CHECK(second != nullptr);
  CHECK(run.hero().hp() == hp_after_first);  // Not healed between levels.
  second->Start();
  CHECK(second->summary().hero_hp_at_start == hp_after_first);
  // All ten cards are gathered again: hand + draw pile hold the whole deck.
  CHECK(run.deck().total_cards() == 10);
  CHECK(run.deck().hand_size() + run.deck().draw_pile_size() == 10);
  CHECK(run.deck().discard_pile_size() == 0);
  CHECK(second->enemies().size() == 2);
}

void TestRunWonAfterLastLevel() {
  Run run(11);
  run.EnterLevel(0)->Start();
  AutoPlay(run.battle());
  run.Settle();
  CHECK(run.EnterLevel(1) != nullptr);
  run.battle()->Start();
  AutoPlay(run.battle());
  if (run.battle()->phase() == BattlePhase::kVictory) {
    const auto* settlement = run.Settle();
    CHECK(settlement->run_finished);
    CHECK(run.state() == RunState::kWon);
    CHECK(run.available_levels().empty());
    CHECK(run.EnterLevel(2) == nullptr);
  } else {
    CHECK(run.Settle()->run_finished);
    CHECK(run.state() == RunState::kLost);
  }
}

void TestRunLostWhenHeroDies() {
  Run run(5);
  run.EnterLevel(0)->Start();
  for (int i = 0; i < 20 && !run.battle()->IsOver(); ++i) {
    run.battle()->EndPlayerTurn();  // Never play a card.
  }
  CHECK(run.battle()->phase() == BattlePhase::kDefeat);
  const auto* settlement = run.Settle();
  CHECK(settlement != nullptr);
  CHECK(!settlement->won);
  CHECK(settlement->run_finished);
  CHECK(run.state() == RunState::kLost);
  CHECK(run.available_levels().empty());
  CHECK(run.EnterLevel(1) == nullptr);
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
      {"log order", TestLogOrder},
      {"level map shape", TestLevelMapShape},
      {"run only allows available levels", TestRunOnlyAllowsAvailableLevels},
      {"run win chooses next level", TestRunWinChoosesNextLevel},
      {"hero hp and deck carry over", TestHeroHpAndDeckCarryOver},
      {"run won after last level", TestRunWonAfterLastLevel},
      {"run lost when hero dies", TestRunLostWhenHeroDies},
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
