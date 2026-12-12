// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_HP_BAR_H_
#define STS_UI_HP_BAR_H_

#include "cocos2d.h"

namespace sts::ui {

// A horizontal health bar with a "current/max" text on top. The fill turns
// from green to orange to red as health drops (above 50%, above 25%, below).
// Block is drawn as a gray overlay on top of the bar, from the left edge,
// as wide as block / max hp (capped at the full bar).
class HpBar : public cocos2d::Node {
 public:
  // Returns an autoreleased bar of the given size, or nullptr on failure.
  static HpBar* Create(const cocos2d::Size& size);

  HpBar(const HpBar&) = delete;
  HpBar& operator=(const HpBar&) = delete;

  // Updates the bar. `max` must be positive; `current` is clamped to
  // [0, max]; negative `block` counts as 0.
  void SetValue(int current, int max, int block);

 private:
  HpBar() = default;

  bool Init(const cocos2d::Size& size);

  cocos2d::DrawNode* draw_ = nullptr;  // Owned by this node's children.
  cocos2d::Label* text_ = nullptr;     // Owned by this node's children.
};

}  // namespace sts::ui

#endif  // STS_UI_HP_BAR_H_
