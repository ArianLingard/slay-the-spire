// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/map_select_scene.h"

#include <algorithm>
#include <new>
#include <string>

#include "cocos2d.h"
#include "coop/coop_game.h"
#include "sandbox/map_library.h"
#include "scenes/lan_room.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr std::size_t kRowsPerPage = 5;
constexpr float kFirstRowY = 540.0f;
constexpr float kRowStepY = 78.0f;

}  // namespace

MapSelectScene* MapSelectScene::Create() {
  auto* scene = new (std::nothrow) MapSelectScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

MapSelectScene* MapSelectScene::CreateCoop() {
  auto* scene = new (std::nothrow) MapSelectScene();
  if (scene != nullptr && scene->InitCoop()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool MapSelectScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "选择地图");
  ui::AddSizedButton(this, "第一章 · 烬河渡口", {320, 54}, {994, 610}, []() {
    StartNewRun(SelectedHero(), sandbox::MapLibrary::CreateChapter());
    GoTo(SceneId::kLevelMap);
  }, 24);
  ui::AddLeftLabel(this, "右侧进入主线，下方选择自定义地图",
                   ui::kSmallFontSize, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, 610.0f));
  ui::AddSizedButton(this, "返回", cocos2d::Size(240.0f, 56.0f),
                     cocos2d::Vec2(ui::kDesignWidth / 2.0f, 60.0f),
                     []() { GoTo(SceneId::kCharacterSelect); }, 26.0f);
  Rebuild();
  return true;
}

bool MapSelectScene::InitCoop() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  coop_ = true;
  room_ = ActiveCoopRoom();
  if (room_ == nullptr) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "选择地图");
  ui::AddSizedButton(this, "第一章 · 烬河渡口", {320, 54}, {994, 610}, [this]() {
    if (!closing_ && room_->SelectMap(sandbox::MapLibrary::CreateChapter())) {
      closing_ = true;
      cocos2d::Director::getInstance()->popScene();
    }
  }, 24);
  ui::AddLeftLabel(this, "房主选择右侧主线或下方自定义地图",
                   ui::kSmallFontSize, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, 610.0f));
  Rebuild();
  schedule([this](float dt) { update(dt); }, 0.05f, "coop_map_select_poll");
  return true;
}

void MapSelectScene::update(float /*dt*/) {
  if (!coop_ || room_ == nullptr || closing_) {
    return;
  }
  if (room_->can_retry() || room_->idle()) {
    closing_ = true;
    cocos2d::Director::getInstance()->popScene();
    return;
  }
  if (room_->match().phase() != coop::GamePhase::kMapSelect) {
    closing_ = true;
    cocos2d::Director::getInstance()->popScene();
  }
}

void MapSelectScene::Rebuild() {
  if (content_ != nullptr) {
    content_->removeFromParent();
  }
  content_ = cocos2d::Node::create();
  addChild(content_);

  const auto& maps = Maps().maps();
  const std::size_t pages =
      std::max<std::size_t>(1, (maps.size() + kRowsPerPage - 1) / kRowsPerPage);
  page_ = std::min(page_, pages - 1);

  if (maps.empty()) {
    ui::AddLabel(content_, "沙盒暂无地图，可直接进入第一章",
                 ui::kBodyFontSize, ui::WarningColor(),
                 cocos2d::Vec2(ui::kDesignWidth / 2.0f, 400.0f));
  }
  for (std::size_t row = 0; row < kRowsPerPage; ++row) {
    const std::size_t index = page_ * kRowsPerPage + row;
    if (index >= maps.size()) {
      break;
    }
    const sandbox::MapDef& map = maps[index];
    const int id = map.id();
    const std::string problem = map.PlayProblem();
    const float y = kFirstRowY - kRowStepY * static_cast<float>(row);
    auto* button = ui::AddSizedButton(
        content_,
        ui::Shorten(map.name(), 12) + "（" +
            std::to_string(map.nodes().size()) + " 个关卡）",
        cocos2d::Size(520.0f, 60.0f), cocos2d::Vec2(400.0f, y),
        [this, id]() {
          const sandbox::MapDef* chosen = Maps().Find(id);
          if (chosen == nullptr || !chosen->PlayProblem().empty()) {
            return;
          }
          if (coop_) {
            if (room_ != nullptr && room_->SelectMap(*chosen)) {
              closing_ = true;
              cocos2d::Director::getInstance()->popScene();
            }
            return;
          }
          StartNewRun(SelectedHero(), *chosen);
          GoTo(SceneId::kLevelMap);
        },
        26.0f);
    if (button != nullptr) {
      button->SetEnabled(problem.empty());
    }
    if (!problem.empty()) {
      ui::AddLeftLabel(content_, "不可游玩：" + problem, ui::kSmallFontSize,
                       ui::WarningColor(), cocos2d::Vec2(680.0f, y));
    }
  }

  if (pages > 1) {
    const float y = 150.0f;
    ui::AddSizedButton(content_, "上一页", cocos2d::Size(180.0f, 48.0f),
                       cocos2d::Vec2(400.0f, y),
                       [this]() {
                         if (page_ > 0) {
                           --page_;
                           RequestRebuild();
                         }
                       },
                       24.0f);
    ui::AddSizedButton(content_, "下一页", cocos2d::Size(180.0f, 48.0f),
                       cocos2d::Vec2(880.0f, y),
                       [this, pages]() {
                         if (page_ + 1 < pages) {
                           ++page_;
                           RequestRebuild();
                         }
                       },
                       24.0f);
    ui::AddLabel(content_,
                 "第 " + std::to_string(page_ + 1) + "/" +
                     std::to_string(pages) + " 页",
                 ui::kBodyFontSize, ui::MutedTextColor(),
                 cocos2d::Vec2(640.0f, y));
  }
}

}  // namespace sts::scenes
