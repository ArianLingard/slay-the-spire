// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.
#pragma once

#include <algorithm>
#include <array>
#include <memory>
#include <random>
#include <utility>
#include <vector>
#include <string>
#include "combat/hero.h"

namespace sts::coop {

// 双方共享开局种子，按座位顺序抽牌，不依赖帧率或系统时间
class Match {
 public:
  struct Player {
    Player(char role, const char* name, int hp, std::vector<int> cards)
        : role(role), hero(name, hp, 3), draw(std::move(cards)) {}

    char role;
    bool rematch = false;
    bool triggered = false;
    combat::Hero hero;
    std::vector<int> draw;
    std::vector<int> discard{};
    std::array<int, 3> hand{};
    bool ready = false;
  };

  Match() = default;
  void SetSeed(unsigned int seed) {
    if (!round_) random_.seed(seed);
  }

  const Player& player(int seat) const { return *players_[seat]; }
  int poison() const { return poison_; }
  int hp() const { return hp_; }
  int turn() const { return turn_; }
  int round() const { return round_; }
  int intent() const { return 7 + round_ - (poison_ ? 2 : 0); }
  bool over() const { return hp_ == 0 || players_[0]->hero.hp() == 0 ||
                             players_[1]->hero.hp() == 0; }
  const std::string& event() const { return event_; }
  static int Cost(int id) { return id == 3 || id == 4 ? 2 : 1; }
  static const char* Card(int id) {
    switch (id) {
      case 1: return "打击  1费  6伤";
      case 2: return "防御  1费  6盾";
      case 3: return "重击  2费  14伤";
      case 4: return "守望  2费  双方+8盾";
      case 5: return "毒刃  1费  4伤+1毒";
      default: return "已使用";
    }
  }

  bool Apply(int seat, char cmd) {
    if (seat < 0 || seat > 1) return false;
    if (over()) {
      if (cmd != 'N' || player(seat).rematch) return false;
      players_[seat]->rematch = true;
      if (player(1 - seat).rematch) {
        const auto seed = random_();
        *this = Match();
        SetSeed(seed);
      }
      return true;
    }
    if (!round_) {
      if (player(seat).ready) return false;
      if (cmd == 'W' || cmd == 'G' || cmd == 'A') {
        players_[seat] = MakePlayer(cmd);
        return true;
      }
      if (cmd != 'R') return false;
      players_[seat]->ready = true;
      if (player(1 - seat).ready) {
        // 等双方锁定角色，再按座位洗牌，避免网络到达顺序影响随机数。
        for (auto& p : players_) {
          std::shuffle(p->draw.begin(), p->draw.end() - 3, random_);
        }
        StartRound();
      }
      return true;
    }
    auto& p = *players_[seat];
    if (turn_ != seat) return false;
    if (cmd == 'E') {
      for (auto& id : p.hand) {
        if (id) p.discard.push_back(id);
        id = 0;
      }
      if (seat == 0) {
        turn_ = 1;
        Log("房主结束行动，轮到队友");
      } else {
        ResolveEnemy();
        if (!over()) StartRound();
      }
      return true;
    }
    if (cmd < '0' || cmd > '2') return false;
    int& id = p.hand[cmd - '0'];
    if (id == 0 || !p.hero.SpendEnergy(Cost(id))) return false;
    std::string action = (seat ? "队友 " : "房主 ") + p.hero.name() + " · " + Card(id);
    if (id == 2) {
      p.hero.GainBlock(6);
    } else if (id == 4) {
      for (auto& ally : players_) ally->hero.GainBlock(8);
    } else {
      if (p.role == 'W' && !p.triggered) {
        p.hero.GainBlock(2);
        p.triggered = true;
        action += "  ·  熔火徽章 +2盾";
      }
      if (id == 5) {
        poison_ += p.triggered ? 1 : 2;
        if (!p.triggered) action += "  ·  淬毒獠牙 +1毒";
        p.triggered = true;
      }
      const int damage = id == 3 ? 14 : (id == 5 ? 4 : 6);
      hp_ = hp_ > damage ? hp_ - damage : 0;
    }
    Log(action);
    p.discard.push_back(id);
    id = 0;
    return true;
  }

 private:
  static std::unique_ptr<Player> MakePlayer(char role) {
    using Deck = std::vector<int>;
    if (role == 'A') {
      return std::make_unique<Player>('A', "刺客", 36, Deck{5, 1, 2, 5, 1, 2, 2, 5, 5});
    }
    if (role == 'G') {
      return std::make_unique<Player>('G', "护卫", 45, Deck{1, 1, 1, 1, 2, 4, 2, 1, 4});
    }
    return std::make_unique<Player>('W', "战士", 40, Deck{1, 1, 1, 2, 3, 3, 2, 1, 3});
  }

  void Log(const std::string& message) {
    event_ = last_.empty() ? message : last_ + "\n" + message;
    last_ = message;
  }

  void ResolveEnemy() {
    const int damage = intent();
    if (poison_) {
      hp_ = std::max(0, hp_ - 2);
      --poison_;
      Log("守门人中毒 -2生命，本次攻击 -2");
      if (!hp_) return;
    }
    std::string result = "守门人攻击";
    for (int i : {0, 1}) {
      auto& hero = players_[i]->hero;
      const int before = hero.hp();
      hero.TakeDamage(damage);
      result += i ? "    队友" : "    房主";
      result += "损失 " + std::to_string(before - hero.hp()) + " 生命";
    }
    Log(result);
  }

  void StartRound() {
    ++round_;
    turn_ = 0;
    for (auto& slot : players_) {
      auto& p = *slot;
      p.triggered = false;
      p.hero.OnTurnStart();
      if (round_ == 1 && p.role == 'G') {
        p.hero.GainBlock(5);
        Log("护卫 · 余烬护符 +5盾");
      }
      for (auto& id : p.hand) {
        if (p.draw.empty()) {
          p.draw.swap(p.discard);
          std::shuffle(p.draw.begin(), p.draw.end(), random_);
        }
        if (p.draw.empty()) break;
        id = p.draw.back();
        p.draw.pop_back();
      }
    }
  }

  std::array<std::unique_ptr<Player>, 2> players_{MakePlayer('W'), MakePlayer('G')};
  int poison_ = 0;
  std::string last_;
  std::mt19937 random_{0};
  int hp_ = 86;
  int round_ = 0;
  int turn_ = -1;
  std::string event_ = "双方准备后，房主先行动";
};

}  // namespace sts::coop
