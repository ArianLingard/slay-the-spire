// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.
#pragma once

#include <algorithm>
#include <array>
#include <random>
#include <vector>
#include <string>
#include "combat/hero.h"

namespace sts::coop {

// 双方共享开局种子，按座位顺序抽牌，不依赖帧率或系统时间
class Match {
 public:
  struct Player {
    combat::Hero hero;
    std::vector<int> draw;
    std::vector<int> discard{};
    std::array<int, 3> hand{};
    bool ready = false;
  };

  void SetSeed(unsigned int seed) {
    if (round_ != 0) return;
    random_.seed(seed);
    for (auto& p : players_) {
      // 末尾三张为固定起手牌，其余牌随机排列
      std::shuffle(p.draw.begin(), p.draw.end() - 3, random_);
    }
  }

  const Player& player(int seat) const { return players_[seat]; }
  int hp() const { return hp_; }
  int turn() const { return turn_; }
  int round() const { return round_; }
  int intent() const { return 7 + round_; }
  bool over() const { return hp_ == 0 || players_[0].hero.hp() == 0 ||
                             players_[1].hero.hp() == 0; }
  const std::string& event() const { return event_; }
  static int Cost(int id) { return id >= 3 ? 2 : 1; }
  static const char* Card(int id) {
    switch (id) {
      case 1: return "打击  1费  6伤";
      case 2: return "防御  1费  6盾";
      case 3: return "重击  2费  14伤";
      case 4: return "守望  2费  双方+8盾";
      default: return "已使用";
    }
  }

  bool Apply(int seat, char cmd) {
    if (seat < 0 || seat > 1 || over()) return false;
    auto& p = players_[seat];
    if (cmd == 'R') {
      if (p.ready) return false;
      p.ready = true;
      if (players_[0].ready && players_[1].ready) StartRound();
      return true;
    }
    if (turn_ != seat) return false;
    if (cmd == 'E') {
      for (auto& id : p.hand) {
        if (id) p.discard.push_back(id);
        id = 0;
      }
      if (seat == 0) {
        turn_ = 1;
        event_ = "战士结束行动，轮到护卫";
      } else {
        event_ = "守门人攻击";
        for (auto& target : players_) {
          auto& hero = target.hero;
          const int before = hero.hp();
          hero.TakeDamage(intent());
          event_ += "    " + hero.name() + "损失 " +
                    std::to_string(before - hero.hp()) + " 生命";
        }
        if (!over()) StartRound();
      }
      return true;
    }
    if (cmd < '0' || cmd > '2') return false;
    int& id = p.hand[cmd - '0'];
    if (id == 0 || !p.hero.SpendEnergy(Cost(id))) return false;
    event_ = p.hero.name() + " · " + Card(id);
    if (id == 2) {
      p.hero.GainBlock(6);
    } else if (id == 4) {
      for (auto& ally : players_) ally.hero.GainBlock(8);
    } else {
      const int damage = id == 3 ? 14 : 6;
      hp_ = hp_ > damage ? hp_ - damage : 0;
    }
    p.discard.push_back(id);
    id = 0;
    return true;
  }

 private:
  void StartRound() {
    ++round_;
    turn_ = 0;
    for (auto& p : players_) {
      p.hero.OnTurnStart();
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

  Player players_[2] = {
      {combat::Hero("战士", 40, 3), {1, 1, 1, 2, 3, 3, 2, 1, 3}},
      {combat::Hero("护卫", 45, 3), {1, 1, 1, 1, 2, 4, 2, 1, 4}}};
  std::mt19937 random_{0};
  int hp_ = 86;
  int round_ = 0;
  int turn_ = -1;
  std::string event_ = "双方准备后，战士先行动";
};

}  // namespace sts::coop
