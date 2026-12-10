// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/multiplayer_scene.h"

#include <new>

#include "cocos2d.h"
#include "scenes/scene_manager.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

MultiplayerScene* MultiplayerScene::Create() {
  auto* scene = new (std::nothrow) MultiplayerScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool MultiplayerScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddPageHeader(this, "双人联机", "联机大厅（第一阶段占位页面）");
  ui::AddButton(this, "返回主菜单",
                cocos2d::Vec2(ui::kDesignWidth / 2.0f, 180.0f),
                []() { GoTo(SceneId::kMainMenu); });
  return true;
}

}  // namespace sts::scenes
