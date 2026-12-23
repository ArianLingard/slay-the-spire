// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "coop/coop_game.h"

#include <utility>

#include "sandbox/map_library.h"

namespace sts::coop {

namespace {

constexpr int kHeroChoices = 5;

bool IsBattleNode(const sandbox::NodeDef& node) {
  return sandbox::IsBattleType(node.type);
}

// 未选地图前的占位：沙盒默认地图（房主选定后会被替换）。
sandbox::MapDef DefaultMap() {
  return sandbox::MapLibrary::CreateDefault().maps().front();
}

}  // namespace

Game::Game() : map_(DefaultMap()) { Reset(); }

void Game::Reset() {
  phase_ = GamePhase::kLobby;
  for (auto& member : members_) {
    member = std::make_unique<Member>();
  }
  battle_.reset();
  history_ = combat::BattleLog();
  event_ = "双方各选一名英雄，准备后房主先行动";
  rng_ = std::mt19937(0);
  current_seed_ = 0;
  available_.clear();
  cleared_.clear();
  current_level_ = -1;
  active_ = -1;
  gold_ = 0;
  gold_earned_ = 0;
  relic_rewards_ = {std::nullopt, std::nullopt};
  battle_logged_ = 0;
}

void Game::SetSeed(unsigned int seed) {
  rng_.seed(seed);
  current_seed_ = seed;
}

void Game::BuildMember(Member* member, int seat, int hero_slot) {
  // 选人顺序由网络决定，洗牌不能共用 rng_，否则双方牌堆会不一致。
  std::mt19937 deck_rng(current_seed_ + 2654435761u * (seat + 1) +
                        static_cast<unsigned>(hero_slot) * 7919u);
  member->hero_template = run::HeroForSlot(hero_slot);
  member->hero_slot = hero_slot;
  member->hero = std::make_unique<combat::Hero>(
      member->hero_template.name, member->hero_template.max_hp,
      member->hero_template.base_energy);
  member->deck = std::make_unique<combat::Deck>(
      run::MakeStarterCards(member->hero_template), deck_rng());
  member->relics = combat::RelicManager();
  if (std::unique_ptr<combat::Relic> starter =
          run::MakeStarterRelic(hero_slot)) {
    member->relics.AddRelic(std::move(starter));
  }
  member->drops.clear();
  member->rewards.clear();
  member->reward_pick = -1;
  member->ready = false;
}

void Game::Log(const std::string& message) {
  history_.Add(message);
  event_ = message;
}

void Game::AppendBattleLog() {
  if (!battle_) return;
  const auto& entries = battle_->log().entries();
  while (battle_logged_ < entries.size()) {
    history_.Add(entries[battle_logged_++]);
  }
}

int Game::turn_seat() const {
  if (phase_ != GamePhase::kBattle || !battle_) return -1;
  if (battle_->phase() != combat::BattlePhase::kPlayerTurn) return -1;
  return battle_->active_seat();
}

std::string Game::Refusal(int seat) const {
  if (phase_ == GamePhase::kLobby) {
    if (member(seat).ready) return "角色已锁定";
    return member(seat).chosen() ? "请点击准备" : "请先选择英雄";
  }
  if (phase_ == GamePhase::kMapSelect) {
    return seat == 0 ? "请到沙盒选择地图" : "请等待房主选择地图";
  }
  if (phase_ == GamePhase::kBattle && battle_) {
    if (battle_->awaiting_redraw(seat)) return "请先选择一张手牌重抽";
    if (battle_->active_seat() != seat) return "请等待对方结束行动";
    return "请检查目标、剩余能量和手牌";
  }
  if (phase_ == GamePhase::kRewards) return "请选择奖励牌或跳过";
  return "当前不能执行该操作";
}

bool Game::Apply(int seat, char cmd) {
  if (seat < 0 || seat > 1) return false;
  Member& me = *members_[seat];
  switch (phase_) {
    case GamePhase::kLobby: {
      if (cmd >= '1' && cmd <= '0' + kHeroChoices) {
        if (me.ready) return false;
        const int slot = cmd - '1';
        BuildMember(&me, seat, slot);
        Log(std::string(seat ? "队友" : "房主") + " 选择了 " +
            me.hero_template.name);
        return true;
      }
      if (cmd != 'R') return false;
      if (!me.chosen() || me.ready) return false;
      me.ready = true;
      Log(std::string(seat ? "队友" : "房主") + " 已准备：" +
          me.hero_template.name);
      if (member(0).ready && member(1).ready) BeginRun();
      return true;
    }
    case GamePhase::kMapSelect:
      return false;
    case GamePhase::kMap: {
      // 'a'..'z' 表示 available_levels() 的第 0..25 项。
      const int index = cmd - 'a';
      if (index < 0 || index >= kMaxLevelChoices ||
          static_cast<std::size_t>(index) >= available_.size()) {
        return false;
      }
      PickLevel(static_cast<std::size_t>(index));
      return true;
    }
    case GamePhase::kBattle: {
      if (!battle_) return false;
      if (battle_->phase() != combat::BattlePhase::kPlayerTurn) return false;
      if (battle_->active_seat() != seat) return false;
      // 手牌与重抽指令的字节值超过 127，按无符号比较。
      const int ucmd = static_cast<unsigned char>(cmd);
      if (battle_->awaiting_redraw(seat)) {
        if (ucmd < kRedrawBase || ucmd > kRedrawBase + 9) return false;
        if (!battle_->ChooseRedraw(seat, static_cast<std::size_t>(
                                               ucmd - kRedrawBase))) {
          return false;
        }
      } else if (cmd == 'E') {
        battle_->EndPlayerTurn(seat);
      } else if (ucmd >= kPlayBase && ucmd < kRedrawBase) {
        const int code = ucmd - kPlayBase;
        const int hand_index = code / 4;
        const int target_index = code % 4;
        const combat::Card* card = battle_->deck(seat).CardAt(hand_index);
        if (card == nullptr) return false;
        // 目标序号在攻击牌里是敌人序号，在辅助牌里是英雄座位（自己或队友）。
        combat::Target target = card->target() == combat::TargetSide::kHero
                                    ? combat::Target::OnHero(target_index)
                                    : combat::Target::OnEnemy(target_index);
        const combat::PlayResult result =
            battle_->TryPlayCard(seat, hand_index, target);
        if (result == combat::PlayResult::kBattleEnded) return false;
        static const combat::PlayResult kRefused[] = {
            combat::PlayResult::kNotPlayerTurn,
            combat::PlayResult::kInvalidHandIndex,
            combat::PlayResult::kInvalidTarget,
            combat::PlayResult::kNotEnoughEnergy,
            combat::PlayResult::kAttackLocked,
            combat::PlayResult::kRequirementUnmet};
        for (combat::PlayResult refused : kRefused) {
          if (result == refused) return false;
        }
      } else {
        return false;
      }
      AppendBattleLog();
      if (battle_->IsOver()) {
        if (battle_->phase() == combat::BattlePhase::kVictory) {
          SettleVictory();
        } else {
          phase_ = GamePhase::kDefeat;
          active_ = -1;
          Log("远征失败，任一英雄倒下即失败");
        }
      } else {
        active_ = battle_->active_seat();
      }
      return true;
    }
    case GamePhase::kRewards: {
      if (me.reward_pick != -1) return false;
      if (cmd == 'K') {
        me.reward_pick = -2;
      } else if (cmd >= 'X' && cmd <= 'Z') {
        const int index = cmd - 'X';
        if (index >= static_cast<int>(me.rewards.size())) return false;
        me.reward_pick = index;
        const auto* entry =
            gallery::CardCatalog::Default().Find(me.rewards[index].card_id);
        if (entry != nullptr) {
          me.deck->AddCard(combat::MakeCard(gallery::ToCardSpec(*entry)));
          Log(std::string(seat ? "队友" : "房主") + " 选择了奖励牌「" +
              entry->name + "」");
        }
      } else {
        return false;
      }
      if (cmd == 'K') {
        Log(std::string(seat ? "队友" : "房主") + " 跳过了奖励牌");
      }
      if (member(0).reward_pick != -1 && member(1).reward_pick != -1) {
        CompleteLevel(current_level_);
      }
      return true;
    }
    case GamePhase::kVictory:
    case GamePhase::kDefeat: {
      if (cmd != 'N' || me.rematch) return false;
      me.rematch = true;
      if (member(1 - seat).rematch) {
        const unsigned int seed = rng_();
        Reset();
        SetSeed(seed);
      }
      return true;
    }
  }
  return false;
}

void Game::BeginRun() {
  available_.clear();
  cleared_.clear();
  current_level_ = -1;
  gold_ = 0;
  active_ = -1;
  Log("双方准备完毕，请房主到沙盒选择地图");
  phase_ = GamePhase::kMapSelect;
}

bool Game::SelectMap(const sandbox::MapDef& map) {
  if (phase_ != GamePhase::kMapSelect) return false;
  if (!map.PlayProblem().empty()) return false;
  map_ = map;
  cleared_.clear();
  current_level_ = -1;
  active_ = -1;
  battle_.reset();
  available_ = map_.FirstLayer();
  Log("选择地图：" + map_.name());
  if (available_.empty()) {
    phase_ = GamePhase::kVictory;
    Log("通关！");
  } else {
    phase_ = GamePhase::kMap;
  }
  return true;
}

void Game::PickLevel(std::size_t index) {
  const int level = available_[index];
  const sandbox::NodeDef* node = map_.Find(level);
  if (node == nullptr) return;
  Log("选择关卡：" + node->title);
  if (IsBattleNode(*node)) {
    EnterBattle(level);
  } else if (node->type == sandbox::LevelType::kChest) {
    ResolveChest(level);
  } else {
    Log(node->title + " 直接通过");
    CompleteLevel(level);
  }
}

void Game::EnterBattle(int level) {
  const sandbox::NodeDef* node = map_.Find(level);
  std::vector<std::unique_ptr<combat::Enemy>> enemies =
      run::BuildEnemies(*node, rng_);
  if (enemies.empty()) {
    Log("这个关卡没有可出场的敌人，直接通过");
    CompleteLevel(level);
    return;
  }
  std::vector<combat::BattleHero> party;
  for (auto& member : members_) {
    party.push_back(combat::BattleHero{member->hero.get(),
                                       member->deck.get(),
                                       &member->relics});
  }
  battle_ = std::make_unique<combat::Battle>(std::move(party),
                                             std::move(enemies));
  battle_->Start();
  current_level_ = level;
  active_ = battle_->active_seat();
  phase_ = GamePhase::kBattle;
  battle_logged_ = 0;
  AppendBattleLog();
}

void Game::ResolveChest(int level) {
  const sandbox::NodeDef* node = map_.Find(level);
  const sandbox::ChestTemplate type = node->chest;
  const int coins = run::RollChestGold(type, rng_);
  gold_ += coins;
  gold_earned_ = coins;
  relic_rewards_ = {std::nullopt, std::nullopt};
  Log("打开" + node->title + "，获得 " + std::to_string(coins) + " 金币");
  if (run::ChestYieldsRelic(type, rng_)) {
    for (int i = 0; i < 2; ++i) {
      Member& m = *members_[i];
      const std::optional<combat::RelicInfo> relic = run::AwardRelic(
          m.relics, &m.drops, m.hero_slot,
          type == sandbox::ChestTemplate::kGolden, rng_);
      relic_rewards_[i] = relic;
      if (relic) {
        Log(std::string(i ? "队友" : "房主") + " 获得遗物「" + relic->name +
            "」");
      }
    }
  }
  CompleteLevel(level);
}

void Game::SettleVictory() {
  const sandbox::NodeDef* node = map_.Find(current_level_);
  active_ = -1;
  if (node == nullptr) {
    phase_ = GamePhase::kVictory;
    return;
  }
  int earned = run::GoldForNode(*node);
  for (auto& member : members_) {
    if (member->relics.HasRelic(combat::RelicId::kPurse)) earned += 2;
  }
  gold_ += earned;
  gold_earned_ = earned;
  Log("战斗胜利，获得 " + std::to_string(earned) + " 金币");
  const bool multi_exit = node->next.size() > 1;
  const bool high_tier = node->type == sandbox::LevelType::kBossBattle;
  const bool drops_relic =
      node->type == sandbox::LevelType::kEliteBattle ||
      node->type == sandbox::LevelType::kBossBattle;
  relic_rewards_ = {std::nullopt, std::nullopt};
  for (int i = 0; i < 2; ++i) {
    Member& m = *members_[i];
    if (multi_exit && m.relics.HasRelic(combat::RelicId::kCompass)) {
      const int healed = m.hero->Heal(3);
      Log(std::string(i ? "队友" : "房主") + " 的岔路罗盘恢复 " +
          std::to_string(healed) + " 点生命");
    }
    if (drops_relic) {
      relic_rewards_[i] =
          run::AwardRelic(m.relics, &m.drops, m.hero_slot, high_tier, rng_);
      if (relic_rewards_[i]) {
        Log(std::string(i ? "队友" : "房主") + " 获得遗物「" +
            relic_rewards_[i]->name + "」");
      }
    }
    m.rewards = run::RollRewardCards(m.hero_slot, m.relics,
                                     m.deck->AllCardNames(), rng_);
    m.reward_pick = -1;
    m.hero->ClearBlock();
    m.hero->ClearStatuses();
    m.hero->RefillEnergy();
  }
  if (members_[0]->rewards.empty() && members_[1]->rewards.empty()) {
    CompleteLevel(current_level_);
    return;
  }
  phase_ = GamePhase::kRewards;
  event_ = "战斗胜利：每人从 3 张牌里选 1 张，或跳过";
}

void Game::CompleteLevel(int level) {
  battle_.reset();
  cleared_.push_back(level);
  const sandbox::NodeDef* node = map_.Find(level);
  available_ = node != nullptr ? node->next : std::vector<int>();
  active_ = -1;
  if (available_.empty()) {
    phase_ = GamePhase::kVictory;
    Log("通关！");
  } else {
    phase_ = GamePhase::kMap;
  }
}

}  // namespace sts::coop
