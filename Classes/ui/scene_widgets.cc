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

MenuButton* AddSizedButton(cocos2d::Node* parent, const std::string& text,
                           const cocos2d::Size& size,
                           const cocos2d::Vec2& position,
                           std::function<void()> on_click, float font_size) {
  auto* button = MenuButton::Create(text, size, std::move(on_click), font_size);
  if (button == nullptr) {
    return nullptr;
  }
  button->setPosition(position);
  parent->addChild(button);
  return button;
}

cocos2d::Label* AddLeftLabel(cocos2d::Node* parent, const std::string& text,
                             float font_size, const cocos2d::Color4B& color,
                             const cocos2d::Vec2& position) {
  cocos2d::Label* label = AddLabel(parent, text, font_size, color, position);
  if (label != nullptr) {
    label->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
  }
  return label;
}

cocos2d::Label* AddHeading(cocos2d::Node* parent, const std::string& title) {
  return AddLabel(parent, title, kHeadingFontSize - 6.0f, TitleColor(),
                  cocos2d::Vec2(kDesignWidth / 2.0f, kDesignHeight - 55.0f));
}

std::string Shorten(const std::string& text, std::size_t max_chars) {
  std::size_t chars = 0;
  for (std::size_t i = 0; i < text.size(); ++i) {
    // Count only the first byte of each UTF-8 sequence.
    if ((static_cast<unsigned char>(text[i]) & 0xC0) != 0x80) {
      if (chars == max_chars) {
        return text.substr(0, i) + "…";
      }
      ++chars;
    }
  }
  return text;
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
