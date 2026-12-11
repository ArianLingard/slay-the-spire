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
constexpr float kHandY = 130.0f;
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

  // Hero panel.
  ui::AddLabel(this, "战士", ui::kHeadingFontSize - 12.0f, ui::TitleColor(),
               cocos2d::Vec2(kHeroPanelX, 450.0f));
  hero_hp_bar_ = ui::HpBar::Create(bar_size);
  hero_hp_bar_->setPosition(kHeroPanelX, 408.0f);
  addChild(hero_hp_bar_);
  hero_status_label_ = ui::AddLabel(this, "", ui::kBodyFontSize,
                                    ui::TextColor(),
                                    cocos2d::Vec2(kHeroPanelX, 364.0f));

  // Enemy panel.
  ui::AddLabel(this, "史莱姆", ui::kHeadingFontSize - 12.0f,
               ui::TitleColor(), cocos2d::Vec2(kEnemyPanelX, 560.0f));
  enemy_hp_bar_ = ui::HpBar::Create(bar_size);
  enemy_hp_bar_->setPosition(kEnemyPanelX, 518.0f);
  addChild(enemy_hp_bar_);
  enemy_intent_label_ = ui::AddLabel(this, "", ui::kBodyFontSize,
                                     ui::WarningColor(),
                                     cocos2d::Vec2(kEnemyPanelX, 474.0f));

  // Log, message and piles.
  log_label_ = ui::AddLabel(this, "", ui::kSmallFontSize,
                            ui::MutedTextColor(), cocos2d::Vec2(30.0f, 700.0f));
  log_label_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  log_label_->setLineBreakWithoutSpace(true);
  log_label_->setMaxLineWidth(620.0f);
  message_label_ = ui::AddLabel(this, "", ui::kBodyFontSize, ui::TextColor(),
                                cocos2d::Vec2(ui::kDesignWidth / 2.0f,
                                              330.0f));
  pile_label_ = ui::AddLabel(this, "", ui::kBodyFontSize,
                             ui::MutedTextColor(),
                             cocos2d::Vec2(ui::kDesignWidth / 2.0f, 285.0f));

  hand_layer_ = cocos2d::Node::create();
  addChild(hand_layer_);

  end_turn_button_ = ui::MenuButton::Create(
      "结束回合", cocos2d::Size(200.0f, 56.0f), [this]() { OnEndTurnClicked(); });
  end_turn_button_->setPosition(1150.0f, 285.0f);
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

  hero_hp_bar_->SetValue(hero.hp(), hero.max_hp());
  hero_status_label_->setString("护盾 " + std::to_string(hero.block()) +
                                "    能量 " + std::to_string(hero.energy()) +
                                "/" + std::to_string(hero.base_energy()));
  enemy_hp_bar_->SetValue(enemy.hp(), enemy.max_hp());
  enemy_intent_label_->setString(
      battle_->IsOver() ? "" : IntentText(enemy.intent()) + "    护盾 " +
                                   std::to_string(enemy.block()));

  std::string log_text;
  for (const std::string& line : battle_->log().Last(kVisibleLogLines)) {
    log_text += line + "\n";
  }
  log_label_->setString(log_text);

  message_label_->setTextColor(last_play_failed_ ? ui::WarningColor()
                                                 : ui::TextColor());
  message_label_->setString(battle_->last_message());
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
    auto* view = ui::CardView::Create(
        card, battle_->hero().CanAfford(card.cost()),
        [this, i]() { OnCardClicked(i); });
    if (view == nullptr) {
      continue;
    }
    view->setPosition(first_x + ui::kCardSpacing * i, kHandY);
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
  last_play_failed_ =
      battle_->TryPlayCard(hand_index) != combat::PlayResult::kOk;
}

void GameScene::OnEndTurnClicked() {
  last_play_failed_ = false;
  battle_->EndPlayerTurn();
}

}  // namespace sts::scenes
