// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/game_scene.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <new>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "cocos2d.h"
#include "combat/battle.h"
#include "combat/relic.h"
#include "gallery/card_catalog.h"
#include "run/run.h"
#include "scenes/level_map_scene.h"
#include "scenes/scene_manager.h"
#include "ui/battle_layout.h"
#include "ui/card_view.h"
#include "ui/relic_view.h"
#include "ui/result_view.h"
#include "ui/reward_view.h"
#include "ui/hp_bar.h"
#include "ui/menu_button.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr char kRefreshKey[] = "game_scene_refresh";
constexpr char kRewardKey[] = "game_scene_rewards";
// 面板和说明位置由 ui/battle_layout 与联机界面共用。
using ui::kHeroBarWidth;
using ui::kHeroPanelX;
using ui::kHeroZoneWidth;
using ui::kHandY;
using ui::kNoteGap;
using ui::kNoteMaxWidth;
using ui::kNoteMinWidth;
using ui::kNoteRaise;
using ui::kNoteX;
using ui::kPanelBarY;
using ui::kPanelNameY;
using ui::kPanelStatusY;
using ui::kSelectedCardLift;
using ui::kZoneHeight;
constexpr std::size_t kVisibleLogLines = 4;

using ui::IntentText;
using ui::StatusText;

// 把单机的本局遗物整理成图鉴条目（已装备按 "初始 · 已装备" 显示，未获得的
// 掉落遗物也列在图鉴里）。
void ShowRelics(const run::Run& run, std::optional<combat::RelicId> selected) {
  auto entries = run.EquippedRelics();
  const auto owned = entries.size();
  for (const auto& info : combat::DropPool()) {
    if (!run.HasRelic(info.id)) entries.push_back(info);
  }
  std::vector<ui::RelicEntry> shown;
  shown.reserve(entries.size());
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const bool equipped = i < owned;
    ui::RelicEntry entry;
    entry.info = entries[i];
    entry.status = std::string(ui::RelicRank(entry.info)) +
                   (equipped ? " · 已装备" : " · 未获得");
    entry.equipped = equipped;
    if (equipped && run.battle() != nullptr) {
      entry.summary =
          ui::RelicBattleSummary(run.battle()->log(), entry.info.name);
    }
    shown.push_back(entry);
  }
  ui::ShowRelicScreen(shown, selected);
}

void AddRelicBar(cocos2d::Node* parent, const run::Run& run) {
  const auto items = run.EquippedRelics();
  ui::AddSizedButton(parent, "遗物 " + std::to_string(items.size()) + " · 图鉴",
                     {180, 44}, {1170, 565}, [&run]() {
                       if (run.state() == sts::run::RunState::kInBattle) {
                         ShowRelics(run, std::nullopt);
                       }
                     }, 21);
  for (std::size_t i = 0; i < items.size() && i < 4; ++i) {
    const float x = 774.0f + 185.0f * (i % 2);
    const float y = 619.0f - 54.0f * (i / 2);
    ui::AddRelicButton(parent, items[i], {x, y}, 172, [&run, id = items[i].id]() {
      if (run.state() == sts::run::RunState::kInBattle) ShowRelics(run, id);
    });
  }
}

}  // namespace

GameScene* GameScene::Create() {
  const std::shared_ptr<run::Run> run = CurrentRun();
  if (run == nullptr || run->state() != run::RunState::kInBattle ||
      run->battle() == nullptr) {
    return nullptr;
  }
  auto* scene = new (std::nothrow) GameScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

GameScene::~GameScene() {
  // The battle outlives this scene; make its callback a no-op from now on.
  *alive_ = false;
}

bool GameScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  run_ = CurrentRun();
  battle_ = run_->battle();
  ui::AddBackground(this);
  BuildHud();
  AddRelicBar(this, *run_);

  battle_->SetOnChanged([this, alive = alive_]() {
    if (*alive) {
      RequestRefresh();
    }
  });
  battle_->Start();
  return true;
}

