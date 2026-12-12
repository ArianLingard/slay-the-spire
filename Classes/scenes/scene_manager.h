// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_SCENE_MANAGER_H_
#define STS_SCENES_SCENE_MANAGER_H_

#include "cocos2d.h"

namespace sts::run {
class Run;
}  // namespace sts::run

namespace sts::scenes {

// Every top-level screen of the game.
enum class SceneId {
  kMainMenu,
  kCharacterSelect,
  kLevelMap,
  kGame,
  kSettings,
  kMultiplayer,
};

// Returns a new autoreleased scene for `id`. Never returns nullptr for a
// valid `id`.
cocos2d::Scene* CreateScene(SceneId id);

// Replaces the running scene with the scene for `id`, using a short fade.
void GoTo(SceneId id);

// The playthrough shared by the level map and battle scenes. It is created
// by StartNewRun() and owned by the scene manager; nullptr before the first
// run starts. Scenes must not keep the pointer past the next StartNewRun().
run::Run* CurrentRun();

// Discards the current run (if any) and starts a fresh one with a random
// seed.
void StartNewRun();

// Ends the director loop, which closes the window.
void QuitGame();

}  // namespace sts::scenes

#endif  // STS_SCENES_SCENE_MANAGER_H_
