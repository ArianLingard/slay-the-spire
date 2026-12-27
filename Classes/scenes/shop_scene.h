// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_SHOP_SCENE_H_
#define STS_SCENES_SHOP_SCENE_H_

#include <string>

#include "cocos2d.h"
#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

// The shop of a rest point: the hero spends gold on potions and armor, then
// leaves, which clears the rest level. All rules live in run::Run (Buy);
// this page only lists the items and shows the outcome of the last purchase.
class ShopScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr when the current run is not
  // visiting a rest point.
  static ShopScene* Create();

 private:
  ShopScene() = default;

  bool Init();
  void Rebuild() override;

  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  std::string message_;               // Outcome of the last purchase.
  int pending_item_ = -1;  // Only a separate confirmation may spend gold.
  bool message_ok_ = true;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_SHOP_SCENE_H_
