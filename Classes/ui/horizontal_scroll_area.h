// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_HORIZONTAL_SCROLL_AREA_H_
#define STS_UI_HORIZONTAL_SCROLL_AREA_H_

#include "cocos2d.h"

namespace sts::ui {

// A horizontal window onto content that is wider than the window. Whatever
// is added to content() is clipped to the window and can be:
//   - scrolled with the mouse wheel (a wheel notch moves one card),
//   - dragged with the left mouse button on empty space (the gaps between
//     cards), or with the middle or right mouse button anywhere,
// and a thin bar at the bottom shows how much is left. Content narrower than
// the window is shown at the left, without a bar.
//
// Children of content() (buttons) get touches before the window does, so
// dragging only starts on empty space; the parts scrolled out of the window
// do not react (see IsClippedOut).
class HorizontalScrollArea : public cocos2d::ClippingRectangleNode {
 public:
  // Returns an autoreleased area, or nullptr if initialization fails. The
  // anchor is the bottom-left corner.
  static HorizontalScrollArea* Create(const cocos2d::Size& size);

  HorizontalScrollArea(const HorizontalScrollArea&) = delete;
  HorizontalScrollArea& operator=(const HorizontalScrollArea&) = delete;

  // The node to put the cards into. Coordinates start at its bottom-left.
  cocos2d::Node* content() const { return content_; }

  // Sets the natural width of content(), in content coordinates, and shows
  // the left edge of it.
  void SetContentWidth(float width);

  // True when `node` sits inside a horizontal scroll area and `world_point`
  // lies outside that area's window, so the node must ignore the touch.
  static bool IsClippedOut(const cocos2d::Node* node,
                           const cocos2d::Vec2& world_point);

 private:
  HorizontalScrollArea() = default;

  bool Init(const cocos2d::Size& size);
  void ScrollToLeft();
  void ScrollBy(float delta);
  // Clamps the offset, moves the content and redraws the bar.
  void Apply();
  bool ContainsLocal(const cocos2d::Vec2& local_point) const;

  cocos2d::Node* content_ = nullptr;  // Owned by this node's children.
  cocos2d::DrawNode* bar_ = nullptr;  // Owned by this node's children.
  cocos2d::Size window_size_;
  float content_width_ = 0.0f;
  float offset_x_ = 0.0f;  // Content origin, in window coordinates.
  bool dragging_ = false;
};

}  // namespace sts::ui

#endif  // STS_UI_HORIZONTAL_SCROLL_AREA_H_
