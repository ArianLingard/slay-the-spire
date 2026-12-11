// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_GAME_SCENE_H_
#define STS_SCENES_GAME_SCENE_H_

#include <memory>

#include "cocos2d.h"
#include "combat/battle.h"
#include "ui/hp_bar.h"
#include "ui/menu_button.h"

namespace sts::scenes {

// The battle screen. It owns a combat::Battle, forwards the player's clicks to
// it, and redraws everything from the battle's read-only state after each
// change. It never modifies battle data itself.
class GameScene : public cocos2d::Scene {
 public:
  // Returns an autoreleased scene, or nullptr if initialization fails.
  static GameScene* Create();

  GameScene(const GameScene&) = delete;
  GameScene& operator=(const GameScene&) = delete;

 private:
  GameScene() = default;

  bool Init();
  void BuildHud();

  // Redraws on the next frame. Clicks arrive from inside a card's own touch
  // handler, which must not be destroyed while it is still running.
  void RequestRefresh();
  void Refresh();
  void RefreshHand();
  void ShowResultOverlay();

  void OnCardClicked(std::size_t hand_index);
  void OnEndTurnClicked();

  std::unique_ptr<combat::Battle> battle_;

  // Owned by this scene's children.
  ui::HpBar* hero_hp_bar_ = nullptr;
  ui::HpBar* enemy_hp_bar_ = nullptr;
  cocos2d::Label* hero_status_label_ = nullptr;
  cocos2d::Label* enemy_intent_label_ = nullptr;
  cocos2d::Label* pile_label_ = nullptr;
  cocos2d::Label* message_label_ = nullptr;
  cocos2d::Label* log_label_ = nullptr;
  cocos2d::Node* hand_layer_ = nullptr;
  ui::MenuButton* end_turn_button_ = nullptr;
  cocos2d::Node* result_overlay_ = nullptr;

  bool refresh_pending_ = false;
  bool last_play_failed_ = false;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_GAME_SCENE_H_
