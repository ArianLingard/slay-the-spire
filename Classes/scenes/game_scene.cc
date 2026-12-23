// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/game_scene.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <new>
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
#include "ui/card_view.h"
#include "ui/hp_bar.h"
#include "ui/menu_button.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr char kRefreshKey[] = "game_scene_refresh";
constexpr char kRewardKey[] = "game_scene_rewards";
constexpr float kHeroPanelX = 210.0f;
constexpr float kHeroZoneWidth = 330.0f;
constexpr float kHeroBarWidth = 280.0f;
constexpr float kEnemyRegionCenterX = 830.0f;
constexpr float kEnemyRegionWidth = 860.0f;
constexpr float kEnemySlotSpacing = 280.0f;
constexpr float kEnemyZoneWidth = 266.0f;
constexpr float kEnemyBarWidth = 230.0f;
constexpr float kPanelNameY = 450.0f;
constexpr float kPanelBarY = 408.0f;
constexpr float kPanelStatusY = 364.0f;
constexpr float kZoneHeight = 150.0f;
constexpr float kHandY = 130.0f;
constexpr float kSelectedCardLift = 26.0f;
constexpr std::size_t kVisibleLogLines = 4;
constexpr float kNoteX = 24.0f;
constexpr float kNoteGap = 12.0f;
constexpr float kNoteMinWidth = 150.0f;
constexpr float kNoteMaxWidth = 280.0f;
constexpr float kNoteRaise = 150.0f;

std::string IntentText(const combat::Intent& intent) {
  switch (intent.kind) {
    case combat::IntentKind::kAttack:
      // A special attack names itself instead of the plain "attack".
      return "意图：" + (intent.special.empty() ? std::string("攻击")
                                                 : intent.special) +
             " " + std::to_string(intent.value);
    case combat::IntentKind::kDefend:
      return "意图：防御 " + std::to_string(intent.value);
    case combat::IntentKind::kUnknown:
      break;
  }
  return "意图：未知";
}

// "力量 2    易伤 2    中毒 3" for the battle units that have statuses.
std::string StatusText(const combat::Combatant& unit) {
  const struct {
    const char* name;
    int stacks;
  } marks[] = {
      {"力量", unit.strength()},     {"敏捷", unit.dexterity()},
      {"易伤", unit.vulnerable()},   {"虚弱", unit.weak()},
      {"脆弱", unit.frail()},        {"中毒", unit.poison()},
      {"灼烧", unit.burn()},         {"冰冻", unit.freeze()},
      {"眩晕", unit.stun()},         {"固守", unit.fortify()},
      {"专注", unit.focus()},        {"再生", unit.regeneration()},
      {"荆棘", unit.thorns()},
  };
  std::string text;
  for (const auto& mark : marks) {
    if (mark.stacks <= 0) {
      continue;
    }
    if (!text.empty()) {
      text += "    ";
    }
    text += mark.name;
    text += " " + std::to_string(mark.stacks);
  }
  const auto* enemy = dynamic_cast<const combat::Enemy*>(&unit);
  if (enemy != nullptr && enemy->flying_layers() > 0) {
    if (!text.empty()) text += "    ";
    text += "飞行 " + std::to_string(enemy->flying_layers());
  }
  if (unit.poison_penalty()) text += "  中毒输出 -2";
  if (unit.flow()) {
    if (!text.empty()) {
      text += "    ";
    }
    text += "心流";
  }
  if (unit.invincible()) {
    if (!text.empty()) {
      text += "    ";
    }
    text += "无敌";
  }
  if (unit.dodge_next_attack()) {
    if (!text.empty()) {
      text += "    ";
    }
    text += "闪避";
  }
  return text;
}

const char* RelicRank(const combat::RelicInfo& info) {
  if (info.starter) return "初始";
  if (info.rarity == combat::RelicRarity::kLegendary) return "传说";
  if (info.rarity == combat::RelicRarity::kRare) return "稀有";
  return "普通";
}

cocos2d::Color4B RelicColor(const combat::RelicInfo& info) {
  if (info.starter) return {120, 228, 182, 255};
  if (info.rarity == combat::RelicRarity::kLegendary) return ui::TitleColor();
  if (info.rarity == combat::RelicRarity::kRare) return {139, 194, 255, 255};
  return ui::TextColor();
}