void GameScene::BuildHud() {
  // The hero's panel; the enemies' panels are rebuilt on every refresh.
  hero_zone_ = ui::TargetZone::Create(
      cocos2d::Size(kHeroZoneWidth, kZoneHeight),
      [this]() { OnTargetClicked(combat::Target::OnHero()); });
  hero_zone_->setPosition(kHeroPanelX, kPanelBarY);
  addChild(hero_zone_);

  ui::AddLabel(this, run_->hero().name(), 34.0f, ui::TitleColor(),
               cocos2d::Vec2(kHeroPanelX, kPanelNameY));
  hero_hp_bar_ = ui::HpBar::Create(
      cocos2d::Size(kHeroBarWidth, ui::kHpBarHeight));
  hero_hp_bar_->setPosition(kHeroPanelX, kPanelBarY);
  addChild(hero_hp_bar_);
  hero_status_label_ = ui::AddLabel(
      this, "", ui::kBodyFontSize, ui::EnergyColor(),
      cocos2d::Vec2(kHeroPanelX, kPanelStatusY));
  hero_status_label_->setLineBreakWithoutSpace(true);
  hero_status_label_->setMaxLineWidth(320.0f);

  enemy_layer_ = cocos2d::Node::create();
  addChild(enemy_layer_);

  // Log, message and piles（位置与联机共用 ui/battle_layout）。
  log_label_ = ui::AddBattleLogLabel(this);
  message_label_ = ui::AddBattleMessageLabel(this);
  pile_label_ = ui::AddBattlePileLabel(this);

  const sandbox::NodeDef* level = run_->map().Find(run_->current_level());
  if (level != nullptr) {
    ui::AddLabel(this, "关卡：" + level->title, 24.0f, ui::TitleColor(),
                 cocos2d::Vec2(860.0f, 685.0f));
  }

  hand_layer_ = cocos2d::Node::create();
  addChild(hand_layer_);

  // Bottom-right corner.
  end_turn_button_ =
      ui::AddEndTurnButton(this, [this]() { OnEndTurnClicked(); });

  auto* menu_button = ui::MenuButton::Create(
      "返回主菜单", cocos2d::Size(180.0f, 44.0f),
      []() { GoTo(SceneId::kMainMenu); });
  menu_button->setPosition(1170.0f, 685.0f);
  addChild(menu_button, 5);
  ui::AddMapButton(this, [this]() {
    if (battle_->IsOver() || result_overlay_) return;
    if (auto* map = LevelMapScene::Create()) {
      cocos2d::Director::getInstance()->pushScene(map);
    }
  });
}

void GameScene::RequestRefresh() {
  if (refresh_pending_) {
    return;
  }
  refresh_pending_ = true;
  scheduleOnce(
      [this](float) {
        refresh_pending_ = false;
        Refresh();
      },
      0.0f, kRefreshKey);
}

void GameScene::Refresh() {
  const combat::Hero& hero = battle_->hero();

  if (selected_index_.has_value() &&
      (battle_->phase() != combat::BattlePhase::kPlayerTurn ||
       battle_->awaiting_redraw() ||
       battle_->deck().CardAt(*selected_index_) == nullptr)) {
    selected_index_.reset();
  }
  const combat::Card* selected =
      selected_index_.has_value() ? battle_->deck().CardAt(*selected_index_)
                                  : nullptr;

  hero_hp_bar_->SetValue(hero.hp(), hero.max_hp(), hero.block());
  std::string hero_status = "能量 " + std::to_string(hero.energy()) + "/" +
                            std::to_string(hero.base_energy());
  const std::string hero_marks = StatusText(hero);
  if (!hero_marks.empty()) {
    hero_status += "    " + hero_marks;
  }
  if (battle_->attack_locked() &&
      battle_->phase() == combat::BattlePhase::kPlayerTurn) {
    hero_status += "\n无法使用主动牌";
  }
  hero_status_label_->setString(hero_status);
  RefreshEnemies(selected);

  std::string log_text;
  for (const std::string& line : battle_->log().Last(kVisibleLogLines)) {
    log_text += line + "\n";
  }
  log_label_->setString(log_text);

  // Highlight the legal panels while a card is selected.
  using Mode = ui::TargetZone::Mode;
  if (selected == nullptr) {
    hero_zone_->SetMode(Mode::kIdle);
  } else {
    hero_zone_->SetMode(selected->target() == combat::TargetSide::kHero
                            ? Mode::kValidTarget
                            : Mode::kInvalidTarget);
  }

  std::string message = battle_->last_message();
  bool warning = last_play_failed_;
  if (!local_warning_.empty()) {
    message = local_warning_;
    warning = true;
  } else if (battle_->awaiting_redraw()) {
    message = "请点击一张手牌重抽（弃掉该牌并抽一张）";
    warning = false;
  } else if (selected != nullptr && !last_play_failed_) {
    message = "已选择「" + selected->name() + "」：请点击" +
              (selected->target() == combat::TargetSide::kEnemy
                   ? "一个敌人"
                   : "自己") +
              "作为目标（再点一次该牌取消）";
  }
  ui::SetBattleMessage(message_label_, message, warning);
  pile_label_->setString(ui::PileText(battle_->deck()));

  end_turn_button_->SetEnabled(
      battle_->phase() == combat::BattlePhase::kPlayerTurn &&
      !battle_->awaiting_redraw());
  RefreshHand();
  if (battle_->IsOver()) {
    ShowResultOverlay();
  }
}

