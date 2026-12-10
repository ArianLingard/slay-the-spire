// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/scene_widgets.h"

#include <string>
#include <utility>

#include "cocos2d.h"
#include "ui/menu_button.h"
#include "ui/ui_theme.h"

namespace sts::ui {

void AddBackground(cocos2d::Node* parent) {
  auto* layer = cocos2d::LayerColor::create(BackgroundColor());
  parent->addChild(layer, -100);
}

cocos2d::Label* AddLabel(cocos2d::Node* parent, const std::string& text,
                         float font_size, const cocos2d::Color4B& color,
                         const cocos2d::Vec2& position) {
  auto* label = cocos2d::Label::createWithTTF(text, kFontPath, font_size);
  if (label == nullptr) {
    return nullptr;
  }
  label->setTextColor(color);
  label->setPosition(position);
  parent->addChild(label);
  return label;
}

MenuButton* AddButton(cocos2d::Node* parent, const std::string& text,
                      const cocos2d::Vec2& position,
                      std::function<void()> on_click) {
  auto* button = MenuButton::Create(
      text, cocos2d::Size(kButtonWidth, kButtonHeight), std::move(on_click));
  if (button == nullptr) {
    return nullptr;
  }
  button->setPosition(position);
  parent->addChild(button);
  return button;
}

void AddPageHeader(cocos2d::Node* parent, const std::string& title,
                   const std::string& description) {
  const float center_x = kDesignWidth / 2.0f;
  AddLabel(parent, title, kHeadingFontSize, TitleColor(),
           cocos2d::Vec2(center_x, kDesignHeight - 100.0f));
  AddLabel(parent, description, kBodyFontSize, MutedTextColor(),
           cocos2d::Vec2(center_x, kDesignHeight / 2.0f));
}

}  // namespace sts::ui
