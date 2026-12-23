// Windows LAN smoke test. Run without the game listening on TCP 37641.
#include "scenes/lan_room.h"
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <iostream>
#include <thread>
#include <chrono>
using sts::coop::Room;
using sts::coop::Match;

// 每张牌始终只出现在一个区域，包括营地新获得的牌
void CheckCards(const Match& game) {
  for (int seat = 0; seat < 2; ++seat) {
    const auto& p = game.player(seat);
    std::array<int, Match::kCards.size()> counts{};
    for (int id : p.hand) if (id) ++counts.at(id);
    for (int id : p.draw) ++counts.at(id);
    for (int id : p.discard) ++counts.at(id);
    std::array<int, Match::kCards.size()> expected{};
    for (int id : p.deck) ++expected.at(id);
    assert(counts == expected);
    assert(p.deck.size() >= 9 && p.deck.size() <= 13);
  }
}

void TestShuffle() {
  for (unsigned seed = 0; seed < 128; ++seed) {
    Match a, b;
    a.SetSeed(seed);
    b.SetSeed(seed);
    for (int seat : {0, 1}) {
      const char roles[] = {"WGA"[seed % 3], "WGA"[(seed / 3) % 3]};
      assert(a.Apply(seat, roles[seat]));
      assert(b.Apply(1 - seat, roles[1 - seat]));
      assert(a.Apply(seat, 'R'));
      assert(b.Apply(1 - seat, 'R'));
    }
    for (int step = 0; step < 6; ++step) {
      int seat = a.turn();
      assert(a.Apply(seat, 'E') && b.Apply(seat, 'E'));
      CheckCards(a);
      for (int i : {0, 1}) {
        assert(a.player(i).hand == b.player(i).hand);
        assert(a.player(i).draw == b.player(i).draw);
        assert(a.player(i).discard == b.player(i).discard);
      }
    }
    assert(a.round() == 4);
    assert(a.player(0).draw.size() == 6 && a.player(1).discard.empty());
  }
  std::cout << "PASS 128 seeds, reshuffle, card conservation" << std::endl;
}

// 队友先选，房主后选。换路线以后遗物与卡牌仍然属于各自座位。
void TestRewards() {
  std::array<bool, Match::kCards.size()> seen{};
  for (unsigned seed = 0; seed < 48; ++seed) {
    Match game;
    game.SetSeed(seed);
    assert(game.Apply(0, 'R') && game.Apply(1, 'R'));
    for (int stage = 0; stage < 3; ++stage) {
      for (int step = 0; step < 30 && !game.over(); ++step) {
        const int seat = game.turn();
        for (int wanted : {11, 9, 6, 7, 3, 1, 10, 8, 4, 2}) {
          for (int j = 0; j < 3; ++j) {
            if (game.player(seat).hand[j] == wanted) {
              game.Apply(seat, static_cast<char>('0' + j));
            }
          }
        }
        if (!game.over()) assert(game.Apply(seat, 'E'));
      }
      assert(game.looting());
      assert(!game.Apply(1, 'B') && !game.Apply(0, 'N'));
      assert(game.Apply(1, 'X') && !game.Apply(1, 'Y'));
      assert(game.Apply(0, 'X'));
      assert(!game.Apply(0, 'Z'));
      const int slot = (seed + stage) % 3;
      const int card = game.player(0).choices[slot];
      const auto& spec = Match::kCards[card];
      assert(game.Apply(0, static_cast<char>('B' + slot)));
      assert(!game.Apply(0, 'P'));
      assert(game.Apply(1, 'H'));
      if (stage != 1) {
        assert(game.routing());
        // 岔路自由选路：不是领路人的一方也可以决定下一张地图。
        const char pick = seed & (stage + 1) ? 'U' : 'L';
        assert(game.Apply(1 - stage / 2, pick));
        assert(!game.Apply(stage / 2, 'L'));
      }
      CheckCards(game);
      const auto& owner = game.player(0);
      assert(owner.hand[0] == card && owner.deck.size() == 10u + stage);
      assert(game.player(1).deck.size() == 9);
      const int energy = owner.hero.energy();
      const int strength = owner.hero.strength();
      const int hp = game.hp();
      const int ally = game.player(1).hero.hp();
      const int shield = game.player(1).hero.block();
      assert(game.Apply(0, '0') && !game.Apply(0, '0'));
      assert(owner.hero.energy() == energy - spec.cost);
      assert(game.hp() == hp - (spec.damage ? spec.damage + strength : 0));
      assert(game.poison() == spec.poison);
      assert(game.player(1).hero.hp() == std::min(45, ally + spec.heal));
      if (spec.team && spec.shield) assert(game.player(1).hero.block() >= shield + spec.shield);
      seen[card] = true;
      CheckCards(game);
    }
  }
  for (int i = 6; i <= 11; ++i) assert(seen[i]);
  std::cout << "PASS 48 reward seeds, all six cards, route ownership" << std::endl;
}

