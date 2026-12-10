// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_GAME_SCENE_H_
#define STS_SCENES_GAME_SCENE_H_

#include "cocos2d.h"

namespace sts::scenes {

// Placeholder for the in-run game screen.
class GameScene : public cocos2d::Scene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static GameScene* Create();

  GameScene(const GameScene&) = delete;
  GameScene& operator=(const GameScene&) = delete;

 private:
  GameScene() = default;

  bool Init();
};

}  // namespace sts::scenes

#endif  // STS_SCENES_GAME_SCENE_H_