// Rebuilds one panel per living enemy, centered as a group; the layout and
// hit zones come from ui::BuildEnemyRow so co-op looks and clicks the same.
void GameScene::RefreshEnemies(const combat::Card* selected) {
  std::optional<combat::TargetSide> side;
  if (selected != nullptr) {
    side = selected->target();
  }
  ui::BuildEnemyRow(enemy_layer_, *battle_, side, [this](int index) {
    OnTargetClicked(combat::Target::OnEnemy(index));
  });
}

void GameScene::RefreshHand() {
  hand_layer_->removeAllChildren();
  const auto& hand = battle_->deck().hand();
  const float first_x = ui::kDesignWidth / 2.0f -
                        ui::kCardSpacing * (hand.size() - 1) / 2.0f;
  for (std::size_t i = 0; i < hand.size(); ++i) {
    const combat::Card& card = *hand[i];
    const bool selected = selected_index_.has_value() && *selected_index_ == i;
    const bool locked = battle_->attack_locked() &&
                        card.kind() == combat::CardKind::kActive;
    auto* view = ui::CardView::Create(
        card, battle_->hero().CanAfford(card.cost()) && !locked, selected,
        [this, i]() { OnCardClicked(i); });
    if (view == nullptr) {
      continue;
    }
    view->setPosition(first_x + ui::kCardSpacing * i,
                      kHandY + (selected ? kSelectedCardLift : 0.0f));
    hand_layer_->addChild(view);
  }

  const combat::Card* picked =
      selected_index_.has_value() ? battle_->deck().CardAt(*selected_index_)
                                  : nullptr;
  ui::AddHandNote(hand_layer_, picked, first_x);
}

void GameScene::ShowResultOverlay() {
  if (result_overlay_ != nullptr) {
    return;
  }
  const run::Settlement* settlement = run_->Settle();
  if (settlement == nullptr) {
    return;
  }
  SaveProgress();
  std::string title = settlement->won ? "胜利" : "失败";
  if (settlement->won && settlement->run_finished) {
    title = "通关";
  }
  const combat::BattleSummary& summary = settlement->summary;
  const std::string stats =
      "用时 " + std::to_string(summary.turns) + " 回合    打出 " +
      std::to_string(summary.cards_played) + " 张牌    击败 " +
      std::to_string(summary.enemies_defeated) + " 个敌人\n生命 " +
      std::to_string(settlement->hero_hp) + "/" +
      std::to_string(settlement->hero_max_hp) + "（本关损失 " +
      std::to_string(summary.hero_hp_lost) + "）";
  std::string extra;
  if (settlement->won) {
    extra = "获得金币 +" + std::to_string(settlement->gold_earned) +
            "（共 " + std::to_string(settlement->gold_total) + "）" +
            (settlement->compass_heal > 0
                 ? "  罗盘回血+" + std::to_string(settlement->compass_heal)
                 : "");
  }
  std::vector<ui::ResultButton> buttons;
  if (settlement->won && !settlement->run_finished) {
    buttons.push_back({"选择下一关",
                       []() { GoTo(SceneId::kLevelMap); }});
  } else {
    // The lambda keeps the run alive while it starts the next one.
    buttons.push_back({"重新开始", [run = run_]() {
                         StartNewRun(run->hero_template(), run->map());
                         GoTo(SceneId::kLevelMap);
                       }});
  }
  buttons.push_back({"返回主菜单", []() { GoTo(SceneId::kMainMenu); }});
  const ui::ResultView view = ui::CreateResultView(
      this, title, settlement->won, stats, extra, settlement->relic_reward,
      run_->reward_cards().empty(),
      [this](combat::RelicId id) { ShowRelics(*run_, id); }, buttons);
  result_overlay_ = view.overlay;
  reward_layer_ = view.reward_layer;
  BuildRewards();
}

