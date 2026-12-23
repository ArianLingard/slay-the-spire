// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_MULTIPLAYER_SCENE_H_
#define STS_SCENES_MULTIPLAYER_SCENE_H_

#include <memory>

#include "cocos2d.h"

namespace sts::coop {
class Room;
}

namespace sts::scenes {

// Placeholder for the two-player LAN lobby.
class MultiplayerScene : public cocos2d::Scene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static MultiplayerScene* Create();

  MultiplayerScene(const MultiplayerScene&) = delete;
  MultiplayerScene& operator=(const MultiplayerScene&) = delete;
  ~MultiplayerScene() override;

 private:
  MultiplayerScene() = default;

  bool Init();

  std::shared_ptr<coop::Room> room_;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_MULTIPLAYER_SCENE_H_
