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
#include "combat/relic_manager.h"

namespace sts::coop {

// 双方共享开局种子，按座位顺序抽牌，不依赖帧率或系统时间
class Match {
 public:
  using Id = combat::RelicId;

  class Opponent final : public combat::Combatant {
   public:
    Opponent(const char* name, int life) : Combatant(name, life) {}
    void OnTurnStart() override { TickPoison(); }
  };

  struct Player {
    Player(char role, const char* name, int hp, std::vector<int> cards)
        : role(role), hero(name, hp, 3), deck(std::move(cards)), draw(deck) {
      if (role == 'W') relics.AddRelic(std::make_unique<combat::MoltenBadge>());
      if (role == 'G') relics.AddRelic(std::make_unique<combat::EmberCharm>());
      if (role == 'A') relics.AddRelic(std::make_unique<combat::VenomFang>());
    }

    char role;
    bool rematch = false;
    combat::RelicManager relics;
    std::vector<combat::RelicInfo> offers;
    int picked = -1;
    std::array<int, 3> choices{};
    char reward = 0;
    int power = 0;
    combat::Hero hero;
    std::vector<int> deck;
    std::vector<int> draw;
    std::vector<int> discard{};
    std::array<int, 3> hand{};
    bool ready = false;
  };

  struct Encounter {
    const char* name;
    int life;
    int attack;
  };
  inline static constexpr std::array<Encounter, 5> kRoute{{
      {"守门人", 86, 7}, {"渡口狼群", 90, 6}, {"熔岩甲兽", 96, 7},
      {"精英 · 灰烬骑士", 106, 8}, {"首领 · 烬河龙王", 124, 9}}};

  int stage() const { return stage_; }
  inline static constexpr Encounter kFord{"浅滩潜猎者", 78, 8};
  inline static constexpr Encounter kTower{"精英 · 烽塔守卫", 122, 6};
  bool alternate(int index) const {
    return (index == 1 || index == 3) && detour_[index / 2];
  }
  const Encounter& encounter(int index) const {
    if (index == 1 && detour_[0]) return kFord;
    if (index == 3 && detour_[1]) return kTower;
    return kRoute[index];
  }
  const Encounter& enemy() const { return encounter(stage_); }
  bool looting() const { return camp() && (player(0).picked < 0 || player(1).picked < 0); }
  bool routing() const {
    return camp() && player(0).reward && player(1).reward && (stage_ == 0 || stage_ == 2);
  }
  int leader() const { return stage_ / 2; }
  bool camp() const { return !hp() && stage_ + 1 < static_cast<int>(kRoute.size()); }
  bool finished() const { return over() && !camp(); }
  struct CardSpec {
    const char* name;
    int cost;
    const char* effect;
    int damage;
    int shield;
    int poison;
    bool team;
    int heal;

    combat::CardKind kind() const {
      return damage ? combat::CardKind::kActive : combat::CardKind::kSkill;
    }
  };

  // 每个字段都写全：GCC 不接受类内静态数组对默认成员初始化器的前向引用。
  inline static constexpr std::array<CardSpec, 12> kCards{{
      {"已使用", 0, "", 0, 0, 0, false, 0},
      {"打击", 1, "6伤", 6, 0, 0, false, 0},
      {"防御", 1, "6盾", 0, 6, 0, false, 0},
      {"重击", 2, "14伤", 14, 0, 0, false, 0},
      {"守望", 2, "双方8盾", 0, 8, 0, true, 0},
      {"毒刃", 1, "4伤+1毒", 4, 0, 1, false, 0},
      {"破浪", 1, "12伤+4盾", 12, 4, 0, false, 0},
      {"毒雾", 1, "7伤+3毒", 7, 0, 3, false, 0},
      {"援护", 1, "双方6盾", 0, 6, 0, true, 0},
      {"合击", 2, "18伤+双方3盾", 18, 3, 0, true, 0},
      {"生息", 1, "双方回血4", 0, 0, 0, true, 4},
      {"疾刺", 0, "5伤+1毒", 5, 0, 1, false, 0}}};

  static const char* Reward(const Player& p) {
    if (p.reward == 'H') return "休整";
    if (p.reward == 'P') return "磨砺";
    if (p.reward >= 'B' && p.reward <= 'D') return kCards[p.choices[p.reward - 'B']].name;
    return "选择中";
  }

  Match() = default;
  void SetSeed(unsigned int seed) {
    if (!round_) random_.seed(seed);
  }

