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

// 每位玩家的九张牌必须始终只出现在一个区域
void CheckCards(const Match& game) {
  for (int seat = 0; seat < 2; ++seat) {
    const auto& p = game.player(seat);
    std::array<int, 5> counts{};
    for (int id : p.hand) if (id) ++counts.at(id);
    for (int id : p.draw) ++counts.at(id);
    for (int id : p.discard) ++counts.at(id);
    const std::array<int, 5> warrior{0, 4, 2, 3, 0};
    const std::array<int, 5> guard{0, 5, 2, 0, 2};
    assert(counts == (seat == 0 ? warrior : guard));
  }
}

void TestShuffle() {
  for (unsigned seed = 0; seed < 128; ++seed) {
    Match a, b;
    a.SetSeed(seed);
    b.SetSeed(seed);
    for (int seat : {0, 1}) {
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

int main() {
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
    guest.Act('R');
    host.Act('R');
    const auto& a = host.match();
    const auto& b = guest.match();
    until([&]{return a.round() && b.round();});
    auto same = [&]{
      if (a.hp()!=b.hp() || a.turn()!=b.turn() || a.round()!=b.round()) return false;
      for (int i=0; i<2; ++i) {
        const auto& x=a.player(i);
        const auto& y=b.player(i);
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
    assert(b.player(0).hero.block()==8 && b.player(1).hero.block()==8);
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
  }
  for(int i=0;i<500 && host.online();++i) {
    host.Poll(.002f);
    std::this_thread::sleep_for(std::chrono::milliseconds(2));
  }
  assert(!host.online());
  std::cout<<"PASS loss, invalid commands, ready, block, energy, disconnect"<<std::endl;
}
