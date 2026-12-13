// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/scene_manager.h"

#include <memory>
#include <random>

#include "cocos2d.h"
#include "run/run.h"
#include "scenes/card_gallery_scene.h"
#include "scenes/character_select_scene.h"
#include "scenes/custom_deck_scene.h"
#include "scenes/custom_hero_scene.h"
#include "scenes/deck_scene.h"
#include "scenes/enemy_deck_scene.h"
#include "scenes/enemy_gallery_scene.h"
#include "scenes/game_scene.h"
#include "scenes/level_map_scene.h"
#include "scenes/main_menu_scene.h"
#include "scenes/map_editor_scene.h"
#include "scenes/map_select_scene.h"
#include "scenes/multiplayer_scene.h"
#include "scenes/node_editor_scene.h"
#include "scenes/sandbox_scene.h"
#include "scenes/settings_scene.h"
#include "scenes/shop_scene.h"

namespace sts::scenes {

namespace {

constexpr float kFadeSeconds = 0.25f;

// The holder is allocated once and never freed, so no destructor runs at
// exit (static storage must be trivially destructible).
std::shared_ptr<run::Run>& CurrentRunHolder() {
  static auto* holder = new std::shared_ptr<run::Run>();
  return *holder;
}

}  // namespace

cocos2d::Scene* CreateScene(SceneId id) {
  switch (id) {
    case SceneId::kMainMenu:
      return MainMenuScene::Create();
    case SceneId::kCharacterSelect:
      return CharacterSelectScene::Create();
    case SceneId::kCustomHero:
      return CustomHeroScene::Create();
    case SceneId::kMapSelect:
      return MapSelectScene::Create();
    case SceneId::kLevelMap:
      return LevelMapScene::Create();
    case SceneId::kSandbox:
      return SandboxScene::Create();
    case SceneId::kMapEditor:
      return MapEditorScene::Create();
    case SceneId::kNodeEditor:
      return NodeEditorScene::Create();
    case SceneId::kEnemyGallery:
      return EnemyGalleryScene::Create();
    case SceneId::kEnemyDecks:
      return EnemyDeckScene::Create();
    case SceneId::kCardGallery:
      return CardGalleryScene::Create();
    case SceneId::kDecks:
      return DeckScene::Create();
    case SceneId::kCustomDeck:
      return CustomDeckScene::Create();
    case SceneId::kGame:
      return GameScene::Create();
    case SceneId::kShop:
      return ShopScene::Create();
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

std::shared_ptr<run::Run> CurrentRun() { return CurrentRunHolder(); }

void StartNewRun(int hero_slot, const sandbox::MapDef& map) {
  StartNewRun(run::HeroForSlot(hero_slot), map);
}

void StartNewRun(const run::HeroTemplate& hero, const sandbox::MapDef& map) {
  std::random_device random_device;
  CurrentRunHolder() =
      std::make_shared<run::Run>(random_device(), hero, map);
}

void QuitGame() { cocos2d::Director::getInstance()->end(); }

}  // namespace sts::scenes
