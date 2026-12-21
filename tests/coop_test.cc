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
    std::array<int, 7> counts{};
    for (int id : p.hand) if (id) ++counts.at(id);
    for (int id : p.draw) ++counts.at(id);
    for (int id : p.discard) ++counts.at(id);
    std::array<int, 7> expected{};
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
    guest.Act('R');
    host.Act('R');
    const auto& a = host.match();
    const auto& b = guest.match();
    until([&]{return a.round() && b.round();});
    auto same = [&]{
      if (a.stage() != b.stage()) return false;
      if (a.poison() != b.poison() || a.event() != b.event()) return false;
      if (a.hp()!=b.hp() || a.turn()!=b.turn() || a.round()!=b.round()) return false;
      for (int i=0; i<2; ++i) {
        const auto& x=a.player(i);
        const auto& y=b.player(i);
        if (x.reward != y.reward || x.deck != y.deck || x.power != y.power) return false;
        if (x.role != y.role || x.ready != y.ready || x.rematch != y.rematch ||
            x.triggered != y.triggered) return false;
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
      const int life = a.player(0).hero.hp();
      guest.Act(stage == 1 ? 'B' : 'H');
      guest.Act('P');
      until(same);
      assert(a.camp() && a.player(1).reward == (stage == 1 ? 'B' : 'H'));
      host.Act(stage == 1 ? 'P' : 'H');
      until(same);
      assert(a.stage() == stage && a.round() == 1 && !a.poison());
      assert(a.player(0).hero.hp() == (stage == 1 ? life : std::min(40, life + 20)));
      assert(a.player(0).power == 2 && a.player(1).deck.size() == 10);
      assert(a.player(1).hand[0] == 6 && a.player(1).hero.block() == 5);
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
    assert(a.player(1).role == 'A' && a.player(0).hero.hp() == 36);
    host.Act('0');
    assert(a.poison() == 2);
    host.Act('1');
    assert(a.poison() == 3 && a.intent() == 6);
    host.Act('E');
    until(same);
    guest.Act('E');
    until(same);
    assert(a.hp() == 76 && a.poison() == 2 && a.player(1).hero.hp() == 30);
    assert(!a.player(0).triggered && a.round() == 2);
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