// 名称和稀有度都用文字显示，色条用于快速识别
void AddRelicButton(cocos2d::Node* parent, const combat::RelicInfo& info,
                    const cocos2d::Vec2& pos, float width,
                    std::function<void()> click) {
  auto* button = ui::AddSizedButton(parent, info.name, {width, 44}, pos,
                                    std::move(click), 21);
  if (!button) return;
  auto* mark = cocos2d::LayerColor::create(RelicColor(info), 5, 32);
  mark->setPosition(6, 6);
  button->addChild(mark, 2);
}

// 用独立场景暂停下层输入，返回时保留选牌和重抽状态
void ShowRelics(const run::Run& run, std::optional<combat::RelicId> selected) {
  auto* scene = cocos2d::Scene::create();
  if (!scene) return;
  ui::AddBackground(scene);
  auto entries = run.EquippedRelics();
  const auto owned = entries.size();
  for (const auto& info : combat::DropPool()) {
    if (!run.HasRelic(info.id)) entries.push_back(info);
  }

  ui::AddLeftLabel(scene, "遗物图鉴", 42, ui::TitleColor(), {62, 651});
  ui::AddLeftLabel(scene, "本局已装备 " + std::to_string(owned) + " 件",
                   23, ui::TextColor(), {290, 647});
  ui::AddSizedButton(scene, "返回对局", {174, 48}, {1130, 650}, []() {
    cocos2d::Director::getInstance()->popScene();
  }, 23);

  auto* panel = cocos2d::LayerColor::create({32, 36, 55, 255}, 404, 490);
  panel->setPosition(818, 90);
  scene->addChild(panel);
  auto* detail = cocos2d::Node::create();
  panel->addChild(detail);
  auto* border = cocos2d::DrawNode::create();
  scene->addChild(border, 3);
  // 当前最多 1 件初始遗物和 15 件掉落遗物，按四列排布
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const auto& info = entries[i];
    const bool equipped = i < owned;
    const float x = 146.0f + 188.0f * (i % 4);
    const float y = 520.0f - 125.0f * (i / 4);
    const std::string status = std::string(RelicRank(info)) +
                               (equipped ? " · 已装备" : " · 未获得");
    ui::AddLabel(scene, status, 18, equipped ? RelicColor(info)
                                            : ui::MutedTextColor(), {x, y - 44});
    // 回调按值保存展示信息，不引用函数结束时销毁的 entries
        std::string summary;

    // 统计当前战斗中这件遗物的记录
    if (equipped && run.battle()) {
      const std::string prefix = "[遗物] " + info.name + "：";
      int count = 0;

      for (const auto& line : run.battle()->log().entries()) {
        if (line.find(prefix) != 0) continue;

        ++count;
        summary = line.substr(prefix.size());
      }

      if (count > 0) {
        summary = "本场记录 " + std::to_string(count) +
                  " 次，最近一次\n" + summary;
      }
    }

    auto show = [detail, border, info, status, x, y, equipped, summary]() {
      detail->removeAllChildren();
      border->clear();
      border->drawRect({x - 87, y - 27}, {x + 87, y + 27},
                       cocos2d::Color4F(RelicColor(info)));
      ui::AddLeftLabel(detail, status, 21, RelicColor(info), {30, 433});
      ui::AddLeftLabel(detail, info.name, 38, ui::TextColor(), {30, 364});
      auto* text = ui::AddLeftLabel(detail, info.description, 24,
                                    ui::TextColor(), {30, 292});
      if (text) {
        text->setAnchorPoint({0, 1});
        text->setLineBreakWithoutSpace(true);
        text->setMaxLineWidth(344);
      }
            // 显示本场战斗中最近一次遗物效果
      if (!summary.empty()) {
        auto* record = ui::AddLeftLabel(
            detail, summary, 19, ui::EnergyColor(), {30, 174});

        if (record) {
          record->setAnchorPoint({0, 1});
          record->setLineBreakWithoutSpace(true);
          record->setMaxLineWidth(344);
        }
      }

      ui::AddLeftLabel(detail,
                       equipped ? "本局已装备" : "来源：精英、Boss 或宝箱",
                       19, ui::MutedTextColor(), {30, 55});
    };
    AddRelicButton(scene, info, {x, y}, 164, show);
    if (selected ? *selected == info.id : i == 0) show();
  }
  cocos2d::Director::getInstance()->pushScene(scene);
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
    AddRelicButton(parent, items[i], {x, y}, 172, [&run, id = items[i].id]() {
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

  const sandbox::NodeDef* level = run_->map().Find(run_->current_level());
  if (level != nullptr) {
    ui::AddLabel(this, "关卡：" + level->title, 24.0f, ui::TitleColor(),
                 cocos2d::Vec2(860.0f, 685.0f));
  }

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
  ui::AddSizedButton(this, "地图 MAP", cocos2d::Size(180.0f, 44.0f),
                     cocos2d::Vec2(1170.0f, 625.0f), [this]() {
                       if (battle_->IsOver() || result_overlay_) return;
                       if (auto* map = LevelMapScene::Create()) {
                         cocos2d::Director::getInstance()->pushScene(map);
                       }
                     }, 22.0f);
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
  message_label_->setTextColor(warning ? ui::WarningColor() : ui::TextColor());
  message_label_->setString(message);
  pile_label_->setString(
      "抽牌堆 " + std::to_string(battle_->deck().draw_pile_size()) +
      "    弃牌堆 " + std::to_string(battle_->deck().discard_pile_size()) +
      "    消耗堆 " + std::to_string(battle_->deck().exhaust_pile_size()));

  end_turn_button_->SetEnabled(
      battle_->phase() == combat::BattlePhase::kPlayerTurn &&
      !battle_->awaiting_redraw());
  RefreshHand();
  if (battle_->IsOver()) {
    ShowResultOverlay();
  }
}

// Rebuilds one panel per living enemy, centered as a group. A defeated enemy
// simply has no panel any more. The row is `kEnemyRegionWidth` wide: with
// more enemies than fit at full size, every panel is scaled down evenly.
void GameScene::RefreshEnemies(const combat::Card* selected) {
  enemy_layer_->removeAllChildren();
  const auto& enemies = battle_->enemies();
  if (enemies.empty()) {
    return;
  }
  const float count = static_cast<float>(enemies.size());
  const float slot = std::min(kEnemySlotSpacing, kEnemyRegionWidth / count);
  const float scale = slot / kEnemySlotSpacing;
  for (std::size_t i = 0; i < enemies.size(); ++i) {
    const combat::Enemy& enemy = *enemies[i];
    const float x = kEnemyRegionCenterX +
                    (static_cast<float>(i) - (count - 1.0f) / 2.0f) * slot;

    // The panel is laid out around its health bar and scaled about it.
    auto* panel = cocos2d::Node::create();
    panel->setPosition(x, kPanelBarY);
    panel->setScale(scale);
    enemy_layer_->addChild(panel);

    auto* zone = ui::TargetZone::Create(
        cocos2d::Size(kEnemyZoneWidth, kZoneHeight),
        [this, i]() { OnTargetClicked(combat::Target::OnEnemy(i)); });
    if (zone != nullptr) {
      if (selected != nullptr) {
        zone->SetMode(selected->target() == combat::TargetSide::kEnemy
                          ? ui::TargetZone::Mode::kValidTarget
                          : ui::TargetZone::Mode::kInvalidTarget);
      }
      panel->addChild(zone);
    }
    ui::AddLabel(panel, enemy.name(), 32.0f, ui::TitleColor(),
                 cocos2d::Vec2(0.0f, kPanelNameY - kPanelBarY));
    auto* bar = ui::HpBar::Create(
        cocos2d::Size(kEnemyBarWidth, ui::kHpBarHeight));
    if (bar != nullptr) {
      bar->SetValue(enemy.hp(), enemy.max_hp(), enemy.block());
      panel->addChild(bar);
    }
    std::string enemy_status = IntentText(enemy.intent());
    const std::string enemy_marks = StatusText(enemy);
    if (!enemy_marks.empty()) {
      enemy_status += "\n" + enemy_marks;
    }
    cocos2d::Label* intent_label =
        ui::AddLabel(panel, battle_->IsOver() ? "" : enemy_status, 22.0f,
                     ui::WarningColor(),
                     cocos2d::Vec2(0.0f, kPanelStatusY - kPanelBarY));
    if (intent_label != nullptr) {
      intent_label->setLineBreakWithoutSpace(true);
      intent_label->setMaxLineWidth(kEnemyZoneWidth);
    }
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

  // The selected card's note goes to the left of the hand; a crowded hand
  // leaves no room there, so the note moves above the hand's left end.
  const combat::Card* picked =
      selected_index_.has_value() ? battle_->deck().CardAt(*selected_index_)
                                  : nullptr;
  if (picked != nullptr && !picked->note().empty()) {
    const float hand_left = first_x - ui::kCardWidth / 2.0f;
    const bool beside = hand_left - kNoteX - kNoteGap >= kNoteMinWidth;
    const float width =
        beside ? std::min(kNoteMaxWidth, hand_left - kNoteX - kNoteGap)
               : kNoteMaxWidth;
    auto* note = ui::AddLeftLabel(
        hand_layer_, picked->name() + "\n" + picked->note(),
        ui::kSmallFontSize, ui::TextColor(),
        cocos2d::Vec2(kNoteX, beside ? kHandY : kHandY + kNoteRaise));
    if (note != nullptr) {
      note->setMaxLineWidth(width);
      note->setAlignment(cocos2d::TextHAlignment::LEFT);
    }
  }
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
  const float center_x = ui::kDesignWidth / 2.0f;
  // 结算独占画面，避免旧的遗物数量和手牌透出来
  auto* overlay = cocos2d::LayerColor::create(ui::BackgroundColor());
  // 子按钮先响应，空白区域的点击在这里停止
  auto* blocker = cocos2d::EventListenerTouchOneByOne::create();
  blocker->setSwallowTouches(true);
  blocker->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) { return true; };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(blocker, overlay);

  std::string title = settlement->won ? "胜利" : "失败";
  if (settlement->won && settlement->run_finished) {
    title = "通关";
  }
  ui::AddLabel(overlay, title, ui::kTitleFontSize,
               settlement->won ? ui::TitleColor() : ui::WarningColor(),
               cocos2d::Vec2(center_x, 650.0f));

  const combat::BattleSummary& summary = settlement->summary;
  auto* stats = ui::AddLabel(
      overlay,
      "用时 " + std::to_string(summary.turns) + " 回合    打出 " +
          std::to_string(summary.cards_played) + " 张牌    击败 " +
          std::to_string(summary.enemies_defeated) + " 个敌人\n生命 " +
          std::to_string(settlement->hero_hp) + "/" +
          std::to_string(settlement->hero_max_hp) + "（本关损失 " +
          std::to_string(summary.hero_hp_lost) + "）",
      ui::kBodyFontSize, ui::TextColor(), cocos2d::Vec2(center_x, 565.0f));
  if (stats != nullptr) {
    stats->setAlignment(cocos2d::TextHAlignment::CENTER);
  }
  if (settlement->won) {
    ui::AddLabel(overlay,
                 "获得金币 +" + std::to_string(settlement->gold_earned) +
                     "（共 " + std::to_string(settlement->gold_total) + "）" +
                     (settlement->compass_heal > 0
                          ? "  罗盘回血+" + std::to_string(settlement->compass_heal)
                          : ""),
                 ui::kBodyFontSize, ui::TitleColor(),
                 cocos2d::Vec2(center_x, 495.0f));
  }

  if (settlement->relic_reward) {
    const auto& info = *settlement->relic_reward;
    auto* panel = cocos2d::LayerColor::create({32, 36, 55, 255}, 294, 226);
    // 有卡牌时留出中间的选牌区域，通关时单独展示遗物
    const bool only_relic = run_->reward_cards().empty();
    panel->setPosition(only_relic ? center_x - 147.0f : 48.0f,
                       only_relic ? 222.0f : 202.0f);
    overlay->addChild(panel);
    ui::AddLabel(panel, std::string("已装备 · ") + RelicRank(info), 20,
                 RelicColor(info), {147, 192});
    AddRelicButton(panel, info, {147, 140}, 222, [this, id = info.id]() {
      ShowRelics(*run_, id);
    });
    auto* effect = ui::AddLabel(panel, info.description, 19,
                                ui::TextColor(), {147, 63});
    if (effect) {
      effect->setLineBreakWithoutSpace(true);
      effect->setMaxLineWidth(262);
      effect->setAlignment(cocos2d::TextHAlignment::CENTER);
    }
  }

  reward_layer_ = cocos2d::Node::create();
  overlay->addChild(reward_layer_);
  result_overlay_ = overlay;
  BuildRewards();

  float button_y = 150.0f;
  if (settlement->won && !settlement->run_finished) {
    ui::AddButton(overlay, "选择下一关", cocos2d::Vec2(center_x, button_y),
                  []() { GoTo(SceneId::kLevelMap); });
    button_y -= 80.0f;
  } else {
    // The lambda keeps the run alive while it starts the next one.
    ui::AddButton(overlay, "重新开始", cocos2d::Vec2(center_x, button_y),
                  [run = run_]() {
                    StartNewRun(run->hero_template(), run->map());
                    GoTo(SceneId::kLevelMap);
                  });
    button_y -= 80.0f;
  }
  ui::AddButton(overlay, "返回主菜单", cocos2d::Vec2(center_x, button_y),
                []() { GoTo(SceneId::kMainMenu); });
  addChild(overlay, 10);
}

void GameScene::BuildRewards() {
  reward_layer_->removeAllChildren();
  const std::vector<run::RewardCard>& rewards = run_->reward_cards();
  if (rewards.empty()) {
    return;
  }
  const float center_x = ui::kDesignWidth / 2.0f;
  const gallery::CardCatalog& catalog = gallery::CardCatalog::Default();
  bool any_taken = false;
  for (const run::RewardCard& reward : rewards) {
    any_taken = any_taken || reward.taken;
  }
  ui::AddLabel(reward_layer_, any_taken ? "已领取奖励" :
               "点击预选，再确认加入牌组。直接进入下一关将放弃未确认的奖励。",
               22.0f, ui::MutedTextColor(), cocos2d::Vec2(center_x, 440.0f));
  const auto refresh = [this]() {
    scheduleOnce([this](float) { BuildRewards(); }, 0.0f, kRewardKey);
  };
  const float first_x =
      center_x - 170.0f * static_cast<float>(rewards.size() - 1) / 2.0f;
  for (std::size_t i = 0; i < rewards.size(); ++i) {
    const gallery::CardEntry* entry = catalog.Find(rewards[i].card_id);
    if (entry == nullptr) {
      continue;
    }
    const float x = first_x + 170.0f * static_cast<float>(i);
    const bool taken = rewards[i].taken;
    const bool pending = !any_taken && pending_reward_ == static_cast<int>(i);
    auto* view = ui::CardView::Create(
        entry->name, entry->cost, entry->kind, entry->description,
        !any_taken, pending, [this, i, any_taken, refresh]() {
          if (any_taken) return;
          pending_reward_ = static_cast<int>(i);
          refresh();
        });
    const auto& reason = rewards[i].reason;
    const auto& synergy = rewards[i].synergy;
    const bool recommended = !reason.empty() || !synergy.empty();
    const char* tag = synergy.empty() ? (reason.empty() ? "点击预选" : "职业推荐")
                                      : (reason.empty() ? "遗物配合" : "双重推荐");
    if (pending) {
      if (!reason.empty()) {
        ui::AddLabel(reward_layer_, "职业 · " + reason, 18,
                     ui::TitleColor(), {1050, 402});
      }
      if (!synergy.empty()) {
        ui::AddLabel(reward_layer_, "遗物 · " + synergy, 18,
                     ui::EnergyColor(), {1050, 371});
      }
      ui::AddSizedButton(reward_layer_, "确认加入", cocos2d::Size(180, 50),
                         cocos2d::Vec2(1010, 320), [this, i, refresh]() {
                           if (pending_reward_ == static_cast<int>(i) &&
                               run_->TakeRewardCard(i)) {
                             SaveProgress();
                             pending_reward_ = -1;
                             refresh();
                           }
                         }, 24);
    }
    if (view != nullptr) {
      view->setPosition(x, 320.0f);
      reward_layer_->addChild(view);
    }
    ui::AddLabel(reward_layer_,
                 taken ? "已加入牌组" : any_taken ? "未选" :
                         pending ? "待确认" : tag,
                 ui::kSmallFontSize,
                 any_taken ? ui::MutedTextColor() :
                     recommended ? ui::TitleColor() : ui::TextColor(),
                 cocos2d::Vec2(x, 212.0f));
  }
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
