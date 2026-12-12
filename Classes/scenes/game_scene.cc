// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/game_scene.h"

#include <cstddef>
#include <cstdint>
#include <new>
#include <random>
#include <string>

#include "cocos2d.h"
#include "combat/battle.h"
#include "scenes/scene_manager.h"
#include "ui/card_view.h"
#include "ui/hp_bar.h"
#include "ui/menu_button.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr char kRefreshKey[] = "game_scene_refresh";
constexpr float kHeroPanelX = 300.0f;
constexpr float kEnemyPanelX = 980.0f;
constexpr float kPanelNameY = 450.0f;
constexpr float kPanelBarY = 408.0f;
constexpr float kPanelStatusY = 364.0f;
constexpr float kZoneWidth = 400.0f;
constexpr float kZoneHeight = 150.0f;
constexpr float kHandY = 130.0f;
constexpr float kSelectedCardLift = 26.0f;
constexpr std::size_t kVisibleLogLines = 4;

std::string IntentText(const combat::Intent& intent) {
  switch (intent.kind) {
    case combat::IntentKind::kAttack:
      return "意图：攻击 " + std::to_string(intent.value);
    case combat::IntentKind::kDefend:
      return "意图：防御 " + std::to_string(intent.value);
    case combat::IntentKind::kUnknown:
      break;
  }
  return "意图：未知";
}

}  // namespace

GameScene* GameScene::Create() {
  auto* scene = new (std::nothrow) GameScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool GameScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  BuildHud();

  std::random_device random_device;
  battle_ = combat::CreateStarterBattle(random_device());
  battle_->SetOnChanged([this]() { RequestRefresh(); });
  battle_->Start();
  return true;
}

void GameScene::BuildHud() {
  const cocos2d::Size bar_size(ui::kHpBarWidth, ui::kHpBarHeight);
  const cocos2d::Size zone_size(kZoneWidth, kZoneHeight);

  // Target zones sit behind the panels' texts.
  hero_zone_ = ui::TargetZone::Create(
      zone_size, [this]() { OnTargetClicked(combat::TargetSide::kHero); });
  hero_zone_->setPosition(kHeroPanelX, kPanelBarY);
  addChild(hero_zone_);
  enemy_zone_ = ui::TargetZone::Create(
      zone_size, [this]() { OnTargetClicked(combat::TargetSide::kEnemy); });
  enemy_zone_->setPosition(kEnemyPanelX, kPanelBarY);
  addChild(enemy_zone_);

  // Hero panel and enemy panel share the same rows.
  ui::AddLabel(this, "战士", ui::kHeadingFontSize - 12.0f, ui::TitleColor(),
               cocos2d::Vec2(kHeroPanelX, kPanelNameY));
  hero_hp_bar_ = ui::HpBar::Create(bar_size);
  hero_hp_bar_->setPosition(kHeroPanelX, kPanelBarY);
  addChild(hero_hp_bar_);
  hero_status_label_ = ui::AddLabel(
      this, "", ui::kBodyFontSize, ui::EnergyColor(),
      cocos2d::Vec2(kHeroPanelX, kPanelStatusY));

  ui::AddLabel(this, "史莱姆", ui::kHeadingFontSize - 12.0f,
               ui::TitleColor(), cocos2d::Vec2(kEnemyPanelX, kPanelNameY));
  enemy_hp_bar_ = ui::HpBar::Create(bar_size);
  enemy_hp_bar_->setPosition(kEnemyPanelX, kPanelBarY);
  addChild(enemy_hp_bar_);
  enemy_intent_label_ = ui::AddLabel(
      this, "", ui::kBodyFontSize, ui::WarningColor(),
      cocos2d::Vec2(kEnemyPanelX, kPanelStatusY));

  // Log, message and piles.
  log_label_ = ui::AddLabel(this, "", ui::kSmallFontSize,
                            ui::MutedTextColor(), cocos2d::Vec2(30.0f, 700.0f));
  log_label_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  log_label_->setLineBreakWithoutSpace(true);
  log_label_->setMaxLineWidth(620.0f);
  message_label_ = ui::AddLabel(this, "", ui::kBodyFontSize, ui::TextColor(),
                                cocos2d::Vec2(ui::kDesignWidth / 2.0f,
                                              300.0f));
  pile_label_ = ui::AddLabel(this, "", ui::kBodyFontSize,
                             ui::MutedTextColor(),
                             cocos2d::Vec2(ui::kDesignWidth / 2.0f, 260.0f));

  hand_layer_ = cocos2d::Node::create();
  addChild(hand_layer_);

  // Bottom-right corner.
  end_turn_button_ = ui::MenuButton::Create(
      "结束回合", cocos2d::Size(200.0f, 56.0f), [this]() { OnEndTurnClicked(); });
  end_turn_button_->setPosition(1150.0f, 50.0f);
  addChild(end_turn_button_);

  auto* menu_button = ui::MenuButton::Create(
      "返回主菜单", cocos2d::Size(180.0f, 44.0f),
      []() { GoTo(SceneId::kMainMenu); });
  menu_button->setPosition(1170.0f, 685.0f);
  addChild(menu_button, 5);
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
  const combat::Enemy& enemy = battle_->enemy();

  if (selected_index_.has_value() &&
      (battle_->phase() != combat::BattlePhase::kPlayerTurn ||
       battle_->deck().CardAt(*selected_index_) == nullptr)) {
    selected_index_.reset();
  }
  const combat::Card* selected =
      selected_index_.has_value() ? battle_->deck().CardAt(*selected_index_)
                                  : nullptr;

  hero_hp_bar_->SetValue(hero.hp(), hero.max_hp(), hero.block());
  hero_status_label_->setString("能量 " + std::to_string(hero.energy()) + "/" +
                                std::to_string(hero.base_energy()));
  enemy_hp_bar_->SetValue(enemy.hp(), enemy.max_hp(), enemy.block());
  enemy_intent_label_->setString(
      battle_->IsOver() ? "" : IntentText(enemy.intent()));

  std::string log_text;
  for (const std::string& line : battle_->log().Last(kVisibleLogLines)) {
    log_text += line + "\n";
  }
  log_label_->setString(log_text);

  // Highlight the legal side while a card is selected.
  using Mode = ui::TargetZone::Mode;
  if (selected == nullptr) {
    hero_zone_->SetMode(Mode::kIdle);
    enemy_zone_->SetMode(Mode::kIdle);
  } else {
    const bool on_enemy = selected->target() == combat::TargetSide::kEnemy;
    hero_zone_->SetMode(on_enemy ? Mode::kInvalidTarget : Mode::kValidTarget);
    enemy_zone_->SetMode(on_enemy ? Mode::kValidTarget : Mode::kInvalidTarget);
  }

  std::string message = battle_->last_message();
  bool warning = last_play_failed_;
  if (!local_warning_.empty()) {
    message = local_warning_;
    warning = true;
  } else if (selected != nullptr && !last_play_failed_) {
    message = "已选择「" + selected->name() + "」：请点击" +
              (selected->target() == combat::TargetSide::kEnemy ? "敌人"
                                                                : "自己") +
              "作为目标（再点一次该牌取消）";
  }
  message_label_->setTextColor(warning ? ui::WarningColor() : ui::TextColor());
  message_label_->setString(message);
  pile_label_->setString(
      "抽牌堆 " + std::to_string(battle_->deck().draw_pile_size()) +
      "    弃牌堆 " + std::to_string(battle_->deck().discard_pile_size()));

  end_turn_button_->SetEnabled(battle_->phase() ==
                               combat::BattlePhase::kPlayerTurn);
  RefreshHand();
  if (battle_->IsOver()) {
    ShowResultOverlay();
  }
}