  const Player& player(int seat) const { return *players_[seat]; }
  int poison() const { return target_->poison(); }
  int hp() const { return target_->hp(); }
  int turn() const { return turn_; }
  int round() const { return round_; }
  int intent() const {
    int hit = enemy().attack + round_;
    if (stage_ == 1 && !detour_[0] && round_ % 2 == 0) hit += 2;
    if (stage_ == 2 && hp() * 2 <= enemy().life) hit += 2;
    if (stage_ == 3 && !detour_[1] && round_ % 3 == 0) hit += 4;
    if (stage_ == 3 && detour_[1] && hp() * 2 <= enemy().life) hit += 3;
    if (stage_ == 4 && round_ % 2 == 0) hit += 4;
    return hit - (poison() ? 2 : 0);
  }
  bool over() const { return hp() == 0 || players_[0]->hero.hp() == 0 ||
                             players_[1]->hero.hp() == 0; }
  const std::vector<std::string>& history() const { return history_.entries(); }
  const std::string& event() const { return event_; }
  static int Cost(int id) { return kCards.at(id).cost; }

  bool Apply(int seat, char cmd) {
    if (seat < 0 || seat > 1) return false;
    if (camp()) return Choose(seat, cmd);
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
      combat::BattleLog effects;
      p.relics.OnTurnEnd(p.hero, effects);
      AppendEffects(seat, effects);
      if (p.hero.regeneration()) {
        Log(std::string(seat ? "队友" : "房主") + "再生 +" +
            std::to_string(p.hero.TickRegeneration()));
      }
      for (auto& id : p.hand) {
        if (id) p.discard.push_back(id);
        id = 0;
      }
      if (seat == 0) {
        turn_ = 1;
        Log("房主结束行动，轮到队友");
      } else {
        ResolveEnemy();
        if (!hp()) Win();
        else if (!over()) StartRound();
        else Log("队员倒下，远征结束");
      }
      return true;
    }
    if (cmd < '0' || cmd > '2') return false;
    int& id = p.hand[cmd - '0'];
    if (id == 0 || !p.hero.SpendEnergy(Cost(id))) return false;
    const auto& card = kCards[id];
    std::string action = (seat ? "队友 " : "房主 ") + p.hero.name() +
        " · " + card.name + "  -" + std::to_string(card.cost) + "费";
    if (card.damage) {
      const int actual = target_->TakeDamage(card.damage + p.power + p.hero.strength()).hp_lost;
      action += "  实伤 " + std::to_string(actual);
    }
    if (card.poison && hp()) {
      target_->AddPoison(card.poison);
      action += "  中毒 +" + std::to_string(card.poison);
    }
    for (int i : {0, 1}) {
      if (!card.team && i != seat) continue;
      auto& hero = players_[i]->hero;
      if (card.shield || card.heal) action += i ? "  队友" : "  房主";
      if (card.shield) {
        const int before = hero.block();
        hero.GainBlock(card.shield);
        action += "盾+" + std::to_string(hero.block() - before);
      }
      if (card.heal) action += "回血+" + std::to_string(hero.Heal(card.heal));
    }
    Log(action);
    combat::BattleLog effects;
    p.relics.OnCardPlayed({card.kind(), card.poison && hp() ? target_.get() : nullptr},
                          p.hero, effects);
    AppendEffects(seat, effects);
    p.discard.push_back(id);
    id = 0;
    if (!hp()) Win();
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

  // 按座位生成候选，实际点击次序不参与随机抽取。
  void Win() {
    turn_ = -1;
    Log(std::string(enemy().name) + (camp() ? " 已击败 · 获得双人宝箱" : " 已击败 · 通关"));
    for (int seat : {0, 1}) {
      auto& p = *players_[seat];
      combat::BattleLog effects;
      p.relics.OnBattleWon(p.hero, effects);
      AppendEffects(seat, effects);
      if (!camp()) continue;
      for (const auto& info : combat::DropPool()) {
        if (p.relics.HasRelic(info.id)) continue;
        switch (info.id) {
          case Id::kDawnCell: case Id::kTideClock: case Id::kSunCore:
          case Id::kIronSeal: case Id::kRedQuill: case Id::kShell:
          case Id::kSilk: case Id::kNightWall: case Id::kDew: case Id::kRoot:
            p.offers.push_back(info);
            break;
          default: break;
        }
      }
      std::shuffle(p.offers.begin(), p.offers.end(), random_);
      if (!stage_) {
        auto wall = std::find_if(p.offers.begin(), p.offers.end(),
            [](const auto& item) { return item.id == Id::kNightWall; });
        if (wall != p.offers.end()) std::iter_swap(p.offers.begin(), wall);
      }
      p.offers.resize(3);
      // 每组提供一种进攻、防护和施毒手段。首战固定，之后各自抽取。
      p.choices = {6, 8, 7};
      if (stage_) {
        if (random_() % 2) p.choices[0] = 9;
        if (random_() % 2) p.choices[1] = 10;
        if (random_() % 2) p.choices[2] = 11;
      }
    }
  }

