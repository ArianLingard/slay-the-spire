// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_CUSTOM_DECK_SCENE_H_
#define STS_SCENES_CUSTOM_DECK_SCENE_H_

#include <string>
#include <vector>

#include "cocos2d.h"
#include "scenes/rebuildable_scene.h"

namespace sts::ui {
class TextInput;
}  // namespace sts::ui

namespace sts::scenes {

// The custom deck editor: a name box and every card of the gallery. Clicking
// a card adds one copy, up to the total card limit; saving stores the deck in
// the session's deck library and returns to the deck page. When the session
// names a deck to edit, the editor starts from that deck and saving replaces
// its name and cards instead of creating a new deck.
class CustomDeckScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static CustomDeckScene* Create();

 private:
  CustomDeckScene() = default;

  bool Init();
  void Rebuild() override;
  void CaptureName();
  int TotalCards() const;
  void Save();

  int editing_id_ = -1;  // Custom deck being edited; -1 when creating.
  std::string name_;
  std::string error_;
  std::vector<int> counts_;  // One count per catalog entry.
  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  ui::TextInput* input_ = nullptr;    // Owned by content_.
};

}  // namespace sts::scenes

#endif  // STS_SCENES_CUSTOM_DECK_SCENE_H_
