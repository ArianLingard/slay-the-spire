// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_MAP_EDITOR_SCENE_H_
#define STS_SCENES_MAP_EDITOR_SCENE_H_

#include <string>

#include "cocos2d.h"
#include "sandbox/map_def.h"
#include "scenes/rebuildable_scene.h"
#include "ui/map_viewport.h"

namespace sts::scenes {

// The page of one sandbox map: the start and its levels drawn in layers from
// left to right. The start is a fixed entry that leads to every level of
// layer 1; it is not a level and cannot be connected from elsewhere. The
// player picks a level (click it), then uses the toolbar to add or delete
// levels (a new level goes into the layer set with the layer buttons), open
// the selected level's settings, or add and delete a connection from the
// selected level to a level of a later layer. The map can be zoomed and
// panned (see ui::MapViewport). Deleting the last level of a layer closes the
// gap by renumbering the later layers. Every change is saved at once.
class MapEditorScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr when the map being edited does
  // not exist.
  static MapEditorScene* Create();

 private:
  // What the next click on a level does.
  enum class Mode { kSelect, kConnectTo, kDisconnectFrom };

  MapEditorScene() = default;

  bool Init();
  void Rebuild() override;

  sandbox::MapDef* map();  // nullptr if the map was deleted.
  void SetStatus(const std::string& text, bool warning);

  void OnStartClicked();
  void OnNodeClicked(int id);
  void OnChangeLayer(int delta);
  void OnAddNode();
  void OnRemoveNode();
  void OnViewNode();
  void OnToggleMode(Mode mode);

  int map_id_ = -1;
  int selected_ = -1;
  int new_layer_ = 1;  // The layer the next added level goes into.
  Mode mode_ = Mode::kSelect;
  std::string status_;
  bool status_is_warning_ = false;
  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  ui::MapViewState view_state_;       // Zoom and position survive rebuilds.
};

}  // namespace sts::scenes

#endif  // STS_SCENES_MAP_EDITOR_SCENE_H_
