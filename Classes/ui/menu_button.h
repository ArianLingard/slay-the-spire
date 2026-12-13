// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_MENU_BUTTON_H_
#define STS_UI_MENU_BUTTON_H_

#include <functional>
#include <string>

#include "cocos2d.h"
#include "ui/ui_theme.h"

namespace sts::ui {

// A rectangular text button with normal, hover and pressed states. The click
// callback fires when a touch or mouse press that started on the button is
// released while still inside it.
class MenuButton : public cocos2d::Node {
 public:
  // Returns an autoreleased button, or nullptr if initialization fails. The
  // caller does not own the result; add it to a parent node. `on_click` must
  // not be empty.
  static MenuButton* Create(const std::string& text, const cocos2d::Size& size,
                            std::function<void()> on_click,
                            float font_size = kButtonFontSize);

  MenuButton(const MenuButton&) = delete;
  MenuButton& operator=(const MenuButton&) = delete;

  // A disabled button is drawn dimmed and ignores clicks.
  void SetEnabled(bool enabled);
  bool enabled() const { return enabled_; }

  // Replaces the label text; the button size does not change.
  void SetText(const std::string& text);

 private:
  enum class State { kNormal, kHover, kPressed };

  MenuButton() = default;

  bool Init(const std::string& text, const cocos2d::Size& size,
            std::function<void()> on_click, float font_size);
  void SetState(State state);
  void Redraw();
  bool ContainsWorldPoint(const cocos2d::Vec2& world_point) const;

  cocos2d::DrawNode* background_ = nullptr;  // Owned by this node's children.
  cocos2d::Label* label_ = nullptr;          // Owned by this node's children.
  bool enabled_ = true;
  std::function<void()> on_click_;
  State state_ = State::kNormal;
};

}  // namespace sts::ui

#endif  // STS_UI_MENU_BUTTON_H_
