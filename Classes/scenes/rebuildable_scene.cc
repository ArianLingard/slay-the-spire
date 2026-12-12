// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

void RebuildableScene::RequestRebuild() {
  if (rebuild_pending_) {
    return;
  }
  rebuild_pending_ = true;
  scheduleOnce(
      [this](float) {
        rebuild_pending_ = false;
        Rebuild();
      },
      0.0f, "scene_rebuild");
}

}  // namespace sts::scenes
