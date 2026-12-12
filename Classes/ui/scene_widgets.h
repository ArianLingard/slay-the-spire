// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_SCENE_WIDGETS_H_
#define STS_UI_SCENE_WIDGETS_H_

#include <cstddef>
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

// Adds a button of the given size and font size to `parent` at `position`.
// Returns nullptr only if font loading failed.
MenuButton* AddSizedButton(cocos2d::Node* parent, const std::string& text,
                           const cocos2d::Size& size,
                           const cocos2d::Vec2& position,
                           std::function<void()> on_click,
                           float font_size = kButtonFontSize);

// Like AddLabel, but `position` is the middle of the label's left edge.
cocos2d::Label* AddLeftLabel(cocos2d::Node* parent, const std::string& text,
                             float font_size, const cocos2d::Color4B& color,
                             const cocos2d::Vec2& position);

// Adds a page title near the top of `parent`.
cocos2d::Label* AddHeading(cocos2d::Node* parent, const std::string& title);

// Cuts `text` to at most `max_chars` characters (not bytes), ending it with
// "…" when something was cut.
std::string Shorten(const std::string& text, std::size_t max_chars);

// Adds a heading and a muted description line, used by placeholder pages.
void AddPageHeader(cocos2d::Node* parent, const std::string& title,
                   const std::string& description);

}  // namespace sts::ui

#endif  // STS_UI_SCENE_WIDGETS_H_