void GameScene::BuildRewards() {
  if (reward_layer_ == nullptr) return;
  const auto& rewards = run_->reward_cards();
  bool any_taken = false;
  for (const run::RewardCard& reward : rewards) {
    any_taken = any_taken || reward.taken;
  }
  const std::string hint =
      any_taken
          ? "已领取奖励"
          : "点击预选，再确认加入牌组。直接进入下一关将放弃未确认的奖励。";
  ui::BuildRewardCards(
      reward_layer_, rewards, pending_reward_, any_taken, hint,
      [this](int index) {
        pending_reward_ = index;
        scheduleOnce([this](float) { BuildRewards(); }, 0.0f, kRewardKey);
      },
      [this](int index) {
        if (pending_reward_ == index && run_->TakeRewardCard(index)) {
          SaveProgress();
          pending_reward_ = -1;
          scheduleOnce([this](float) { BuildRewards(); }, 0.0f, kRewardKey);
        }
      });
}

void GameScene::OnCardClicked(std::size_t hand_index) {
  last_play_failed_ = false;
  local_warning_.clear();
  if (battle_->phase() != combat::BattlePhase::kPlayerTurn) {
    return;
  }
  if (battle_->awaiting_redraw()) {
    if (battle_->ChooseRedraw(hand_index)) {
      selected_index_.reset();
    }
    RequestRefresh();
    return;
  }
  if (selected_index_.has_value() && *selected_index_ == hand_index) {
    selected_index_.reset();
  } else {
    selected_index_ = hand_index;
  }
  RequestRefresh();
}

void GameScene::OnTargetClicked(combat::Target target) {
  last_play_failed_ = false;
  local_warning_.clear();
  if (battle_->IsOver()) {
    return;
  }
  if (battle_->awaiting_redraw()) {
    local_warning_ = "请先点击一张手牌重抽";
    RequestRefresh();
    return;
  }
  if (!selected_index_.has_value()) {
    local_warning_ = "请先选择一张手牌，再点击目标";
    RequestRefresh();
    return;
  }
  const combat::PlayResult result =
      battle_->TryPlayCard(*selected_index_, target);
  switch (result) {
    case combat::PlayResult::kOk:
    case combat::PlayResult::kNotPlayerTurn:
    case combat::PlayResult::kBattleEnded:
    case combat::PlayResult::kInvalidHandIndex:
    case combat::PlayResult::kAwaitingRedraw:
      selected_index_.reset();
      break;
    case combat::PlayResult::kInvalidTarget:
    case combat::PlayResult::kNotEnoughEnergy:
    case combat::PlayResult::kRequirementUnmet:
      break;  // The card stays selected so the player can retry.
  }
  last_play_failed_ =
      result != combat::PlayResult::kOk &&
      result != combat::PlayResult::kAwaitingRedraw;
}

void GameScene::OnEndTurnClicked() {
  selected_index_.reset();
  last_play_failed_ = false;
  local_warning_.clear();
  battle_->EndPlayerTurn();
}

}  // namespace sts::scenes
