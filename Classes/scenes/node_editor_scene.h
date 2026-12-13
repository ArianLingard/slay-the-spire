// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_NODE_EDITOR_SCENE_H_
#define STS_SCENES_NODE_EDITOR_SCENE_H_

#include "cocos2d.h"
#include "sandbox/map_def.h"
#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

// The settings page of one level: its name (typed), its template (chosen),
// and what that template needs:
//   battle kinds - a list of enemies from the enemy gallery, which can be
//                  added, replaced and deleted;
//   chest        - a chest template;
//   rest         - nothing;
//   event        - a description (typed).
// Every change is saved at once. The non-battle kinds are placeholders: a run
// passes through them.
class NodeEditorScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr when the level being edited
  // does not exist.
  static NodeEditorScene* Create();

 private:
  NodeEditorScene() = default;

  bool Init();
  void Rebuild() override;

  sandbox::NodeDef* node();  // nullptr if it was deleted.
  void BuildBattlePanel(sandbox::NodeDef* node);
  void BuildChestPanel(sandbox::NodeDef* node);
  void BuildEventPanel(sandbox::NodeDef* node);
  // Shows the list of catalog enemies. `replace_index` is the position of
  // the enemy to replace, or -1 to add a new one.
  void ShowEnemyPicker(int replace_index);
  // Shows the preset enemy lineups; choosing one replaces every enemy of the
  // level.
  void ShowDeckPicker();

  int map_id_ = -1;
  int node_id_ = -1;
  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  cocos2d::Node* picker_ = nullptr;   // Owned by this scene's children.
};

}  // namespace sts::scenes

#endif  // STS_SCENES_NODE_EDITOR_SCENE_H_
