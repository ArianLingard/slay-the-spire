// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_CUSTOM_HERO_SCENE_H_
#define STS_SCENES_CUSTOM_HERO_SCENE_H_

#include <cstddef>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "gallery/deck_library.h"

namespace sts::ui {
class TextInput;
}  // namespace sts::ui

namespace sts::scenes {

// The custom hero editor: a name, a role line, max hp, base energy, and a
// deck picked from the preset and custom decks of the gallery. Confirming
// stores the hero in the session and continues to the map selection.
class CustomHeroScene : public cocos2d::Scene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static CustomHeroScene* Create();

  CustomHeroScene(const CustomHeroScene&) = delete;
  CustomHeroScene& operator=(const CustomHeroScene&) = delete;

 private:
  CustomHeroScene() = default;

  bool Init();
  void AddDeckRow(cocos2d::Node* content, std::size_t index, float y);
  void RefreshDeckRows();
  void UpdateSummary();
  void ChangeHp(int delta);
  void ChangeEnergy(int delta);
  void Confirm();

  std::vector<gallery::DeckEntry> decks_;
  std::vector<cocos2d::DrawNode*> deck_backgrounds_;  // Owned by the rows.
  std::vector<cocos2d::Label*> deck_marks_;           // Owned by the rows.
  ui::TextInput* name_input_ = nullptr;               // Owned by this scene.
  ui::TextInput* role_input_ = nullptr;               // Owned by this scene.
  cocos2d::Label* hp_value_ = nullptr;                // Owned by this scene.
  cocos2d::Label* energy_value_ = nullptr;            // Owned by this scene.
  cocos2d::Label* summary_ = nullptr;                 // Owned by this scene.
  cocos2d::Label* error_ = nullptr;                   // Owned by this scene.
  int hp_ = 80;
  int energy_ = 3;
  int selected_deck_ = 0;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_CUSTOM_HERO_SCENE_H_