int main() {
  TestRewards();
  TestShuffle();
  Match loss;
  assert(!loss.Apply(0, '0'));
  assert(loss.Apply(0, 'R') && !loss.Apply(0, 'R'));
  assert(loss.Apply(1, 'R') && !loss.Apply(1, '0'));
  assert(!loss.Apply(0, '9'));
  for (int i = 0; i < 20 && !loss.over(); ++i) {
    assert(loss.Apply(loss.turn(), 'E'));
  }
  assert(loss.over());
  assert(loss.hp() == 86 && !loss.Apply(0, 'E'));
  assert(loss.Apply(0, 'N') && !loss.Apply(0, 'N'));
  assert(loss.Apply(1, 'N') && !loss.over() && !loss.round());
  assert(!loss.Apply(1, 'N'));
  Room host;
  host.Open(true, "");
  assert(!host.idle());
  {
    Room guest;
    guest.Open(false, "127.0.0.1");
    auto until = [&](auto ok) {
      for (int i = 0; i < 2500 && !ok(); ++i) {
        host.Poll(.002f);
        guest.Poll(.002f);
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
      if (!ok()) std::cerr << host.status() << " / " << guest.status() << std::endl;
      assert(ok());
    };
    until([&]{ return host.online() && guest.online(); });
    // 客端先发心跳，房主延迟轮询时仍能读到缓冲区内的心跳。
    guest.Poll(3.1f);
    std::this_thread::sleep_for(std::chrono::milliseconds(80));
    host.Poll(21.f);
    assert(host.online() && !host.match().round());
    guest.Act('R');
    host.Act('R');
    const auto& a = host.match();
    const auto& b = guest.match();
    until([&]{return a.round() && b.round();});
    auto same = [&]{
      if (a.history() != b.history() || a.stage() != b.stage() || a.enemy().life != b.enemy().life) return false;
      if (a.poison() != b.poison() || a.event() != b.event()) return false;
      if (a.hp()!=b.hp() || a.turn()!=b.turn() || a.round()!=b.round()) return false;
      for (int i=0; i<2; ++i) {
        const auto& x=a.player(i);
        const auto& y=b.player(i);
        if (x.choices != y.choices || x.relics.size() != y.relics.size()) return false;
        for (const auto& info : x.relics.EquippedInfo()) {
          if (!y.relics.HasRelic(info.id)) return false;
        }
        if (x.reward != y.reward || x.deck != y.deck || x.power != y.power) return false;
        if (x.role != y.role || x.ready != y.ready || x.rematch != y.rematch ||
            x.picked != y.picked || x.offers.size() != y.offers.size() ||
            x.hero.strength() != y.hero.strength() || x.hero.dexterity() != y.hero.dexterity() ||
            x.hero.regeneration() != y.hero.regeneration()) return false;
        for (size_t j = 0; j < x.offers.size(); ++j) {
          if (x.offers[j].id != y.offers[j].id) return false;
        }
        if (x.hand!=y.hand || x.draw!=y.draw || x.discard!=y.discard ||
            x.hero.hp()!=y.hero.hp() ||
            x.hero.block()!=y.hero.block() || x.hero.energy()!=y.hero.energy()) return false;
      }
      return true;
    };
    guest.Act('0');
    assert(same());
    host.Act('0');
    host.Act('0');
    host.Act('1');
    host.Act('2');
    assert(a.hp()==66 && a.player(0).hero.energy()==0 && a.player(0).hand[2]==2);
    assert(a.player(0).discard.size() == 2);
    CheckCards(a);
    host.Act('E');
    until(same);
    guest.Act('0');
    assert(b.player(0).hero.block()==10 && b.player(1).hero.block()==13);
    guest.Act('1');
    guest.Act('E');
    until(same);
    assert(a.player(0).hero.hp()==40 && a.player(0).hero.block()==0);
    for (int i = 0; i < 20 && !a.over(); ++i) {
      auto& who=a.turn()==0 ? host : guest;
      const auto& hand = who.match().player(who.seat()).hand;
      for (int id : {3, 1, 4, 2}) {
        for (int i = 0; i < 3; ++i) {
          if (hand[i] == id) who.Act(static_cast<char>('0' + i));
        }
      }
      who.Act('E');
      until(same);
      CheckCards(a);
    }
    assert(a.hp()==0 && b.hp()==0);
    std::cout<<"TCP win round "<<a.round()<<", synchronized"<<std::endl;
    for (int stage = 1; stage <= 4; ++stage) {
      assert(a.camp() && !a.finished());
      host.Act('N');
      assert(!a.player(0).rematch);
      assert(a.looting() && a.player(0).offers.size() == 3);
      if (stage == 2) {
        guest.Act('Y');
        until(same);
        for (int i = 0; i < 4 && guest.online(); ++i) guest.Poll(21.f);
        until([&]{ return host.can_retry() && guest.can_retry(); });
        host.Retry();
        guest.Retry();
        until([&]{ return host.online() && guest.online(); });
        assert(same() && a.looting() && b.player(1).picked == 1);
        std::cout << "PASS resume during independent chest selection" << std::endl;
      }
      host.Act('H');
      assert(!a.player(0).reward);
      for (int i : {0, 1}) {
        const auto& p = a.player(i);
        for (const auto& relic : p.offers) assert(!p.relics.HasRelic(relic.id));
      }
      host.Act('X');
      host.Act('Y');
      guest.Act('X');
      until(same);
      assert(!a.looting() && a.player(0).picked == 0);
      assert(a.player(1).relics.EquippedInfo().size() == stage + 1u);
      assert(a.player(0).relics.HasRelic(Match::Id::kNightWall));
      const int life = a.player(0).hero.hp();
      guest.Act(stage == 1 ? 'B' : 'H');
      guest.Act('P');
      until(same);
      assert(a.camp() && a.player(1).reward == (stage == 1 ? 'B' : 'H'));
      host.Act(stage == 1 ? 'P' : 'H');
      until(same);
      if (stage == 1 || stage == 3) {
        assert(a.routing());
        // 自由选路：由非领路人一方选另一条支路，对方再选会被拒绝。
        (stage == 1 ? guest : host).Act('U');
        until(same);
        assert(!a.routing());
        (stage == 1 ? host : guest).Act('L');
        until(same);
        assert(a.enemy().life == (stage == 1 ? 78 : 122));
      }
      assert(a.stage() == stage && a.round() == 1 && !a.poison());
      assert(a.player(0).hero.hp() >= (stage == 1 ? life : std::min(40, life + 20)));
      assert(a.player(0).power == 2 && a.player(1).deck.size() == 10);
      assert(a.player(1).hand[0] == 6 && a.player(1).hero.block() >= 5);
      assert(a.player(0).discard.empty() && a.player(1).discard.empty());
      for (int i = 0; i < 30 && !a.over(); ++i) {
        auto& who = a.turn() == 0 ? host : guest;
        const auto& hand = who.match().player(who.seat()).hand;
        for (int id : {6, 3, 1, 4, 2}) {
          for (int j = 0; j < 3; ++j) {
            if (hand[j] == id) who.Act(static_cast<char>('0' + j));
          }
        }
        who.Act('E');
        until(same);
        CheckCards(a);
      }
      assert(a.hp() == 0 && b.hp() == 0);
    }
    assert(a.finished() && !a.camp());
    assert(a.player(0).relics.size() == 5 && a.player(1).relics.size() == 5);
    std::cout << "PASS TCP five battles, reward lock, persistent deck and health" << std::endl;
    guest.Act('N');
    until(same);
    assert(a.over() && a.player(1).rematch);
    host.Act('N');
    until(same);
    assert(!a.stage() && !a.player(0).power && a.player(1).deck.size() == 9);
    assert(!a.round() && a.hp() == 86 && !a.player(1).ready);
    host.Act('A');
    guest.Act('A');
    guest.Act('R');
    guest.Act('W');
    host.Act('R');
    until(same);
    assert(a.player(1).role == 'A' && a.player(0).hero.hp() == 35);
    host.Act('0');
    assert(a.poison() == 2);
    host.Act('1');
    assert(a.poison() == 4 && a.intent() == 6);
    host.Act('E');
    until(same);
    guest.Act('E');
    until(same);
    assert(a.hp() == 82 && a.poison() == 3 && a.player(1).hero.hp() == 29);
    assert(a.round() == 2 && a.player(0).relics.size() == 1);
    const auto history = a.history();
    // 此处队友保持连接但不再发包，模拟静默超时。
    for (int i = 0; i < 4 && host.online(); ++i) host.Poll(21.f);
    assert(!host.online() && host.status().find("20 ") != std::string::npos);
    assert(a.history() == history && a.hp() == 82);
    auto reconnect = [&]() {
      until([&]{ return host.can_retry() && guest.can_retry(); });
      host.Retry();
      guest.Retry();
      until([&]{ return host.online() && guest.online(); });
      assert(same());
    };
    reconnect();
    assert(b.history() == history && b.hp() == 82 && b.poison() == 3);
    host.Act('E');
    until(same);
    assert(b.turn() == 1);
    guest.Act('E');
    until(same);
    assert(a.round() == 3);
    std::cout << "PASS resume after replay, poison and next round" << std::endl;
    CheckCards(a);
    std::cout << "PASS TCP rematch, role lock, poison, round reset" << std::endl;
  }
  for(int i=0;i<500 && host.online();++i) {
    host.Poll(.002f);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  assert(!host.online());
  std::cout<<"PASS loss, invalid commands, ready, block, energy, disconnect"<<std::endl;
}
