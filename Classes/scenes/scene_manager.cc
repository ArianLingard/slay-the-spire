// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/scene_manager.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <random>

#include "cocos2d.h"
#include "run/run.h"
#include "scenes/card_gallery_scene.h"
#include "scenes/character_select_scene.h"
#include "scenes/custom_deck_scene.h"
#include "scenes/custom_hero_scene.h"
#include "scenes/deck_scene.h"
#include "scenes/enemy_gallery_scene.h"
#include "scenes/game_scene.h"
#include "scenes/level_map_scene.h"
#include "scenes/main_menu_scene.h"
#include "scenes/map_editor_scene.h"
#include "scenes/map_select_scene.h"
#include "scenes/multiplayer_scene.h"
#include "scenes/node_editor_scene.h"
#include "scenes/relic_gallery_scene.h"
#include "scenes/sandbox_scene.h"
#include "scenes/settings_scene.h"
#include "scenes/session.h"
#include "scenes/shop_scene.h"
#include "ui/menu_button.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kFadeSeconds = 0.25f;

std::string SavePath() {
  return cocos2d::FileUtils::getInstance()->getWritablePath() + "single_player.sav";
}

struct SaveSlot {
  std::string data;
  bool write_failed = false;
};

SaveSlot& Slot() {
  static SaveSlot slot = [] {
    auto* files = cocos2d::FileUtils::getInstance();
    const auto path = SavePath();
    return SaveSlot{files->isFileExist(path) ? files->getStringFromFile(path) : ""};
  }();
  return slot;
}

// The holder is allocated once and never freed, so no destructor runs at
// exit (static storage must be trivially destructible).
std::shared_ptr<run::Run>& CurrentRunHolder() {
  static auto* holder = new std::shared_ptr<run::Run>();
  return *holder;
}

cocos2d::Scene* SinglePlayerMenu() {
  auto* scene = cocos2d::Scene::create();
  ui::AddBackground(scene);
  ui::AddHeading(scene, "单机游戏");
  const float x = ui::kDesignWidth / 2;
  auto saved = run::Run::Restore(Slot().data, std::random_device{}());
  ui::AddButton(scene, "新游戏", {x, 485},
                [] { GoTo(SceneId::kCharacterSelect); });
  auto* resume = ui::AddButton(scene, "继续之前游戏", {x, 385}, [saved] {
    if (!saved) return;
    CurrentRunHolder() = saved;
    if (saved->hero_slot() >= 0) {
      SetSelectedHeroSlot(saved->hero_slot());
    } else {
      SetSelectedHero(saved->hero_template());
    }
    GoTo(SceneId::kLevelMap);
  });
  if (resume) resume->SetEnabled(saved != nullptr);
  std::string info = "暂无可继续的游戏";
  if (saved) {
    info = ui::Shorten(saved->hero().name(), 12) + "   ·   " +
           ui::Shorten(saved->map().name(), 16) + "   ·   已通过 " +
           std::to_string(saved->cleared_levels().size()) + " 关";
  } else if (!Slot().data.empty() && Slot().data != "FINISHED\n") {
    info = "存档无法读取，请检查存档文件";
  }
  ui::AddLabel(scene, info, 24, ui::TextColor(), {x, 305});
  if (Slot().write_failed || saved) {
    ui::AddLabel(scene, Slot().write_failed ? "写入失败，最新进度仅本次运行有效" :
                 "新游戏选定地图后会替换当前存档", 20, ui::WarningColor(), {x, 255});
  }
  ui::AddButton(scene, "返回主菜单", {x, 100}, [] { GoTo(SceneId::kMainMenu); });
  return scene;
}

}  // namespace

void SaveProgress(int pending) {
  auto current = CurrentRun();
  // Keep the pre-battle checkpoint intact while a fight is in progress.
  if (!current || current->state() == run::RunState::kInBattle) return;
  const auto data = current->state() == run::RunState::kChoosingLevel
                        ? current->Checkpoint(pending) : std::string("FINISHED\n");
  if (data.empty()) return;
  auto& slot = Slot();
  if (slot.data == data && !slot.write_failed) return;
  slot.data = data;
  slot.write_failed = true;
  const auto path = std::filesystem::u8path(SavePath());
  auto temp = path;
  temp += ".tmp";
  std::ofstream file(temp, std::ios::binary | std::ios::trunc);
  file << data;
  file.close();
  if (!file) return;
  std::error_code error;
  std::filesystem::rename(temp, path, error);
  slot.write_failed = static_cast<bool>(error);
}

cocos2d::Scene* CreateScene(SceneId id) {
  switch (id) {
    case SceneId::kMainMenu:
      return MainMenuScene::Create();
    case SceneId::kSinglePlayer:
      return SinglePlayerMenu();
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
    case SceneId::kCardGallery:
      return CardGalleryScene::Create();
    case SceneId::kRelicGallery:
      return RelicGalleryScene::Create();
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
  if (id == SceneId::kLevelMap || id == SceneId::kMainMenu) SaveProgress();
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
