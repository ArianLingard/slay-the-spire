// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_RELIC_GALLERY_SCENE_H_
#define STS_SCENES_RELIC_GALLERY_SCENE_H_

#include <cstddef>
#include <vector>

#include "cocos2d.h"
#include "combat/relic.h"
#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

// 遗物图册：列出全部初始遗物和掉落遗物，点击查看分类、稀有度与效果。
class RelicGalleryScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static RelicGalleryScene* Create();

 private:
  RelicGalleryScene() = default;

  bool Init();
  void Rebuild() override;

  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  std::vector<combat::RelicInfo> relics_;
  std::size_t selected_ = 0;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_RELIC_GALLERY_SCENE_H_
