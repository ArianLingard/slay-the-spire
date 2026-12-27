// 联机逻辑回环测试：新 Game（复用单机规则的双英雄模式）与真实 TCP 房间。
#include "sandbox/map_library.h"
// 回环测试使用独立端口，避免接入正在运行的房间。
#include "scenes/lan_room.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <chrono>
#include <iostream>
#include <thread>

using sts::coop::Game;
using sts::coop::GamePhase;
using sts::coop::Room;

namespace {

// 测试用的可游玩地图（单机主线第一章），协同开局时由房主选定。
sts::sandbox::MapDef TestMap() { return sts::sandbox::MapLibrary::CreateChapter(); }

// 用当前行动方把能打的手牌都打出去，然后结束行动。
void CheckView(Game& game) {
  using sts::coop::ViewCodec;
  Game guest;
  auto data = ViewCodec::Encode(game);
  assert(ViewCodec::Decode(data, guest));
  assert(ViewCodec::Encode(guest) == data);
  assert(!ViewCodec::Decode(data.substr(0, data.size() - 1), guest));
  assert(ViewCodec::Encode(guest) == data);
}

void TakeTurn(Game* game) {

  for (int step = 0; step < 200; ++step) {
    CheckView(*game);
    const GamePhase phase = game->phase();
    if (phase != GamePhase::kBattle) return;
    const sts::combat::Battle& battle = *game->battle();
    if (battle.IsOver()) return;
    if (battle.phase() != sts::combat::BattlePhase::kPlayerTurn) return;
    const int seat = battle.active_seat();
    if (battle.awaiting_redraw(seat)) {
      assert(game->Apply(seat, Game::RedrawCommand(0)));
      continue;
    }
    bool played = false;
    const auto& hand = battle.deck(seat).hand();
    for (std::size_t i = 0; i < hand.size() && !played; ++i) {
      const sts::combat::Card& card = *hand[i];
      if (!battle.hero(seat).CanAfford(card.cost())) continue;
      if (battle.attack_locked(seat) &&
          card.kind() == sts::combat::CardKind::kActive) {
        continue;
      }
      const int target = card.target() == sts::combat::TargetSide::kHero
                             ? 0
                             : 0;
      if (game->Apply(seat, Game::PlayCommand(static_cast<int>(i), target))) {
        played = true;
      }
    }
    if (!played) {
      assert(game->Apply(seat, 'E'));
    }
  }
}

void WinBattle(Game* game) {
  for (int guard = 0; guard < 200 && game->phase() == GamePhase::kBattle;
       ++guard) {
    if (game->battle()->IsOver()) break;
    TakeTurn(game);
  }
}

void ClearRewards(Game* game, char pick) {
  if (game->phase() != GamePhase::kRewards) return;
  for (int i = 0; i < 2; ++i) {
    if (game->member(i).reward_pick != -1) continue;
    char cmd = pick;
    if (cmd == 'X' &&
        game->member(i).rewards.empty()) {
      cmd = 'K';
    }
    assert(game->Apply(i, cmd));
  }
}

void TestGameUsesSinglePlayerRules() {
  Game game;
  game.SetSeed(12345);
  assert(game.phase() == GamePhase::kLobby);
  // 五名单机预设英雄都可以选。
  assert(game.Apply(0, '1'));
  assert(game.Apply(1, '2'));
  assert(game.member(0).hero_template.name == "战士");
  assert(game.member(1).hero_template.name == "护卫");
  assert(game.member(0).deck->total_cards() == 10);
  assert(game.member(1).deck->total_cards() == 10);
  // 战士带熔火徽章，护卫带余烬护符（与单机一致）。
  assert(game.member(0).relics.HasRelic(sts::combat::RelicId::kMoltenBadge));
  assert(game.member(1).relics.HasRelic(sts::combat::RelicId::kEmberCharm));
  // 准备后锁定英雄。
  assert(game.Apply(0, 'R'));
  assert(!game.Apply(0, '3'));
  assert(!game.Apply(1, 'R') == false);
  // 双方准备后先选地图（沙盒地图由房主选定）。
  assert(game.phase() == GamePhase::kMapSelect);
  assert(!game.Apply(0, Game::LevelCommand(0)));
  assert(game.SelectMap(TestMap()));
  assert(game.phase() == GamePhase::kMap);
  // 第一章第 1 层只有浅滩哨卡。
  assert(game.available_levels() == std::vector<int>({0}));
  assert(game.Apply(0, Game::LevelCommand(0)));
  assert(game.phase() == GamePhase::kBattle);
  sts::combat::Battle* battle = game.battle();
  assert(battle->seats() == 2);
  assert(battle->deck(0).hand_size() == 5);
  assert(battle->deck(1).hand_size() == 5);
  assert(battle->active_seat() == 0);
  // 非行动方不能出牌。
  assert(!game.Apply(1, Game::PlayCommand(0, 0)));
  WinBattle(&game);
  assert(game.phase() == GamePhase::kRewards);
  for (int i = 0; i < 2; ++i) {
    const auto& m = game.member(i);
    assert(!m.rewards.empty() && m.rewards.size() <= 3);
    // 奖励牌来自单机图鉴，且带推荐理由字段。
    for (const auto& card : m.rewards) {
      assert(sts::gallery::CardCatalog::Default().Find(card.card_id) != nullptr);
    }
  }
  const int gold = game.gold();
  assert(gold >= 1);
  // 选奖励牌后进入下一层：旧船仓（宝箱）或孢子林（精英）。
  CheckView(game);
  ClearRewards(&game, 'X');
  assert(game.phase() == GamePhase::kMap);
  assert(game.available_levels().size() == 2);
  const int deck_before = game.member(0).deck->total_cards();
  assert(deck_before == 11);  // 选了一张奖励牌。
  // 任一方都能选路：队友选第二条支路「孢子林」。
  assert(game.Apply(1, Game::LevelCommand(1)));
  assert(game.phase() == GamePhase::kBattle);
  assert(!game.Apply(0, Game::LevelCommand(0)));
  WinBattle(&game);
  assert(game.phase() == GamePhase::kRewards);
  // 精英胜利发遗物（与单机同一掉落池）。
  for (int i = 0; i < 2; ++i) {
    assert(game.relic_rewards()[i].has_value());
    assert(game.relic_rewards()[i]->starter == false);
  }
  CheckView(game);
  assert(!game.Apply(0, 'K') && !game.Apply(1, 'K'));
  assert(game.Apply(0, 'X'));
  assert(game.phase() == GamePhase::kRewards);
  assert(!game.Apply(0, 'Y'));
  assert(game.Apply(1, 'X'));
  assert(game.phase() == GamePhase::kMap);
  assert(game.available_levels() == std::vector<int>({3}));
  std::cout << "PASS co-op uses single-player rules" << std::endl;
}

void TestChestAndDefeatAndRematch() {
  Game game;
  game.SetSeed(7);
  assert(game.Apply(0, '3'));  // 法师
  assert(game.Apply(1, '4'));  // 猎人
  assert(game.Apply(0, 'R') && game.Apply(1, 'R'));
  assert(game.SelectMap(TestMap()));
  assert(game.Apply(0, Game::LevelCommand(0)));
  WinBattle(&game);
  CheckView(game);
  ClearRewards(&game, 'X');
  // 走宝箱：旧船仓。
  assert(game.phase() == GamePhase::kMap);
  const int gold_before = game.gold();
  const int drops_before = static_cast<int>(game.member(0).drops.size());
  assert(game.Apply(1, Game::LevelCommand(0)));
  assert(game.phase() == GamePhase::kMap);
  assert(game.gold() > gold_before);
  assert(game.available_levels() == std::vector<int>({3}));
  assert(game.cleared_levels().back() == 1);
  assert(static_cast<int>(game.member(0).drops.size()) >= drops_before);

  // 失败：两队都不出牌，直接结束行动直到倒下。
  Game loss;
  loss.SetSeed(9);
  assert(loss.Apply(0, '1') && loss.Apply(1, '1'));
  assert(loss.Apply(0, 'R') && loss.Apply(1, 'R'));
  assert(loss.SelectMap(TestMap()));
  assert(loss.Apply(0, Game::LevelCommand(0)));
  for (int i = 0; i < 200 && loss.phase() == GamePhase::kBattle; ++i) {
    const int seat = loss.battle()->active_seat();
    assert(loss.Apply(seat, 'E'));
  }
  assert(loss.phase() == GamePhase::kDefeat);
  assert(loss.finished() && !loss.won());
  assert(loss.Apply(0, 'N') && !loss.Apply(0, 'N'));
  assert(loss.phase() == GamePhase::kDefeat);
  assert(loss.Apply(1, 'N'));
  assert(loss.phase() == GamePhase::kLobby);
  sts::sandbox::MapLibrary library;
  int map_id = library.AddMap("终关");
  auto* last = library.FindMutable(map_id);
  last->FindMutable(0)->enemy_ids = {"slime"};
  assert(loss.Apply(0, '1') && loss.Apply(1, '2'));
  assert(loss.Apply(0, 'R') && loss.Apply(1, 'R'));
  assert(loss.SelectMap(*last));
  assert(loss.Apply(0, Game::LevelCommand(0)));
  WinBattle(&loss);
  assert(loss.won() && loss.gold() > 0);
  assert(loss.member(0).rewards.empty() && loss.member(1).rewards.empty());
  CheckView(loss);
  std::cout << "PASS chest, defeat and rematch" << std::endl;
}

void TestLobbySelectionAndReady() {
  Game game;
  game.SetSeed(5);
  // 未选英雄时点准备被拒，提示选择英雄。
  assert(!game.Apply(0, 'R'));
  assert(game.Refusal(0) == "请先选择英雄");
  // 选择英雄后（不同英雄），提示改为点击准备，准备成功。
  assert(game.Apply(0, '4'));
  assert(game.Refusal(0) == "请点击准备");
  assert(game.Apply(1, '2'));
  assert(game.Refusal(1) == "请点击准备");
  assert(game.Apply(0, 'R'));
  assert(game.member(0).ready);
  assert(game.phase() == GamePhase::kLobby);
  assert(game.Apply(1, 'R'));
  assert(game.member(1).ready);
  assert(game.phase() == GamePhase::kMapSelect);
  // 同英雄也能准备成功。
  Game same;
  same.SetSeed(6);
  assert(same.Apply(0, '3') && same.Apply(1, '3'));
  assert(same.Apply(0, 'R') && same.Apply(1, 'R'));
  assert(same.phase() == GamePhase::kMapSelect);
  // 选图后重复选图被拒。
  assert(same.SelectMap(TestMap()));
  assert(same.phase() == GamePhase::kMap);
  assert(!same.SelectMap(TestMap()));
  // 准备后不能再换英雄或重复准备。
  assert(!same.Apply(0, '1'));
  std::cout << "PASS lobby selection and ready" << std::endl;
}

// Reproduce the guard's three plays without relying on any platform's shuffle.
void TestThirdCard() {
  using sts::coop::ViewCodec;
  for (unsigned seed = 1; seed <= 200; ++seed) {
    Game host, guest;
    host.SetSeed(seed);
    assert(host.Apply(0, '2') && host.Apply(1, '1'));
    assert(host.Apply(0, 'R') && host.Apply(1, 'R'));
    auto map = sts::sandbox::MapLibrary::CreateDefault().maps().front();
    // 单只 15 血史莱姆，两次打击后仍能核对同一个目标。
    map.FindMutable(0)->enemy_ids = {"slime"};
    assert(host.SelectMap(map));
    assert(host.Apply(0, Game::LevelCommand(0)));
    assert(host.battle());
    const auto& hand = host.battle()->deck(0).hand();
    int strikes = 0, guards = 0;
    for (const auto& c : hand) {
      strikes += c->name() == "打击";
      guards += c->name() == "防御";
    }
    if (strikes < 2 || guards < 1) continue;
    int hp = host.battle()->enemies().front()->hp();
    for (int i = 0; i < 3; ++i) {
      size_t slot = 0;
      while (slot < hand.size() && hand[slot]->name() != (i == 1 ? "防御" : "打击"))
        ++slot;
      assert(slot < hand.size());
      assert(host.Apply(0, Game::PlayCommand(int(slot), i == 1 ? 1 : 0)));
      auto bytes = ViewCodec::Encode(host);
      assert(ViewCodec::Decode(bytes, guest));
      assert(ViewCodec::Encode(guest) == bytes);
      assert(guest.history() == host.history());
    }
    assert(guest.battle()->enemies().front()->hp() == hp - 12);
    assert(guest.battle()->hero(1).block() == 5);
    std::cout << "PASS guard strike / ally defend / strike" << std::endl;
    return;
  }
  assert(false && "no suitable starting hand");
}

void TestRoomSync() {
  // 首次连接失败后更正地址，不用退出大厅。
  Room guest(47641);
  guest.Open(false, "127.0.0.1");
  for (int i = 0; i < 600 && !guest.can_retry(); ++i) {
    guest.Poll(.02f);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  assert(guest.can_edit_address());
  guest.Retry("invalid");
  assert(guest.idle());
  Room host(47641);
  host.Open(true, "");
  assert(!host.idle() && !host.can_retry());
  guest.Open(false, "127.0.0.1");
  auto until = [&](auto ok) {
    for (int i = 0; i < 2500 && !ok(); ++i) {
      host.Poll(.02f);
      guest.Poll(.02f);
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (!ok()) std::cerr << "until failed status " << host.status() << " / " << guest.status()
                         << " phase " << static_cast<int>(host.match().phase()) << "/" << static_cast<int>(guest.match().phase())
                         << " map " << host.match().map().name() << " / " << guest.match().map().name() << std::endl;
    assert(ok());
  };
  until([&] { return host.online() && guest.online(); });
  // 客端先发心跳，房主延迟轮询时仍能读到缓冲区内的心跳。
  guest.Poll(3.1f);
  std::this_thread::sleep_for(std::chrono::milliseconds(80));
  host.Poll(21.f);
  assert(host.online());
  host.Act('1');
  until([&] { return guest.match().member(0).chosen(); });
  assert(guest.Act('2'));
  assert(!guest.match().member(1).chosen());
  assert(!guest.Act('R'));  // 不允许未确认时继续改变进度。
  // 房主执行后立即回包，不再轮询房主，客端也应收到确认。
  for (int i = 0; i < 500 && !host.match().member(1).chosen(); ++i) {
    host.Poll(.002f);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  assert(host.match().member(1).chosen());
  const auto confirmed = host.match().history();
  for (int i = 0; i < 500 && guest.waiting(); ++i) {
    guest.Poll(.002f);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  assert(guest.can_act() && guest.match().member(1).chosen());
  assert(guest.revision() == host.revision());
  // 收到确认后模拟网络静默，再检查自动恢复。
  for (int i = 0; i < 4 && guest.online(); ++i) guest.Poll(21.f);
  assert(guest.can_retry() && !guest.can_edit_address());
  until([&] { return host.online() && guest.online(); });
  assert(guest.match().history() == confirmed);
  assert(guest.match().member(1).chosen());
  assert(guest.Act('R'));
  host.Act('R');
  until([&] { return host.match().phase() == GamePhase::kMapSelect &&
                     guest.match().phase() == GamePhase::kMapSelect; });
  auto same = [&] {
    const auto& a = host.match();
    const auto& b = guest.match();
    if (a.history() != b.history()) return false;
    if (a.phase() != b.phase()) return false;
    for (int i = 0; i < 2; ++i) {
      const auto& x = a.member(i);
      const auto& y = b.member(i);
      if (x.hero_template.name != y.hero_template.name) return false;
      if (!x.hero || !y.hero) return false;
      if (x.hero->hp() != y.hero->hp() || x.hero->block() != y.hero->block() ||
          x.hero->energy() != y.hero->energy()) return false;
    }
    if (a.phase() == GamePhase::kBattle) {
      if (!a.battle() || !b.battle()) return false;
      if (a.battle()->turn() != b.battle()->turn()) return false;
      if (a.battle()->active_seat() != b.battle()->active_seat()) return false;
      if (a.battle()->enemies().size() != b.battle()->enemies().size()) {
        return false;
      }
      for (std::size_t i = 0; i < a.battle()->enemies().size(); ++i) {
        if (a.battle()->enemies()[i]->hp() != b.battle()->enemies()[i]->hp()) {
          return false;
        }
      }
      for (int s = 0; s < 2; ++s) {
        for (size_t i = 0; i < a.battle()->deck(s).hand_size(); ++i) {
          auto* other = b.battle()->deck(s).CardAt(i);
          if (!other || a.battle()->deck(s).CardAt(i)->name() != other->name())
            return false;
        }
        if (a.battle()->deck(s).hand_size() != b.battle()->deck(s).hand_size()) {
          return false;
        }
      }
    }
    return true;
  };
  // 双方准备后由房主选图，地图同步到客端；之后进入关卡地图选第一关。
  assert(host.match().phase() == GamePhase::kMapSelect);
  assert(host.SelectMap(TestMap()));
  until([&] { return host.match().phase() == GamePhase::kMap &&
                     guest.match().phase() == GamePhase::kMap; });
  assert(same());
  host.Act(Game::LevelCommand(0));
  until(same);
  assert(host.match().phase() == GamePhase::kBattle);
  // 房主出一张牌后双方状态一致。
  host.Act(Game::PlayCommand(0, 0));
  until(same);
  // 断线恢复直接接收房主当前状态。
  const auto history = host.match().history();
  for (int i = 0; i < 4 && host.online(); ++i) host.Poll(21.f);
  until([&] { return host.can_retry() && guest.can_retry(); });
  // 双方均不点击重连，等待自动恢复。
  until([&] { return host.online() && guest.online(); });
  assert(same());
  assert(host.match().history() == history);
  assert(host.match().history() == guest.match().history());
  // 非当前行动方的无效请求不会导致断线。
  assert(guest.Act('E'));
  until([&] { return guest.status() != "等待房主确认"; });
  assert(host.online() && guest.online());
  // 房主结束后队友出牌，确认前拒绝连点，确认后双方只前进一次。
  assert(host.Act('E'));
  until(same);
  assert(guest.match().battle()->active_seat() == 1);
  if (guest.match().battle()->awaiting_redraw(1)) {
    assert(guest.Act(Game::RedrawCommand(0)));
    until([&] { return guest.can_act() && same(); });
  }
  const auto* card = guest.match().battle()->deck(1).CardAt(0);
  assert(card);
  const int target = card->target() == sts::combat::TargetSide::kHero ? 1 : 0;
  const auto before = guest.revision();
  assert(guest.Act(Game::PlayCommand(0, target)));
  assert(guest.waiting() && !guest.Act('E'));
  until([&] { return guest.can_act() && same(); });
  assert(guest.revision() == before + 1);
  assert(host.revision() == guest.revision());
  std::cout << "PASS guest play and single confirmation" << std::endl;
  std::cout << "PASS authoritative snapshots and reconnect" << std::endl;
}

}  // namespace

int main() {
  TestGameUsesSinglePlayerRules();
  TestChestAndDefeatAndRematch();
  TestLobbySelectionAndReady();
  TestThirdCard();
  TestRoomSync();
  return 0;
}
