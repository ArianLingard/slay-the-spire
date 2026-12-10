// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_MAIN_MENU_SCENE_H_
#define STS_SCENES_MAIN_MENU_SCENE_H_

#include "cocos2d.h"

namespace sts::scenes {

// The title screen with entry points to every other scene.
class MainMenuScene : public cocos2d::Scene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static MainMenuScene* Create();

  MainMenuScene(const MainMenuScene&) = delete;
  MainMenuScene& operator=(const MainMenuScene&) = delete;

 private:
  MainMenuScene() = default;

  bool Init();
};

}  // namespace sts::scenes

#endif  // STS_SCENES_MAIN_MENU_SCENE_H_
