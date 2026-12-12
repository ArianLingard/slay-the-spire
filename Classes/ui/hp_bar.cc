// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/hp_bar.h"

#include <algorithm>
#include <new>
#include <string>

#include "cocos2d.h"
#include "ui/ui_theme.h"

namespace sts::ui {

HpBar* HpBar::Create(const cocos2d::Size& size) {
  auto* bar = new (std::nothrow) HpBar();
  if (bar != nullptr && bar->Init(size)) {
    bar->autorelease();
    return bar;
  }
  delete bar;
  return nullptr;
}

bool HpBar::Init(const cocos2d::Size& size) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  setContentSize(size);
  setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
  draw_ = cocos2d::DrawNode::create();
  addChild(draw_);
  text_ = cocos2d::Label::createWithTTF("", kFontPath, kSmallFontSize);
  if (text_ == nullptr) {
    return false;
  }
  text_->setTextColor(TextColor());
  text_->setPosition(size.width / 2, size.height / 2);
  addChild(text_, 1);
  return true;
}

void HpBar::SetValue(int current, int max, int block) {
  max = std::max(1, max);
  block = std::max(0, block);
  current = std::clamp(current, 0, max);
  const cocos2d::Size size = getContentSize();
  const float ratio = static_cast<float>(current) / static_cast<float>(max);

  cocos2d::Color4B fill = HpGoodColor();
  if (ratio <= 0.25f) {
    fill = HpDangerColor();
  } else if (ratio <= 0.5f) {
    fill = HpWarnColor();
  }
  draw_->clear();
  draw_->drawSolidRect(cocos2d::Vec2::ZERO,
                       cocos2d::Vec2(size.width, size.height),
                       cocos2d::Color4F(cocos2d::Color4B(40, 24, 28, 255)));
  if (current > 0) {
    draw_->drawSolidRect(cocos2d::Vec2::ZERO,
                         cocos2d::Vec2(size.width * ratio, size.height),
                         cocos2d::Color4F(fill));
  }
  if (block > 0) {
    const float block_ratio =
        static_cast<float>(std::min(block, max)) / static_cast<float>(max);
    draw_->drawSolidRect(cocos2d::Vec2::ZERO,
                         cocos2d::Vec2(size.width * block_ratio, size.height),
                         cocos2d::Color4F(BlockOverlayColor()));
  }
  draw_->drawRect(cocos2d::Vec2::ZERO, cocos2d::Vec2(size.width, size.height),
                  cocos2d::Color4F(ButtonBorderColor()));
  std::string text = std::to_string(current) + " / " + std::to_string(max);
  if (block > 0) {
    text += "  (护盾 " + std::to_string(block) + ")";
  }
  text_->setString(text);
}

}  // namespace sts::ui
