// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/enemy_deck_scene.h"

#include <cstddef>
#include <new>
#include <string>

#include "cocos2d.h"
#include "sandbox/enemy_catalog.h"
#include "sandbox/enemy_deck.h"
#include "scenes/scene_manager.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kListX = 300.0f;
constexpr float kListFirstY = 540.0f;
constexpr float kListStepY = 76.0f;
constexpr float kDetailX = 900.0f;

constexpr float kMemberLeft = 590.0f;
constexpr float kMemberWidth = 620.0f;
constexpr float kMemberHeight = 80.0f;
constexpr float kMemberFirstY = 390.0f;
constexpr float kMemberStepY = 86.0f;

void AddMemberPanel(cocos2d::Node* parent, float y) {
  auto* panel = cocos2d::DrawNode::create();
  if (panel == nullptr) {
    return;
  }
  const float half = kMemberHeight / 2.0f;
  panel->drawSolidRect(cocos2d::Vec2(kMemberLeft, y - half),
                       cocos2d::Vec2(kMemberLeft + kMemberWidth, y + half),
                       cocos2d::Color4F(ui::ButtonDisabledColor()));
  panel->drawRect(cocos2d::Vec2(kMemberLeft, y - half),
                  cocos2d::Vec2(kMemberLeft + kMemberWidth, y + half),
                  cocos2d::Color4F(ui::ButtonBorderColor()));
  parent->addChild(panel, -1);
}

}  // namespace

EnemyDeckScene* EnemyDeckScene::Create() {
  auto* scene = new (std::nothrow) EnemyDeckScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool EnemyDeckScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "敌人卡组");
  ui::AddLeftLabel(this,
                   "用现有敌人组成的预设阵容，点击左侧卡组查看成员",
                   ui::kSmallFontSize, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, 612.0f));

  auto* divider = cocos2d::DrawNode::create();
  if (divider != nullptr) {
    divider->drawSegment(cocos2d::Vec2(540.0f, 120.0f),
                         cocos2d::Vec2(540.0f, 600.0f), 1.0f,
                         cocos2d::Color4F(ui::ButtonBorderColor()));
    addChild(divider, -1);
  }

  ui::AddSizedButton(this, "返回敌人图册", cocos2d::Size(240.0f, 56.0f),
                     cocos2d::Vec2(ui::kDesignWidth / 2.0f, 60.0f),
                     []() { GoTo(SceneId::kEnemyGallery); }, 26.0f);
  Rebuild();
  return true;
}

void EnemyDeckScene::Rebuild() {
  if (content_ != nullptr) {
    content_->removeFromParent();
  }
  content_ = cocos2d::Node::create();
  addChild(content_);

  const auto& decks = sandbox::EnemyDeckCatalog::Default().entries();
  if (decks.empty()) {
    ui::AddLabel(content_, "还没有敌人卡组", ui::kBodyFontSize,
                 ui::MutedTextColor(),
                 cocos2d::Vec2(ui::kDesignWidth / 2.0f, 350.0f));
    return;
  }
  if (selected_ < 0 || static_cast<std::size_t>(selected_) >= decks.size()) {
    selected_ = 0;
  }

  for (std::size_t i = 0; i < decks.size(); ++i) {
    const std::string name = decks[i].name;
    ui::AddSizedButton(
        content_, i == static_cast<std::size_t>(selected_) ? "【" + name + "】"
                                                           : name,
        cocos2d::Size(340.0f, 62.0f),
        cocos2d::Vec2(kListX, kListFirstY - kListStepY * static_cast<float>(i)),
        [this, i]() {
          selected_ = static_cast<int>(i);
          RequestRebuild();
        },
        26.0f);
  }

  BuildDetail(content_, selected_);
}

void EnemyDeckScene::BuildDetail(cocos2d::Node* parent, int index) {
  const auto& decks = sandbox::EnemyDeckCatalog::Default().entries();
  if (index < 0 || static_cast<std::size_t>(index) >= decks.size()) {
    return;
  }
  const sandbox::EnemyDeckEntry& deck = decks[static_cast<std::size_t>(index)];

  ui::AddLabel(parent, deck.name, 40.0f, ui::TitleColor(),
               cocos2d::Vec2(kDetailX, 560.0f));
  auto* description =
      ui::AddLabel(parent, deck.description, 22.0f, ui::MutedTextColor(),
                   cocos2d::Vec2(kDetailX, 505.0f));
  if (description != nullptr) {
    description->setMaxLineWidth(620.0f);
    description->setAlignment(cocos2d::TextHAlignment::CENTER);
  }

  const sandbox::EnemyCatalog& catalog = sandbox::EnemyCatalog::Default();
  int total_hp = 0;
  int members = 0;
  for (const std::string& enemy_id : deck.enemy_ids) {
    const sandbox::EnemyEntry* entry = catalog.Find(enemy_id);
    if (entry != nullptr) {
      total_hp += entry->spec.max_hp;
      ++members;
    }
  }
  ui::AddLabel(parent,
               "成员 " + std::to_string(members) + " 个 · 总生命 " +
                   std::to_string(total_hp),
               22.0f, ui::TextColor(), cocos2d::Vec2(kDetailX, 458.0f));

  int drawn = 0;
  for (const std::string& enemy_id : deck.enemy_ids) {
    const sandbox::EnemyEntry* entry = catalog.Find(enemy_id);
    if (entry == nullptr) {
      continue;
    }
    const float y = kMemberFirstY - kMemberStepY * static_cast<float>(drawn);
    AddMemberPanel(parent, y);
    ui::AddLeftLabel(parent,
                     std::to_string(drawn + 1) + ". " + entry->spec.name +
                         "  生命 " + std::to_string(entry->spec.max_hp),
                     22.0f, ui::TextColor(),
                     cocos2d::Vec2(kMemberLeft + 20.0f, y + 18.0f));
    auto* action = ui::AddLeftLabel(
        parent, sandbox::DescribeAction(entry->spec), 17.0f,
        ui::MutedTextColor(),
        cocos2d::Vec2(kMemberLeft + 20.0f, y - 18.0f));
    if (action != nullptr) {
      action->setMaxLineWidth(590.0f);
    }
    ++drawn;
  }
}

}  // namespace sts::scenes
