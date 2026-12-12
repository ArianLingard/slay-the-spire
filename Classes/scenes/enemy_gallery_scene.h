// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_ENEMY_GALLERY_SCENE_H_
#define STS_SCENES_ENEMY_GALLERY_SCENE_H_

#include <cstddef>

#include "cocos2d.h"
#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

// The enemy gallery: a list of every enemy in the catalog; clicking one
// shows its health bar and how it acts.
class EnemyGalleryScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static EnemyGalleryScene* Create();

 private:
  EnemyGalleryScene() = default;

  bool Init();
  void Rebuild() override;

  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  std::size_t selected_ = 0;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_ENEMY_GALLERY_SCENE_H_
