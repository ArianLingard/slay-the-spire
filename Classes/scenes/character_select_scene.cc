// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/character_select_scene.h"

#include <new>

#include "cocos2d.h"
#include "scenes/scene_manager.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

CharacterSelectScene* CharacterSelectScene::Create() {
  auto* scene = new (std::nothrow) CharacterSelectScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool CharacterSelectScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddPageHeader(this, "选择角色", "角色：战士（生命 30，能量 3）");
  const float center_x = ui::kDesignWidth / 2.0f;
  ui::AddButton(this, "进入游戏", cocos2d::Vec2(center_x, 260.0f),
                []() {
                  StartNewRun();
                  GoTo(SceneId::kLevelMap);
                });
  ui::AddButton(this, "返回主菜单", cocos2d::Vec2(center_x, 180.0f),
                []() { GoTo(SceneId::kMainMenu); });
  return true;
}

}  // namespace sts::scenes
