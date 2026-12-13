// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_MAP_VIEWPORT_H_
#define STS_UI_MAP_VIEWPORT_H_

#include <functional>
#include "cocos2d.h"

namespace sts::ui {

// How a map is currently viewed. A scene that rebuilds its viewport keeps one
// of these, so zoom and position survive the rebuild.
struct MapViewState {
  float scale = 1.0f;
  cocos2d::Vec2 offset;    // Content origin, in viewport coordinates.
  bool auto_fit = true;    // True until the player zooms or pans.
  bool show_hint = true;
};

// A window onto a map that is bigger than the screen. Whatever is added to
// content() is clipped to the window and can be:
//   - zoomed with the mouse wheel (around the cursor) or the + / - buttons,
//   - panned by dragging empty space, dragging with the middle or right
//     mouse button, or with the arrow keys,
//   - put back to "fit everything" with the fit button.
// A map that is smaller than the window stays centered. Until the player
// zooms or pans, the view keeps fitting the whole map.
//
// Children of content() (buttons) get touches before the window does, so
// dragging only starts on empty space; buttons that are scrolled out of the
// window do not react (see IsClippedOut).
class MapViewport : public cocos2d::ClippingRectangleNode {
 public:
  // `area` is the window in the parent's coordinates. `content_size` is the
  // natural size of what content() holds, with its origin at the bottom
  // left. `state` is read now and updated on every change; it must outlive
  // the viewport and must not be null.
  static MapViewport* Create(const cocos2d::Rect& area,
                             const cocos2d::Size& content_size,
                             MapViewState* state);

  MapViewport(const MapViewport&) = delete;
  MapViewport& operator=(const MapViewport&) = delete;

  // The node to put the map into. Coordinates are the map's natural ones.
  cocos2d::Node* content() const { return content_; }
  void SetOnFit(std::function<void()> callback) { on_fit_ = callback; }

  // True when `node` sits inside a viewport and `world_point` lies outside
  // that viewport's window, so the node must ignore the touch.
  static bool IsClippedOut(const cocos2d::Node* node,
                           const cocos2d::Vec2& world_point);

 private:
  MapViewport() = default;

  bool Init(const cocos2d::Rect& area, const cocos2d::Size& content_size,
            MapViewState* state);
  void AddControls();
  void FitAll();
  void ZoomAt(float factor, const cocos2d::Vec2& local_center);
  void Pan(const cocos2d::Vec2& delta);
  // Keeps the map from being dragged out of reach, then shows and stores it.
  void Apply();
  bool ContainsLocal(const cocos2d::Vec2& local_point) const;

  cocos2d::Node* content_ = nullptr;  // Owned by this node's children.
  cocos2d::Size content_size_;
  cocos2d::Size window_size_;
  MapViewState* state_ = nullptr;
  bool dragging_ = false;
  std::function<void()> on_fit_;
};

}  // namespace sts::ui

#endif  // STS_UI_MAP_VIEWPORT_H_
