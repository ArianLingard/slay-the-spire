// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_ENEMY_DECK_SCENE_H_
#define STS_SCENES_ENEMY_DECK_SCENE_H_

#include "cocos2d.h"
#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

// The preset enemy lineups: a list of decks on the left and the members of
// the selected deck on the right. Read-only.
class EnemyDeckScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static EnemyDeckScene* Create();

 private:
  EnemyDeckScene() = default;

  bool Init();
  void Rebuild() override;
  void BuildDetail(cocos2d::Node* parent, int index);

  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  int selected_ = 0;  // Index into EnemyDeckCatalog::Default().entries().
};

}  // namespace sts::scenes

#endif  // STS_SCENES_ENEMY_DECK_SCENE_H_
