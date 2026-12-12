// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/level_map_scene.h"

#include <algorithm>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "run/run.h"
#include "sandbox/enemy_catalog.h"
#include "scenes/map_layout.h"
#include "scenes/scene_manager.h"
#include "ui/menu_button.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kNodeWidth = 260.0f;
constexpr float kNodeHeight = 64.0f;

bool Contains(const std::vector<int>& ids, int id) {
  return std::find(ids.begin(), ids.end(), id) != ids.end();
}

// The line under a level: its enemies, or what the placeholder level is.
std::string Preview(const sandbox::NodeDef& node) {
  if (!sandbox::IsBattleType(node.type)) {
    std::string text = sandbox::LevelTypeName(node.type);
    if (node.type == sandbox::LevelType::kChest) {
      text += "：" + std::string(sandbox::ChestTemplateName(node.chest));
    }
    return text + "（暂未实现，点击直接通过）";
  }
  std::string text = sandbox::LevelTypeName(node.type);
  text += "：";
  bool first = true;
  for (const std::string& id : node.enemy_ids) {
    const sandbox::EnemyEntry* entry =
        sandbox::EnemyCatalog::Default().Find(id);
    if (entry == nullptr) {
      continue;
    }
    text += (first ? "" : " / ") + entry->spec.name + " " +
            std::to_string(entry->spec.max_hp) + " 血";
    first = false;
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
  const sandbox::MapDef& map = run->map();

  ui::AddBackground(this);
  const float center_x = ui::kDesignWidth / 2.0f;
  ui::AddLabel(this, "关卡地图：" + ui::Shorten(map.name(), 12),
               ui::kHeadingFontSize - 6.0f, ui::TitleColor(),
               cocos2d::Vec2(center_x, 660.0f));
  ui::AddLabel(this,
               hero.name() + "  生命 " + std::to_string(hero.hp()) + "/" +
                   std::to_string(hero.max_hp()) + "    牌组 " +
                   std::to_string(run->deck().total_cards()) + " 张",
               ui::kBodyFontSize, ui::MutedTextColor(),
               cocos2d::Vec2(center_x, 605.0f));

  const std::vector<NodePlacement> placements = LayoutMap(
      map, cocos2d::Rect(120.0f, 200.0f, 1040.0f, 360.0f), 440.0f, 250.0f);
  auto find_center = [&placements](int id) {
    for (const NodePlacement& placement : placements) {
      if (placement.id == id) {
        return placement.center;
      }
    }
    return cocos2d::Vec2::ZERO;
  };

  // Connections first, so the buttons are drawn on top of them.
  auto* lines = cocos2d::DrawNode::create();
  addChild(lines);
  const cocos2d::Color4F line_color(0.74f, 0.63f, 0.35f, 1.0f);
  for (const sandbox::NodeDef& node : map.nodes()) {
    for (int next_id : node.next) {
      const cocos2d::Vec2 from =
          find_center(node.id) + cocos2d::Vec2(kNodeWidth / 2.0f, 0.0f);
      const cocos2d::Vec2 to =
          find_center(next_id) - cocos2d::Vec2(kNodeWidth / 2.0f, 0.0f);
      lines->drawLine(from, to, line_color);
      lines->drawSolidCircle(to, 5.0f, 0.0f, 12, line_color);
    }
  }

  const bool choosing = run->state() == run::RunState::kChoosingLevel;
  for (const NodePlacement& placement : placements) {
    const sandbox::NodeDef* node = map.Find(placement.id);
    if (node == nullptr) {
      continue;
    }
    const int id = node->id;
    const bool cleared = Contains(run->cleared_levels(), id);
    const bool available =
        choosing && Contains(run->available_levels(), id);
    auto* button = ui::MenuButton::Create(
        ui::Shorten(node->title, 8), cocos2d::Size(kNodeWidth, kNodeHeight),
        [id]() {
          const std::shared_ptr<run::Run> current = CurrentRun();
          if (current == nullptr) {
            return;
          }
          if (current->EnterLevel(id) != nullptr) {
            GoTo(SceneId::kGame);
          } else if (current->PassLevel(id)) {
            GoTo(SceneId::kLevelMap);  // Show the updated map.
          }
        },
        28.0f);
    if (button == nullptr) {
      continue;
    }
    button->setPosition(placement.center);
    button->SetEnabled(available);
    addChild(button, 1);
    ui::AddLabel(this, (cleared ? "已通过：" : "") + Preview(*node),
                 ui::kSmallFontSize,
                 available ? ui::TextColor() : ui::MutedTextColor(),
                 placement.center - cocos2d::Vec2(0.0f, 52.0f));
  }

  if (choosing) {
    ui::AddLabel(this, "请选择一个可进入的关卡", ui::kBodyFontSize,
                 ui::TitleColor(), cocos2d::Vec2(center_x, 125.0f));
  } else if (run->state() == run::RunState::kWon) {
    ui::AddLabel(this, "通关！", ui::kHeadingFontSize, ui::TitleColor(),
                 cocos2d::Vec2(center_x, 125.0f));
    ui::AddSizedButton(this, "重新开始", cocos2d::Size(220.0f, 52.0f),
                       cocos2d::Vec2(950.0f, 60.0f),
                       [run]() {
                         StartNewRun(run->hero_slot(), run->map());
                         GoTo(SceneId::kLevelMap);
                       },
                       24.0f);
  }
  ui::AddSizedButton(this, "返回主菜单", cocos2d::Size(240.0f, 52.0f),
                     cocos2d::Vec2(center_x, 60.0f),
                     []() { GoTo(SceneId::kMainMenu); }, 24.0f);
  return true;
}

}  // namespace sts::scenes
