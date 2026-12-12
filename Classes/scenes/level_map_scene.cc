// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/level_map_scene.h"

#include <algorithm>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "run/run.h"
#include "scenes/scene_manager.h"
#include "ui/menu_button.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kNodeWidth = 260.0f;
constexpr float kNodeHeight = 64.0f;
constexpr float kFirstColumnX = 260.0f;
constexpr float kColumnSpacing = 440.0f;
constexpr float kMapCenterY = 360.0f;
constexpr float kRowSpacing = 250.0f;

bool Contains(const std::vector<int>& ids, int id) {
  return std::find(ids.begin(), ids.end(), id) != ids.end();
}

std::string EnemyPreview(const run::LevelNode& node) {
  std::string text;
  for (const combat::EnemySpec& spec : node.enemies) {
    if (!text.empty()) {
      text += " / ";
    }
    text += spec.name + " " + std::to_string(spec.max_hp) + " 血";
  }
  return text;
}

}  // namespace

LevelMapScene* LevelMapScene::Create() {
  if (CurrentRun() == nullptr) {
    return nullptr;
  }
  auto* scene = new (std::nothrow) LevelMapScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool LevelMapScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  const std::shared_ptr<run::Run> run = CurrentRun();
  const combat::Hero& hero = run->hero();

  ui::AddBackground(this);
  const float center_x = ui::kDesignWidth / 2.0f;
  ui::AddLabel(this, "关卡地图", ui::kHeadingFontSize, ui::TitleColor(),
               cocos2d::Vec2(center_x, 660.0f));
  ui::AddLabel(this,
               hero.name() + "  生命 " + std::to_string(hero.hp()) + "/" +
                   std::to_string(hero.max_hp()) + "    牌组 " +
                   std::to_string(run->deck().total_cards()) + " 张",
               ui::kBodyFontSize, ui::MutedTextColor(),
               cocos2d::Vec2(center_x, 605.0f));

  // Lay the nodes out in one column per depth, spread vertically.
  std::map<int, std::vector<const run::LevelNode*>> columns;
  for (const run::LevelNode& node : run->map().nodes()) {
    columns[node.depth].push_back(&node);
  }
  std::map<int, cocos2d::Vec2> centers;
  for (const auto& [depth, nodes] : columns) {
    const float middle = (static_cast<float>(nodes.size()) - 1.0f) / 2.0f;
    for (std::size_t i = 0; i < nodes.size(); ++i) {
      centers[nodes[i]->id] = cocos2d::Vec2(
          kFirstColumnX + kColumnSpacing * depth,
          kMapCenterY + (middle - static_cast<float>(i)) * kRowSpacing);
    }
  }

  // Connections first, so the buttons are drawn on top of them.
  auto* lines = cocos2d::DrawNode::create();
  addChild(lines);
  const cocos2d::Color4F line_color(0.74f, 0.63f, 0.35f, 1.0f);
  for (const run::LevelNode& node : run->map().nodes()) {
    for (int next_id : node.next) {
      if (centers.count(next_id) == 0) {
        continue;
      }
      const cocos2d::Vec2 from = centers[node.id] +
                                 cocos2d::Vec2(kNodeWidth / 2.0f, 0.0f);
      const cocos2d::Vec2 to = centers[next_id] -
                               cocos2d::Vec2(kNodeWidth / 2.0f, 0.0f);
      lines->drawLine(from, to, line_color);
      lines->drawSolidCircle(to, 5.0f, 0.0f, 12, line_color);
    }
  }

  const bool choosing = run->state() == run::RunState::kChoosingLevel;
  for (const run::LevelNode& node : run->map().nodes()) {
    const bool cleared = Contains(run->cleared_levels(), node.id);
    const bool available =
        choosing && Contains(run->available_levels(), node.id);
    const int id = node.id;
    auto* button = ui::MenuButton::Create(
        node.title, cocos2d::Size(kNodeWidth, kNodeHeight), [id]() {
          const std::shared_ptr<run::Run> current = CurrentRun();
          if (current != nullptr && current->EnterLevel(id) != nullptr) {
            GoTo(SceneId::kGame);
          }
        });
    if (button == nullptr) {
      continue;
    }
    button->setPosition(centers[node.id]);
    button->SetEnabled(available);
    addChild(button, 1);
    ui::AddLabel(this, (cleared ? "已通过：" : "") + EnemyPreview(node),
                 ui::kSmallFontSize,
                 available ? ui::TextColor() : ui::MutedTextColor(),
                 centers[node.id] - cocos2d::Vec2(0.0f, 52.0f));
  }

  if (choosing) {
    ui::AddLabel(this, "请选择一个可进入的关卡", ui::kBodyFontSize,
                 ui::TitleColor(),
                 cocos2d::Vec2(center_x, 125.0f));
  }
  ui::AddButton(this, "返回主菜单",
                cocos2d::Vec2(center_x, 60.0f),
                []() { GoTo(SceneId::kMainMenu); });
  return true;
}

}  // namespace sts::scenes
