// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_SETTINGS_SCENE_H_
#define STS_SCENES_SETTINGS_SCENE_H_

#include "cocos2d.h"

namespace sts::scenes {

// Placeholder for the settings page.
class SettingsScene : public cocos2d::Scene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static SettingsScene* Create();

  SettingsScene(const SettingsScene&) = delete;
  SettingsScene& operator=(const SettingsScene&) = delete;

 private:
  SettingsScene() = default;

  bool Init();
};

}  // namespace sts::scenes

#endif  // STS_SCENES_SETTINGS_SCENE_H_
