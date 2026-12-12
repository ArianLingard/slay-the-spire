// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_TARGET_ZONE_H_
#define STS_UI_TARGET_ZONE_H_

#include <functional>

#include "cocos2d.h"

namespace sts::ui {

// An invisible, clickable area around a combatant's panel. While a card is
// selected, the zones show whether they are a legal target (gold frame) or
// not (red frame); clicking a zone tells the game where to play the card.
class TargetZone : public cocos2d::Node {
 public:
  enum class Mode { kIdle, kValidTarget, kInvalidTarget };

  // Returns an autoreleased zone, or nullptr on failure. `on_click` must not
  // be empty.
  static TargetZone* Create(const cocos2d::Size& size,
                            std::function<void()> on_click);

  TargetZone(const TargetZone&) = delete;
  TargetZone& operator=(const TargetZone&) = delete;

  void SetMode(Mode mode);

 private:
  TargetZone() = default;

  bool Init(const cocos2d::Size& size, std::function<void()> on_click);
  void Redraw();
  bool ContainsWorldPoint(const cocos2d::Vec2& world_point) const;

  cocos2d::DrawNode* draw_ = nullptr;  // Owned by this node's children.
  std::function<void()> on_click_;
  Mode mode_ = Mode::kIdle;
};

}  // namespace sts::ui

#endif  // STS_UI_TARGET_ZONE_H_
