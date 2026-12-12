// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_REBUILDABLE_SCENE_H_
#define STS_SCENES_REBUILDABLE_SCENE_H_

#include "cocos2d.h"

namespace sts::scenes {

// A scene whose body is built by Rebuild() and rebuilt after every change.
// Clicks arrive from inside a button's own touch handler, which must not be
// destroyed while it is still running, so a rebuild is always deferred to the
// next frame and several requests in one frame collapse into one.
class RebuildableScene : public cocos2d::Scene {
 public:
  RebuildableScene(const RebuildableScene&) = delete;
  RebuildableScene& operator=(const RebuildableScene&) = delete;

 protected:
  RebuildableScene() = default;

  void RequestRebuild();

  // Replaces the scene's changing part with a freshly built one.
  virtual void Rebuild() = 0;

 private:
  bool rebuild_pending_ = false;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_REBUILDABLE_SCENE_H_
