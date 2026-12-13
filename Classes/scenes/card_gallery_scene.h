// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_CARD_GALLERY_SCENE_H_
#define STS_SCENES_CARD_GALLERY_SCENE_H_

#include "cocos2d.h"
#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

// The card gallery: every card of the catalog as a read-only illustration.
// Clicking a card opens an enlarged preview with its full text; the deck
// icon on the right leads to the deck page.
class CardGalleryScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static CardGalleryScene* Create();

 private:
  CardGalleryScene() = default;

  bool Init();
  void Rebuild() override;

  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  int selected_ = -1;  // Catalog index of the preview, -1 for none.
};

}  // namespace sts::scenes

#endif  // STS_SCENES_CARD_GALLERY_SCENE_H_
