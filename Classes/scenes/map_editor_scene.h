// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_MAP_EDITOR_SCENE_H_
#define STS_SCENES_MAP_EDITOR_SCENE_H_

#include <string>

#include "cocos2d.h"
#include "sandbox/map_def.h"
#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

// The page of one sandbox map: its levels drawn as a tree. The player picks
// a level (click it), then uses the toolbar to add or delete levels, open the
// selected level's settings, or add and delete a directed connection from
// the selected level to another one. Every change is saved at once.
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

  void OnNodeClicked(int id);
  void OnAddNode();
  void OnRemoveNode();
  void OnViewNode();
  void OnToggleMode(Mode mode);

  int map_id_ = -1;
  int selected_ = -1;
  Mode mode_ = Mode::kSelect;
  std::string status_;
  bool status_is_warning_ = false;
  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
};

}  // namespace sts::scenes

#endif  // STS_SCENES_MAP_EDITOR_SCENE_H_
