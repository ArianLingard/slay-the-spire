// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_MAP_EDITOR_SCENE_H_
#define STS_SCENES_MAP_EDITOR_SCENE_H_

#include <chrono>
#include <string>
#include <utility>

#include "cocos2d.h"
#include "sandbox/map_def.h"
#include "scenes/rebuildable_scene.h"
#include "ui/map_viewport.h"

namespace sts::scenes {

// The page of one sandbox map: the start and its levels drawn in layers from
// left to right. The start is a fixed entry that leads to every level of
// layer 1; it is not a level and cannot be connected from elsewhere. The
// left palette adds levels. Drag vertically to move, forward to connect,
// or backward to disconnect. Drag empty space for panning. Deleting a layer closes the gap. Changes are saved at once.
class MapEditorScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr when the map being edited does
  // not exist.
  static MapEditorScene* Create();

 private:
  MapEditorScene() = default;

  bool Init();
  void Rebuild() override;

  sandbox::MapDef* map();  // nullptr if the map was deleted.
  void SetStatus(const std::string& text, bool warning);

  void OnStartClicked();
  void OnNodeClicked(int id);
  void OnRemoveNode(int id);
  void Disconnect(int from, int to);
  void SelectNode(int id);
  void OnViewNode();
  void Connect(int from, int to);

  int palette_index_ = -1;
  int drag_from_ = -1;
  int last_click_id_ = -1;
  std::chrono::steady_clock::time_point last_click_;
  cocos2d::Vec2 drag_center_;
  int map_id_ = -1;
  int selected_ = -1;
  std::pair<int, int> selected_edge_{-1, -1};
  bool edge_pressed_ = false;
  int pressed_index_ = -1;
  float pressed_position_ = 0;
  std::string status_;
  bool status_is_warning_ = false;
  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  ui::MapViewState view_state_;       // Zoom and position survive rebuilds.
};

}  // namespace sts::scenes

#endif  // STS_SCENES_MAP_EDITOR_SCENE_H_