void GameScene::RefreshHand() {
  hand_layer_->removeAllChildren();
  const auto& hand = battle_->deck().hand();
  const float first_x = ui::kDesignWidth / 2.0f -
                        ui::kCardSpacing * (hand.size() - 1) / 2.0f;
  for (std::size_t i = 0; i < hand.size(); ++i) {
    const combat::Card& card = *hand[i];
    const bool selected = selected_index_.has_value() && *selected_index_ == i;
    auto* view = ui::CardView::Create(
        card, battle_->hero().CanAfford(card.cost()), selected,
        [this, i]() { OnCardClicked(i); });
    if (view == nullptr) {
      continue;
    }
    view->setPosition(first_x + ui::kCardSpacing * i,
                      kHandY + (selected ? kSelectedCardLift : 0.0f));
    hand_layer_->addChild(view);
  }
}

void GameScene::ShowResultOverlay() {
  if (result_overlay_ != nullptr) {
    return;
  }
  const bool won = battle_->phase() == combat::BattlePhase::kVictory;
  auto* overlay = cocos2d::LayerColor::create(cocos2d::Color4B(0, 0, 0, 170));
  ui::AddLabel(overlay, won ? "胜利" : "失败", ui::kTitleFontSize,
               won ? ui::TitleColor() : ui::WarningColor(),
               cocos2d::Vec2(ui::kDesignWidth / 2.0f, 440.0f));
  ui::AddButton(overlay, "返回主菜单",
                cocos2d::Vec2(ui::kDesignWidth / 2.0f, 340.0f),
                []() { GoTo(SceneId::kMainMenu); });
  addChild(overlay, 10);
  result_overlay_ = overlay;
}

void GameScene::OnCardClicked(std::size_t hand_index) {
  last_play_failed_ = false;
  local_warning_.clear();
  if (battle_->phase() != combat::BattlePhase::kPlayerTurn) {
    return;
  }
  if (selected_index_.has_value() && *selected_index_ == hand_index) {
    selected_index_.reset();
  } else {
    selected_index_ = hand_index;
  }
  RequestRefresh();
}

void GameScene::OnTargetClicked(combat::TargetSide side) {
  last_play_failed_ = false;
  local_warning_.clear();
  if (battle_->IsOver()) {
    return;
  }
  if (!selected_index_.has_value()) {
    local_warning_ = "请先选择一张手牌，再点击目标";
    RequestRefresh();
    return;
  }
  const combat::PlayResult result =
      battle_->TryPlayCard(*selected_index_, side);
  switch (result) {
    case combat::PlayResult::kOk:
    case combat::PlayResult::kNotPlayerTurn:
    case combat::PlayResult::kBattleEnded:
    case combat::PlayResult::kInvalidHandIndex:
      selected_index_.reset();
      break;
    case combat::PlayResult::kInvalidTarget:
    case combat::PlayResult::kNotEnoughEnergy:
      break;  // The card stays selected so the player can retry.
  }
  last_play_failed_ = result != combat::PlayResult::kOk;
}

void GameScene::OnEndTurnClicked() {
  selected_index_.reset();
  last_play_failed_ = false;
  local_warning_.clear();
  battle_->EndPlayerTurn();
}

}  // namespace sts::scenes
