// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

// Dependency-free tests for the combat layer. Build and run with
// scripts/run_tests.sh.

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "combat/battle.h"

namespace {

using sts::combat::AttackCard;
using sts::combat::Battle;
using sts::combat::BattleLog;
using sts::combat::BattlePhase;
using sts::combat::Card;
using sts::combat::DefendCard;
using sts::combat::Deck;
using sts::combat::Hero;
using sts::combat::IntentKind;
using sts::combat::PlayResult;
using sts::combat::Slime;
using sts::combat::TargetSide;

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

Cards Repeat(int count, int cost, int damage) {
  Cards cards;
  for (int i = 0; i < count; ++i) {
    cards.push_back(std::make_unique<AttackCard>("打击", cost, damage));
  }
  return cards;
}

std::unique_ptr<Battle> MakeBattle(Cards cards, int enemy_hp = 44,
                                   int enemy_attack = 6,
                                   std::uint32_t seed = 1) {
  return std::make_unique<Battle>(std::make_unique<Hero>("战士", 80, 3),
                                  std::make_unique<Slime>(enemy_hp,
                                                          enemy_attack),
                                  std::move(cards), seed);
}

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
  CHECK(deck.Draw(5) == 3);
  CHECK(deck.Draw(1) == 0);
  CHECK(deck.hand_size() == 3);
}

void TestNotEnoughEnergyChangesNothing() {
  auto battle = MakeBattle(Repeat(5, 4, 6));
  battle->Start();
  const int hand = battle->deck().hand_size();
  const int energy = battle->hero().energy();
  const std::size_t log_size = battle->log().entries().size();
  CHECK(battle->TryPlayCard(0, TargetSide::kEnemy) ==
        PlayResult::kNotEnoughEnergy);
  CHECK(battle->deck().hand_size() == hand);
  CHECK(battle->deck().discard_pile_size() == 0);
  CHECK(battle->hero().energy() == energy);
  CHECK(battle->enemy().hp() == 44);
  CHECK(battle->log().entries().size() == log_size);
  CHECK(!battle->last_message().empty());
}

void TestInvalidIndexAndWrongPhase() {
  auto battle = MakeBattle(Repeat(5, 1, 6));
  CHECK(battle->TryPlayCard(0, TargetSide::kEnemy) ==
        PlayResult::kNotPlayerTurn);
  battle->Start();
  CHECK(battle->TryPlayCard(99, TargetSide::kEnemy) ==
        PlayResult::kInvalidHandIndex);
  CHECK(battle->hero().energy() == 3);
  CHECK(battle->deck().hand_size() == 5);
}

void TestWrongTargetIsRejected() {
  Cards cards;
  cards.push_back(std::make_unique<AttackCard>("打击", 1, 6));
  cards.push_back(std::make_unique<DefendCard>("防御", 1, 5));
  auto battle = MakeBattle(std::move(cards));
  battle->Start();
  const int energy = battle->hero().energy();
  for (std::size_t i = 0; i < 2; ++i) {
    const bool is_attack = battle->deck().CardAt(i)->name() == "打击";
    const TargetSide wrong = is_attack ? TargetSide::kHero : TargetSide::kEnemy;
    CHECK(battle->TryPlayCard(i, wrong) == PlayResult::kInvalidTarget);
  }
  CHECK(battle->hero().energy() == energy);
  CHECK(battle->deck().hand_size() == 2);
  CHECK(battle->deck().discard_pile_size() == 0);
  CHECK(battle->enemy().hp() == 44);
  CHECK(battle->hero().block() == 0);
}

void TestPlayCardMovesToDiscardAndHurtsEnemy() {
  auto battle = MakeBattle(Repeat(5, 1, 6));
  battle->Start();
  CHECK(battle->TryPlayCard(0, TargetSide::kEnemy) == PlayResult::kOk);
  CHECK(battle->deck().hand_size() == 4);
  CHECK(battle->deck().discard_pile_size() == 1);
  CHECK(battle->hero().energy() == 2);
  CHECK(battle->enemy().hp() == 38);
}

void TestDefendCardAddsBlock() {
  Cards cards;
  for (int i = 0; i < 5; ++i) {
    cards.push_back(std::make_unique<DefendCard>("防御", 1, 5));
  }
  auto battle = MakeBattle(std::move(cards));
  battle->Start();
  CHECK(battle->TryPlayCard(0, TargetSide::kHero) == PlayResult::kOk);
  CHECK(battle->hero().block() == 5);
  CHECK(battle->TryPlayCard(0, TargetSide::kHero) == PlayResult::kOk);
  CHECK(battle->hero().block() == 10);
}

