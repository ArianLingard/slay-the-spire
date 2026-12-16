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
#include "scenes/map_layout.h"
#include "scenes/scene_manager.h"
#include "ui/map_viewport.h"
#include "ui/menu_button.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kNodeWidth = 200.0f;
constexpr float kNodeHeight = 60.0f;

bool Contains(const std::vector<int>& ids, int id) {
  return std::find(ids.begin(), ids.end(), id) != ids.end();
}

// 开箱和存档已经完成，这个场景只显示结果
void ShowChestReward(const run::ChestReward& reward, const run::Run& current) {
  auto* scene = cocos2d::Scene::create();
  if (!scene) {
    GoTo(SceneId::kLevelMap);
    return;
  }
  ui::AddBackground(scene);
  const float x = ui::kDesignWidth / 2;
  using sandbox::ChestTemplate;
  const auto accent = reward.type == ChestTemplate::kGolden ? ui::TitleColor()
      : reward.type == ChestTemplate::kIron ? cocos2d::Color4B(145, 201, 255, 255)
                                            : cocos2d::Color4B(236, 177, 127, 255);
  ui::AddLabel(scene, sandbox::ChestTemplateName(reward.type), 48, accent,
               {x, 615});
  ui::AddLabel(scene, "金币 +" + std::to_string(reward.gold) + "    当前 " +
               std::to_string(current.gold()), 30, ui::TitleColor(), {x, 525});
  auto* card = cocos2d::LayerColor::create({32, 36, 55, 255}, 650, 238);
  card->setPosition(x - 325, 238);
  scene->addChild(card);
  card->addChild(cocos2d::LayerColor::create(accent, 650, 4));
  if (reward.relic) {
    const auto& info = *reward.relic;
    using combat::RelicRarity;
    const std::string rank = info.rarity == RelicRarity::kLegendary ? "传说"
                           : info.rarity == RelicRarity::kRare ? "稀有" : "普通";
    ui::AddLabel(card, rank + "遗物 · 已装备", 22, accent, {325, 191});
    ui::AddLabel(card, info.name, 38, ui::TextColor(), {325, 130});
    ui::AddLabel(card, info.description, 23, ui::TextColor(), {325, 62});
  } else {
    ui::AddLabel(card, reward.pool_empty ? "本局已集齐全部掉落遗物"
                                         : "这只宝箱里只有金币",
                 27, ui::TextColor(), {325, 119});
  }
  const bool won = current.state() == run::RunState::kWon;
  ui::AddButton(scene, won ? "查看通关结果" : "返回地图", {x, 135},
                []() { GoTo(SceneId::kLevelMap); });
  cocos2d::Director::getInstance()->replaceScene(scene);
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
                   std::to_string(hero.max_hp()) + "    金币 " +
                   std::to_string(run->gold()) + "    牌组 " +
                   std::to_string(run->deck().total_cards()) + " 张",
               ui::kBodyFontSize, ui::MutedTextColor(),
               cocos2d::Vec2(center_x, 605.0f));

  // The map is laid out at its natural size inside a viewport that the
  // player can zoom (wheel, buttons) and pan (drag, arrow keys).
  const cocos2d::Size node_size(kNodeWidth, kNodeHeight);
  const MapLayout layout = LayoutMap(map, node_size, 90.0f, 50.0f);
  auto* viewport = ui::MapViewport::Create(
      cocos2d::Rect(40.0f, 170.0f, 1200.0f, 420.0f), layout.size,
      &view_state_);
  if (viewport == nullptr) {
    return false;
  }
  addChild(viewport);
  cocos2d::Node* canvas = viewport->content();

  auto find_center = [&layout](int id) {
    for (const NodePlacement& placement : layout.placements) {
      if (placement.id == id) {
        return placement.center;
      }
    }
    return cocos2d::Vec2::ZERO;
  };

  // Connections first, so the buttons are drawn on top of them.
  auto* lines = cocos2d::DrawNode::create();
  canvas->addChild(lines);
  const cocos2d::Color4F line_color(0.74f, 0.63f, 0.35f, 1.0f);
  const cocos2d::Vec2 half_width(kNodeWidth / 2.0f, 0.0f);
  auto draw_edge = [&](const cocos2d::Vec2& from, const cocos2d::Vec2& to) {
    lines->drawLine(from + half_width, to - half_width, line_color);
    lines->drawSolidCircle(to - half_width, 5.0f, 0.0f, 12, line_color);
  };
  for (int id : map.FirstLayer()) {
    draw_edge(layout.start_center, find_center(id));
  }
  for (const sandbox::NodeDef& node : map.nodes()) {
    for (int next_id : node.next) {
      draw_edge(find_center(node.id), find_center(next_id));
    }
  }

  // The start is the entry in front of the first layer; it is not a level.
  auto* start = ui::AddSizedButton(canvas, "起点", node_size,
                                   layout.start_center, []() {}, 28.0f);
  if (start != nullptr) {
    start->SetEnabled(false);
  }

  const bool choosing = run->state() == run::RunState::kChoosingLevel;
  const bool preview = run->state() == run::RunState::kInBattle;
  for (const NodePlacement& placement : layout.placements) {
    const sandbox::NodeDef* node = map.Find(placement.id);
    if (node == nullptr) {
      continue;
    }
    const int id = node->id;
    const bool here = preview && id == run->current_level();
    const bool cleared = Contains(run->cleared_levels(), id);
    const bool available =
        choosing && Contains(run->available_levels(), id);
    const bool marked = available && (id == run->resume_level() ||
        (run->resume_level() < 0 && run->available_levels().size() == 1));
    auto* button = ui::AddSizedButton(
        canvas, ui::Shorten(node->title, 8), node_size, placement.center,
        [id]() {
          const std::shared_ptr<run::Run> current = CurrentRun();
          if (current == nullptr) {
            return;
          }
          const auto* target = current->map().Find(id);
          if (target && target->type == sandbox::LevelType::kChest) {
            if (auto reward = current->OpenChest(id)) {
              SaveProgress();
              ShowChestReward(*reward, *current);
            }
            return;
          }
          SaveProgress(id);
          if (current->EnterLevel(id) != nullptr) {
            GoTo(SceneId::kGame);
          } else if (current->EnterShop(id)) {
            GoTo(SceneId::kShop);
          } else if (current->PassLevel(id)) {
            GoTo(SceneId::kLevelMap);  // Show the updated map.
          }
        },
        26.0f);
    if (button == nullptr) {
      continue;
    }
    button->SetEnabled(available);
    // Only the level's name and kind; the enemies stay a surprise.
    ui::AddLabel(canvas,
                 std::string(sandbox::LevelTypeName(node->type)) +
                     (here ? "（当前战斗）" : marked ? "（当前关卡）" :
                      cleared ? "（已通过）" : available && run->resume_level() < 0
                          ? "（可进入）" : ""),
                 18.0f, (here || marked) ? ui::TitleColor() :
                     (available ? ui::TextColor() : ui::MutedTextColor()),
                 placement.center - cocos2d::Vec2(0.0f, 44.0f));
  }

  if (preview) {
    const auto* level = map.Find(run->current_level());
    if (level != nullptr) {
      ui::AddLabel(this, "当前战斗：" + ui::Shorten(level->title, 16),
                   ui::kBodyFontSize, ui::TitleColor(),
                   cocos2d::Vec2(center_x, 125.0f));
    }
    ui::AddSizedButton(this, "返回对局", cocos2d::Size(240, 52),
                       cocos2d::Vec2(center_x, 60), []() {
                         cocos2d::Director::getInstance()->popScene();
                       }, 24);
    return true;
  }
  if (choosing && run->AtShopStop()) {
    ui::AddLabel(this, "点击商店可再次进入，点击「下一关」结束购物", 24,
                 ui::TitleColor(), cocos2d::Vec2(center_x, 125));
    ui::AddSizedButton(this, "下一关", {220, 52}, {950, 60}, [run]() {
      if (run->AdvanceShop()) GoTo(SceneId::kLevelMap);
    }, 24);
  } else if (choosing) {
    const auto* pending = map.Find(run->resume_level());
    const auto* next = map.Find(run->available_levels().front());
    const std::string hint = pending
        ? "当前关卡：第 " + std::to_string(pending->layer) + " 层 · " +
              ui::Shorten(pending->title, 16)
        : "第 " + std::to_string(next->layer) + " 层 · 请选择可进入的关卡";
    ui::AddLabel(this, hint, ui::kBodyFontSize,
                 ui::TitleColor(), cocos2d::Vec2(center_x, 125.0f));
  } else if (run->state() == run::RunState::kWon) {
    ui::AddLabel(this, "通关！", ui::kHeadingFontSize, ui::TitleColor(),
                 cocos2d::Vec2(center_x, 125.0f));
    ui::AddSizedButton(this, "重新开始", cocos2d::Size(220.0f, 52.0f),
                       cocos2d::Vec2(950.0f, 60.0f),
                       [run]() {
                         StartNewRun(run->hero_template(), run->map());
                         GoTo(SceneId::kLevelMap);
                       },
                       24.0f);
  }
  ui::AddSizedButton(this, "返回主菜单",
                     cocos2d::Size(240.0f, 52.0f),
                     cocos2d::Vec2(center_x, 60.0f),
                     []() { GoTo(SceneId::kMainMenu); }, 24.0f);
  return true;
}

}  // namespace sts::scenes
