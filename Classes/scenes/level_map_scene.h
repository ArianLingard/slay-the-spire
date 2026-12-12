// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_LEVEL_MAP_SCENE_H_
#define STS_SCENES_LEVEL_MAP_SCENE_H_

#include "cocos2d.h"
#include "ui/map_viewport.h"

namespace sts::scenes {

// Shows the level map of the current run before and between battles. The
// player picks one of the available levels to enter its battle. Cleared
// levels are marked and levels that are not reachable yet are dimmed.
class LevelMapScene : public cocos2d::Scene {
 public:
  // Returns an autoreleased scene, or nullptr when there is no current run.
  static LevelMapScene* Create();

  LevelMapScene(const LevelMapScene&) = delete;
  LevelMapScene& operator=(const LevelMapScene&) = delete;

 private:
  LevelMapScene() = default;

  bool Init();

  // Zoom and position of the map; kept here because the viewport refers to
  // it for as long as the scene lives.
  ui::MapViewState view_state_;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_LEVEL_MAP_SCENE_H_