  bool Choose(int seat, char cmd) {
    auto& p = *players_[seat];
    if (looting()) {
      if (p.picked >= 0 || cmd < 'X' || cmd > 'Z') return false;
      p.picked = cmd - 'X';
      if (!looting()) {
        for (int i : {0, 1}) {
          auto& ally = *players_[i];
          const auto& info = ally.offers[ally.picked];
          ally.relics.AddRelic(combat::MakeDropRelic(info.id));
          Log(std::string(i ? "队友" : "房主") + "装备 " + info.name);
        }
      }
      return true;
    }
    if (routing()) {
      if (seat != leader() || (cmd != 'L' && cmd != 'U')) return false;
      detour_[leader()] = cmd == 'U';
      Advance();
      return true;
    }
    if (p.reward || !cmd || std::string("HPBCD").find(cmd) == std::string::npos) return false;
    p.reward = cmd;
    if (player(1 - seat).reward && !routing()) Advance();
    return true;
  }

  // 章节保留生命和牌组，战斗只使用牌组的副本。
  void Advance() {
    ++stage_;
    target_ = std::make_unique<Opponent>(enemy().name, enemy().life);
    round_ = 0;
    last_.clear();

    for (auto& p : players_) {
      Log(std::string(p == players_[0] ? "房主" : "队友") + "选择 " + Reward(*p));
      if (p->reward == 'H') p->hero.Heal(20);
      if (p->reward == 'P') p->power += 2;
      if (p->reward >= 'B' && p->reward <= 'D') p->deck.push_back(p->choices[p->reward - 'B']);
      p->offers.clear();
      p->choices.fill(0);
      p->picked = -1;
      p->reward = 0;
      p->hand.fill(0);
      p->discard.clear();
      p->draw = p->deck;
      std::shuffle(p->draw.begin(), p->draw.end() - 3, random_);
    }
    Log(std::string("遭遇 ") + enemy().name);
    StartRound();
  }

  void Log(const std::string& message) {
    history_.Add(message);
    event_ = last_.empty() ? message : last_ + "\n" + message;
    last_ = message;
  }

  void AppendEffects(int seat, const combat::BattleLog& effects) {
    for (const auto& entry : effects.entries()) {
      Log(std::string(seat ? "队友 " : "房主 ") + entry);
    }
  }

  void ResolveEnemy() {
    const int damage = intent();
    if (poison()) {
      const int before = hp();
      target_->OnTurnStart();
      Log(std::string(enemy().name) + "中毒 -" + std::to_string(before - hp()) +
          "生命，本次攻击 -2，余 " + std::to_string(poison()) + " 层");
      if (!hp()) return;
    }
    std::string result = std::string(enemy().name) + "攻击";
    for (int i : {0, 1}) {
      auto& hero = players_[i]->hero;
      const int before = hero.hp();
      const auto hit = hero.TakeDamage(damage);
      result += i ? "    队友" : "    房主";
      result += "格挡 " + std::to_string(hit.blocked) + "，损失 " + std::to_string(before - hero.hp()) + " 生命";
    }
    Log(result);
  }

  void StartRound() {
    ++round_;
    turn_ = 0;
    Log("第 " + std::to_string(stage_ + 1) + " 战 · 第 " +
        std::to_string(round_) + " 回合");
    for (int i : {0, 1}) {
      auto& p = *players_[i];
      if (round_ == 1) p.hero.ClearStatuses();
      p.hero.OnTurnStart();
      combat::BattleLog effects;
      if (round_ == 1) p.relics.OnBattleStart(p.hero, effects);
      p.relics.OnTurnStart(p.hero, effects);
      AppendEffects(i, effects);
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
  combat::BattleLog history_;
  std::string last_;
  std::mt19937 random_{0};
  std::array<bool, 2> detour_{};
  int stage_ = 0;
  std::unique_ptr<Opponent> target_ =
      std::make_unique<Opponent>(kRoute[0].name, kRoute[0].life);
  int round_ = 0;
  int turn_ = -1;
  std::string event_ = "双方准备后，房主先行动";
};

}  // namespace sts::coop
