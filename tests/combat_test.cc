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
#include "sandbox/enemy_catalog.h"
#include "sandbox/map_library.h"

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
  map.FindMutable(deep)->type = LevelType::kRest;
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

void TestLibraryRoundTrip() {
  MapLibrary library = MapLibrary::CreateDefault();
  const int id = library.AddMap("含 \\ 特殊\n字符=的地图");
  MapDef* map = library.FindMutable(id);
  const int event = map->AddNode("事件\n第二行", 2);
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
  CHECK(catalog.entries().size() == 3);
  CHECK(catalog.Find("slime") != nullptr);
  CHECK(catalog.Find("small_slime")->spec.max_hp == 8);
  CHECK(catalog.Find("shellback")->spec.kind == EnemyKind::kShellback);
  CHECK(catalog.Find("dragon") == nullptr);
  for (const auto& entry : catalog.entries()) {
    CHECK(!sts::sandbox::DescribeAction(entry.spec).empty());
    CHECK(sts::combat::MakeEnemy(entry.spec)->max_hp() == entry.spec.max_hp);
  }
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
  const int rest = map.AddNode("休息", 2);
  map.FindMutable(rest)->type = LevelType::kRest;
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
      {"library round trip", TestLibraryRoundTrip},
      {"empty library round trip", TestEmptyLibraryRoundTrip},
      {"library rejects bad text", TestLibraryRejectsBadText},
      {"old tree format gains layers", TestOldTreeFormatGainsLayers},
      {"enemy catalog", TestEnemyCatalog},
      {"run starts with the first layer", TestRunStartsWithTheFirstLayer},
      {"run on unplayable map offers nothing",
       TestRunOnUnplayableMapOffersNothing},
      {"run win opens the successors", TestRunWinOpensTheSuccessors},
      {"hero hp and deck carry over", TestHeroHpAndDeckCarryOver},
      {"duplicate enemies get suffixes", TestDuplicateEnemiesGetSuffixes},
      {"run won after last level", TestRunWonAfterLastLevel},
      {"run lost when hero dies", TestRunLostWhenHeroDies},
      {"non-battle levels are passed through",
       TestNonBattleLevelsArePassedThrough},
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
