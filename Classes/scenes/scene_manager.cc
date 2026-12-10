// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/scene_manager.h"

#include "cocos2d.h"
#include "scenes/character_select_scene.h"
#include "scenes/game_scene.h"
#include "scenes/main_menu_scene.h"
#include "scenes/multiplayer_scene.h"
#include "scenes/settings_scene.h"

namespace sts::scenes {

namespace {

constexpr float kFadeSeconds = 0.25f;

}  // namespace

cocos2d::Scene* CreateScene(SceneId id) {
  switch (id) {
    case SceneId::kMainMenu:
      return MainMenuScene::Create();
    case SceneId::kCharacterSelect:
      return CharacterSelectScene::Create();
    case SceneId::kGame:
      return GameScene::Create();
    case SceneId::kSettings:
      return SettingsScene::Create();
    case SceneId::kMultiplayer:
      return MultiplayerScene::Create();
  }
  return nullptr;
}

void GoTo(SceneId id) {
  cocos2d::Scene* scene = CreateScene(id);
  if (scene == nullptr) {
    return;
  }
  cocos2d::Director::getInstance()->replaceScene(
      cocos2d::TransitionFade::create(kFadeSeconds, scene));
}

void QuitGame() { cocos2d::Director::getInstance()->end(); }

}  // namespace sts::scenes
