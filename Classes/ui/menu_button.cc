// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/menu_button.h"

#include <new>
#include <string>
#include <utility>

#include "cocos2d.h"
#include "ui/horizontal_scroll_area.h"
#include "ui/map_viewport.h"
#include "ui/scroll_area.h"
#include "ui/ui_theme.h"

namespace sts::ui {

MenuButton* MenuButton::Create(const std::string& text,
                               const cocos2d::Size& size,
                               std::function<void()> on_click,
                               float font_size) {
  auto* button = new (std::nothrow) MenuButton();
  if (button != nullptr &&
      button->Init(text, size, std::move(on_click), font_size)) {
    button->autorelease();
    return button;
  }
  delete button;
  return nullptr;
}

bool MenuButton::Init(const std::string& text, const cocos2d::Size& size,
                      std::function<void()> on_click, float font_size) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  on_click_ = std::move(on_click);
  setContentSize(size);
  setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

  background_ = cocos2d::DrawNode::create();
  addChild(background_);

  auto* label = cocos2d::Label::createWithTTF(text, kFontPath, font_size);
  if (label == nullptr) {
    return false;
  }
  label->setTextColor(TextColor());
  label->setPosition(size.width / 2, size.height / 2);
  addChild(label, 1);
  label_ = label;

  auto* touch = cocos2d::EventListenerTouchOneByOne::create();
  touch->setSwallowTouches(true);
  touch->onTouchBegan = [this](cocos2d::Touch* t, cocos2d::Event*) {
    if (!enabled_ || !isVisible() ||
        !ContainsWorldPoint(t->getLocation()) ||
        MapViewport::IsClippedOut(this, t->getLocation()) ||
        ScrollArea::IsClippedOut(this, t->getLocation()) ||
        HorizontalScrollArea::IsClippedOut(this, t->getLocation())) {
      return false;
    }
    SetState(State::kPressed);
    return true;
  };
  touch->onTouchEnded = [this](cocos2d::Touch* t, cocos2d::Event*) {
    const bool inside = ContainsWorldPoint(t->getLocation());
    SetState(inside ? State::kHover : State::kNormal);
    if (inside && on_click_) {
      on_click_();
    }
  };
  touch->onTouchCancelled = [this](cocos2d::Touch*, cocos2d::Event*) {
    SetState(State::kNormal);
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(touch, this);

  auto* mouse = cocos2d::EventListenerMouse::create();
  mouse->onMouseMove = [this](cocos2d::Event* event) {
    if (!enabled_ || state_ == State::kPressed) {
      return;
    }
    auto* e = static_cast<cocos2d::EventMouse*>(event);
    const bool inside = ContainsWorldPoint(e->getLocationInView()) &&
                        !MapViewport::IsClippedOut(
                            this, e->getLocationInView()) &&
                        !ScrollArea::IsClippedOut(
                            this, e->getLocationInView()) &&
                        !HorizontalScrollArea::IsClippedOut(
                            this, e->getLocationInView());
    SetState(inside ? State::kHover : State::kNormal);
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(mouse, this);

  Redraw();
  return true;
}

void MenuButton::SetEnabled(bool enabled) {
  if (enabled_ == enabled) {
    return;
  }
  enabled_ = enabled;
  state_ = State::kNormal;
  label_->setTextColor(enabled ? TextColor() : MutedTextColor());
  Redraw();
}

void MenuButton::SetText(const std::string& text) {
  if (label_ != nullptr) {
    label_->setString(text);
  }
}

void MenuButton::SetState(State state) {
  if (state_ == state) {
    return;
  }
  state_ = state;
  Redraw();
}

void MenuButton::Redraw() {
  const cocos2d::Size size = getContentSize();
  cocos2d::Color4B fill = enabled_ ? ButtonColor() : ButtonDisabledColor();
  if (!enabled_) {
    // Keep the disabled fill.
  } else if (state_ == State::kHover) {
    fill = ButtonHoverColor();
  } else if (state_ == State::kPressed) {
    fill = ButtonPressedColor();
  }
  background_->clear();
  background_->drawSolidRect(cocos2d::Vec2::ZERO,
                             cocos2d::Vec2(size.width, size.height),
                             cocos2d::Color4F(fill));
  background_->drawRect(cocos2d::Vec2::ZERO,
                        cocos2d::Vec2(size.width, size.height),
                        cocos2d::Color4F(enabled_ ? ButtonBorderColor()
                                                  : MutedTextColor()));
}

bool MenuButton::ContainsWorldPoint(const cocos2d::Vec2& world_point) const {
  const cocos2d::Vec2 local = convertToNodeSpace(world_point);
  const cocos2d::Size size = getContentSize();
  const cocos2d::Rect bounds(0.0f, 0.0f, size.width, size.height);
  return bounds.containsPoint(local);
}

}  // namespace sts::ui
