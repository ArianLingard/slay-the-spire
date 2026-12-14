// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_DECK_SCENE_H_
#define STS_SCENES_DECK_SCENE_H_

#include <vector>

#include "cocos2d.h"
#include "gallery/deck_library.h"
#include "scenes/rebuildable_scene.h"

namespace sts::scenes {

// The deck page: a scrollable list of the four preset decks and the player's
// custom decks. Clicking a deck shows its cards; a custom deck can be edited
// or deleted there, and the dashed card at the bottom of the list opens the
// deck editor.
class DeckScene : public RebuildableScene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static DeckScene* Create();

 private:
  DeckScene() = default;

  bool Init();
  void Rebuild() override;
  void BuildList(cocos2d::Node* parent,
                 const std::vector<gallery::DeckEntry>& decks);
  void BuildDetail(cocos2d::Node* parent,
                   const std::vector<gallery::DeckEntry>& decks);
  std::vector<gallery::DeckEntry> AllDecks() const;

  cocos2d::Node* content_ = nullptr;  // Owned by this scene's children.
  int selected_ = -1;  // Index into AllDecks(), -1 for the list.
  // Position of the card picked in the detail page, -1 for none. Its note is
  // shown at the left of the card grid.
  int selected_card_ = -1;
  // Custom deck whose delete button is waiting for a second click.
  int pending_delete_id_ = -1;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_DECK_SCENE_H_
