// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/game_scene.h"

#include <new>

#include "cocos2d.h"
#include "scenes/scene_manager.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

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
  ui::AddPageHeader(this, "战斗场景", "游戏场景（第一阶段占位页面）");
  ui::AddButton(this, "返回主菜单",
                cocos2d::Vec2(ui::kDesignWidth / 2.0f, 180.0f),
                []() { GoTo(SceneId::kMainMenu); });
  return true;
}

}  // namespace sts::scenes
