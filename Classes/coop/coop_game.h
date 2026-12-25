// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COOP_COOP_GAME_H_
#define STS_COOP_COOP_GAME_H_

#include <array>
#include <cstdint>
#include <optional>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "combat/battle.h"
#include "combat/relic.h"
#include "run/run.h"
#include "sandbox/map_def.h"

namespace sts::coop { class ViewCodec; }

namespace sts::coop {

enum class GamePhase {
  kLobby,      // 双方各选一名单机预设英雄并准备
  kMapSelect,  // 双方准备完毕，房主到沙盒地图里选择本次远征的地图
  kMap,        // 在选定的地图上选下一关
  kBattle,   // 双英雄的 combat::Battle
  kRewards,  // 战后每人从 3 张单机奖励牌里选 1 张（或跳过）
  kVictory,  // 通关
  kDefeat,   // 任一英雄倒下
};

// 联机的一局：两个英雄，规则、地图、卡牌、敌人、遗物、奖励全部调用单机
// 的代码（run::* 与 combat::Battle 的双英雄模式），不再有联机专用规则。
// 仅房主执行规则，队友的 Game 只承载房主下发的展示状态。
class Game {
  friend class sts::coop::ViewCodec;

 public:
  struct Member {
    run::HeroTemplate hero_template;
    int hero_slot = -1;
    std::unique_ptr<combat::Hero> hero;
    std::unique_ptr<combat::Deck> deck;
    combat::RelicManager relics;
    std::vector<combat::RelicId> drops;
    std::vector<run::RewardCard> rewards;
    int reward_pick = -1;  // -1 未选，-2 跳过，0..2 已选
    bool ready = false;
    bool rematch = false;

    bool chosen() const { return hero != nullptr; }
  };

  Game();
  Game(const Game&) = delete;
  Game& operator=(const Game&) = delete;
  Game(Game&&) = default;
  Game& operator=(Game&&) = default;

  void SetSeed(unsigned int seed);
  // 新的一局（再战）：清空进度和角色，准备后重新选择地图。
  void Reset();
  // 在 kMapSelect 阶段选定沙盒地图（由房主选择后同步给双方）。
  bool SelectMap(const sandbox::MapDef& map);

  // 处理座位 `seat` 发出的一条指令。返回 false 表示指令不合法。
  bool Apply(int seat, char cmd);

  bool finished() const {
    return phase_ == GamePhase::kVictory || phase_ == GamePhase::kDefeat;
  }
  bool won() const { return phase_ == GamePhase::kVictory; }
  GamePhase phase() const { return phase_; }
  // 当前可以行动的座位，没有时为 -1。
  int turn_seat() const;
  // 拒绝 `seat` 的指令时给玩家看的原因。
  std::string Refusal(int seat) const;

  const sandbox::MapDef& map() const { return map_; }
  const std::vector<int>& available_levels() const { return available_; }
  const std::vector<int>& cleared_levels() const { return cleared_; }
  int current_level() const { return current_level_; }
  const combat::Battle* battle() const { return battle_.get(); }
  combat::Battle* battle() { return battle_.get(); }
  const Member& member(int seat) const { return *members_[seat]; }
  Member& member(int seat) { return *members_[seat]; }
  int gold() const { return gold_; }
  // 最近一次战斗/宝箱给每个座位的结果，供结算界面显示。
  int gold_earned() const { return gold_earned_; }
  const std::vector<std::optional<combat::RelicInfo>>& relic_rewards() const {
    return relic_rewards_;
  }
  const std::vector<std::string>& history() const { return history_.entries(); }
  const std::string& event() const { return event_; }

  // 手牌指令：128 + 手牌槽 × 4 + 目标序号（攻击牌为敌人序号，
  // 辅助牌为英雄座位 0/1，可以指向队友），取值为 128..167；
  // 重抽指令为 168 + 手牌槽。
  static constexpr int kPlayBase = 128;
  static constexpr int kRedrawBase = 168;
  static char PlayCommand(int hand_index, int target_index) {
    return static_cast<char>(kPlayBase + hand_index * 4 + target_index);
  }
  static char RedrawCommand(int hand_index) {
    return static_cast<char>(kRedrawBase + hand_index);
  }
  // 地图阶段选择 available_levels() 的第 index 项（0..25）。
  static constexpr int kMaxLevelChoices = 26;
  static char LevelCommand(int index) {
    return static_cast<char>('a' + index);
  }

 private:
  void BeginRun();
  void PickLevel(std::size_t index);
  void EnterBattle(int level);
  void ResolveChest(int level);
  void SettleVictory();
  void CompleteLevel(int level);
  void Log(const std::string& message);
  void AppendBattleLog();
  void BuildMember(Member* member, int seat, int hero_slot);

  std::array<std::unique_ptr<Member>, 2> members_;
  sandbox::MapDef map_;
  std::unique_ptr<combat::Battle> battle_;
  combat::BattleLog history_;
  std::string event_;
  std::mt19937 rng_{0};
  std::uint32_t current_seed_ = 0;
  GamePhase phase_ = GamePhase::kLobby;
  std::vector<int> available_;
  std::vector<int> cleared_;
  int current_level_ = -1;
  int active_ = -1;
  int gold_ = 0;
  int gold_earned_ = 0;
  std::size_t battle_logged_ = 0;
  std::vector<std::optional<combat::RelicInfo>> relic_rewards_{
      std::nullopt, std::nullopt};
};

}  // namespace sts::coop

#endif  // STS_COOP_COOP_GAME_H_
