// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/main_menu_scene.h"

#include <new>

#include "cocos2d.h"
#include "scenes/scene_manager.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

MainMenuScene* MainMenuScene::Create() {
  auto* scene = new (std::nothrow) MainMenuScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool MainMenuScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  const float center_x = ui::kDesignWidth / 2.0f;
  ui::AddLabel(this, "尖塔余烬", ui::kTitleFontSize, ui::TitleColor(),
               cocos2d::Vec2(center_x, 580.0f));
  ui::AddLabel(this, "Spire Echoes", ui::kBodyFontSize, ui::MutedTextColor(),
               cocos2d::Vec2(center_x, 515.0f));

  constexpr float kFirstY = 455.0f;
  constexpr float kStepY = 62.0f;
  ui::AddButton(this, "开始单机游戏", cocos2d::Vec2(center_x, kFirstY),
                []() { GoTo(SceneId::kSinglePlayer); });
  ui::AddButton(this, "地图沙盒", cocos2d::Vec2(center_x, kFirstY - kStepY),
                []() { GoTo(SceneId::kSandbox); });
  ui::AddButton(this, "敌人图册",
                cocos2d::Vec2(center_x, kFirstY - 2 * kStepY),
                []() { GoTo(SceneId::kEnemyGallery); });
  ui::AddButton(this, "卡组图册",
                cocos2d::Vec2(center_x, kFirstY - 3 * kStepY),
                []() { GoTo(SceneId::kCardGallery); });
  ui::AddButton(this, "遗物图册",
                cocos2d::Vec2(center_x, kFirstY - 4 * kStepY),
                []() { GoTo(SceneId::kRelicGallery); });
  ui::AddButton(this, "双人联机",
                cocos2d::Vec2(center_x, kFirstY - 5 * kStepY),
                []() { GoTo(SceneId::kMultiplayer); });
  ui::AddButton(this, "退出游戏",
                cocos2d::Vec2(center_x, kFirstY - 6 * kStepY),
                []() { QuitGame(); });
  return true;
}

}  // namespace sts::scenes