void TestEnemyIntentAndTurnLoop() {
  auto battle = MakeBattle(Repeat(10, 1, 1));
  battle->Start();
  CHECK(battle->enemy().intent().kind == IntentKind::kAttack);
  CHECK(battle->enemy().intent().value == 6);
  CHECK(battle->turn() == 1);
  battle->EndPlayerTurn();
  CHECK(battle->hero().hp() == 74);
  CHECK(battle->phase() == BattlePhase::kPlayerTurn);
  CHECK(battle->turn() == 2);
  CHECK(battle->hero().energy() == 3);
  CHECK(battle->deck().hand_size() == 5);
  // The old hand was discarded, then five more were drawn.
  CHECK(battle->deck().hand_size() + battle->deck().draw_pile_size() +
            battle->deck().discard_pile_size() == 10);
}

void TestBlockProtectsFromEnemyAttack() {
  Cards cards;
  for (int i = 0; i < 5; ++i) {
    cards.push_back(std::make_unique<DefendCard>("防御", 1, 5));
  }
  auto battle = MakeBattle(std::move(cards));
  battle->Start();
  battle->TryPlayCard(0, TargetSide::kHero);
  battle->EndPlayerTurn();
  CHECK(battle->hero().hp() == 79);
  // Block was spent on the attack and, anyway, cleared on the new turn.
  CHECK(battle->hero().block() == 0);
}

void TestVictoryEndsBattleAtOnce() {
  auto battle = MakeBattle(Repeat(5, 1, 6), 6);
  battle->Start();
  CHECK(battle->TryPlayCard(0, TargetSide::kEnemy) == PlayResult::kOk);
  CHECK(battle->phase() == BattlePhase::kVictory);
  CHECK(battle->IsOver());
  CHECK(battle->TryPlayCard(0, TargetSide::kEnemy) == PlayResult::kBattleEnded);
  battle->EndPlayerTurn();
  CHECK(battle->hero().hp() == 80);  // The dead enemy never acted.
}

void TestDefeat() {
  auto battle = MakeBattle(Repeat(5, 1, 1), 44, 100);
  battle->Start();
  battle->EndPlayerTurn();
  CHECK(battle->hero().hp() == 0);
  CHECK(battle->phase() == BattlePhase::kDefeat);
  CHECK(battle->TryPlayCard(0, TargetSide::kEnemy) == PlayResult::kBattleEnded);
}

void TestSameSeedSameShuffle() {
  auto a = sts::combat::CreateStarterBattle(42);
  auto b = sts::combat::CreateStarterBattle(42);
  a->Start();
  b->Start();
  bool same = a->deck().hand_size() == b->deck().hand_size();
  for (int i = 0; same && i < a->deck().hand_size(); ++i) {
    same = a->deck().CardAt(i)->name() == b->deck().CardAt(i)->name();
  }
  CHECK(same);
}

void TestLogOrder() {
  auto battle = MakeBattle(Repeat(5, 1, 6));
  battle->Start();
  battle->TryPlayCard(0, TargetSide::kEnemy);
  battle->EndPlayerTurn();
  const auto& entries = battle->log().entries();
  CHECK(entries.size() == 6);
  CHECK(entries.front().find("战斗开始") != std::string::npos);
  CHECK(entries[2].find("使用「打击」") != std::string::npos);
  CHECK(entries[4].find("攻击") != std::string::npos);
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
      {"not enough energy changes nothing",
       TestNotEnoughEnergyChangesNothing},
      {"invalid index and wrong phase", TestInvalidIndexAndWrongPhase},
      {"wrong target is rejected", TestWrongTargetIsRejected},
      {"play card moves to discard", TestPlayCardMovesToDiscardAndHurtsEnemy},
      {"defend card adds block", TestDefendCardAddsBlock},
      {"enemy intent and turn loop", TestEnemyIntentAndTurnLoop},
      {"block protects from attack", TestBlockProtectsFromEnemyAttack},
      {"victory ends battle at once", TestVictoryEndsBattleAtOnce},
      {"defeat", TestDefeat},
      {"same seed same shuffle", TestSameSeedSameShuffle},
      {"log order", TestLogOrder},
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
