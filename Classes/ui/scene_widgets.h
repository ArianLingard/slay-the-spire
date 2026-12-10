// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_SCENE_WIDGETS_H_
#define STS_UI_SCENE_WIDGETS_H_

#include <functional>
#include <string>

#include "cocos2d.h"
#include "ui/menu_button.h"

namespace sts::ui {

// Adds a full-screen solid background to `parent` at the lowest z-order.
void AddBackground(cocos2d::Node* parent);

// Adds a centered text label to `parent` at `position` and returns it. The
// label is owned by `parent`.
cocos2d::Label* AddLabel(cocos2d::Node* parent, const std::string& text,
                         float font_size, const cocos2d::Color4B& color,
                         const cocos2d::Vec2& position);

// Adds a standard-size button to `parent` at `position` and returns it. The
// button is owned by `parent`; it is nullptr only if font loading failed.
MenuButton* AddButton(cocos2d::Node* parent, const std::string& text,
                      const cocos2d::Vec2& position,
                      std::function<void()> on_click);

// Adds a heading and a muted description line, used by placeholder pages.
void AddPageHeader(cocos2d::Node* parent, const std::string& title,
                   const std::string& description);

}  // namespace sts::ui

#endif  // STS_UI_SCENE_WIDGETS_H_
