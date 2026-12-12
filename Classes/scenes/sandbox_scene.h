// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_SANDBOX_SCENE_H_
#define STS_SCENES_SANDBOX_SCENE_H_

#include <cstddef>

#include "cocos2d.h"
#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

// The map sandbox: lists the maps and lets the player add a map, delete one
// or open one in the map editor. Deleting asks for a second click.
class SandboxScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static SandboxScene* Create();

 private:
  SandboxScene() = default;

  bool Init();
  void Rebuild() override;

  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  std::size_t page_ = 0;
  int pending_delete_id_ = -1;  // The map whose delete awaits confirmation.
};

}  // namespace sts::scenes

#endif  // STS_SCENES_SANDBOX_SCENE_H_
