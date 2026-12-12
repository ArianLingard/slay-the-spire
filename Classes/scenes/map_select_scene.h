// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_MAP_SELECT_SCENE_H_
#define STS_SCENES_MAP_SELECT_SCENE_H_

#include <cstddef>

#include "cocos2d.h"
#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

// Lists the sandbox maps; picking a playable one starts a run on it with the
// hero chosen before. Maps that cannot be played are shown dimmed with the
// reason.
class MapSelectScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static MapSelectScene* Create();

 private:
  MapSelectScene() = default;

  bool Init();
  void Rebuild() override;

  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  std::size_t page_ = 0;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_MAP_SELECT_SCENE_H_
