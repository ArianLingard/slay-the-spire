// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_GAME_SCENE_H_
#define STS_SCENES_GAME_SCENE_H_

#include <cstddef>
#include <memory>
#include <optional>
#include <string>

#include "cocos2d.h"
#include "combat/battle.h"
#include "run/run.h"
#include "ui/hp_bar.h"
#include "ui/menu_button.h"
#include "ui/target_zone.h"

namespace sts::scenes {

// The battle screen of the level the current run just entered. It forwards
// the player's clicks to the battle, and redraws everything from the
// battle's read-only state after each change. It never modifies battle data
// itself. When the battle ends it asks the run to settle and shows the
// result.
//
// Playing a card takes two clicks: first the card is selected (chosen but not
// played), then a target panel is clicked: the hero's panel or one of the
// enemies' panels. Whether the target is legal is decided by the battle, not
// here; the screen only highlights the legal panels.
class GameScene : public cocos2d::Scene {
 public:
  // Returns an autoreleased scene, or nullptr when the current run is not
  // waiting in a battle.
  static GameScene* Create();

  GameScene(const GameScene&) = delete;
  GameScene& operator=(const GameScene&) = delete;
  ~GameScene() override;

 private:
  GameScene() = default;

  bool Init();
  void BuildHud();

  // Redraws on the next frame. Clicks arrive from inside a card's or panel's
  // own touch handler, which must not be destroyed while it is still running.
  void RequestRefresh();
  void Refresh();
  void RefreshEnemies(const combat::Card* selected);
  void RefreshHand();
  void ShowResultOverlay();
  // Draws the post-battle card offer inside the result overlay.
  void BuildRewards();

  void OnCardClicked(std::size_t hand_index);
  void OnTargetClicked(combat::Target target);
  void OnEndTurnClicked();

  // This scene shares ownership of its run, so restarting the game from the
  // result overlay cannot free the run (and its battle) under it.
  std::shared_ptr<run::Run> run_;
  combat::Battle* battle_ = nullptr;  // Owned by run_.
  // The battle outlives this scene and may still call back; the flag tells
  // the callback that the scene is gone.
  std::shared_ptr<bool> alive_ = std::make_shared<bool>(true);

  // Owned by this scene's children.
  ui::HpBar* hero_hp_bar_ = nullptr;
  cocos2d::Label* hero_status_label_ = nullptr;
  cocos2d::Label* pile_label_ = nullptr;
  cocos2d::Label* message_label_ = nullptr;
  cocos2d::Label* log_label_ = nullptr;
  ui::TargetZone* hero_zone_ = nullptr;
  cocos2d::Node* enemy_layer_ = nullptr;  // Rebuilt on every refresh.
  cocos2d::Node* hand_layer_ = nullptr;
  ui::MenuButton* end_turn_button_ = nullptr;
  cocos2d::Node* result_overlay_ = nullptr;
  cocos2d::Node* reward_layer_ = nullptr;  // Child of the overlay.
  int pending_reward_ = -1;  // Preview only; Run changes on confirmation.

  // The hand card that is selected but not yet played.
  std::optional<std::size_t> selected_index_;
  // Set when the last click was refused; the battle's message explains why.
  bool last_play_failed_ = false;
  // Set when a target is clicked while no card is selected.
  std::string local_warning_;
  bool refresh_pending_ = false;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_GAME_SCENE_H_
