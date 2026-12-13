// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_CHARACTER_SELECT_SCENE_H_
#define STS_SCENES_CHARACTER_SELECT_SCENE_H_

#include "cocos2d.h"

namespace sts::scenes {

// Shows the four preset heroes in a horizontally scrolled row of info cards,
// followed by a dashed module that opens the custom hero editor. Picking a
// hero leads to the map selection.
class CharacterSelectScene : public cocos2d::Scene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static CharacterSelectScene* Create();

  CharacterSelectScene(const CharacterSelectScene&) = delete;
  CharacterSelectScene& operator=(const CharacterSelectScene&) = delete;

 private:
  CharacterSelectScene() = default;

  bool Init();
};

}  // namespace sts::scenes

#endif  // STS_SCENES_CHARACTER_SELECT_SCENE_H_
