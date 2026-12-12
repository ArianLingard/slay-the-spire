// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/target_zone.h"

#include <new>
#include <utility>

#include "cocos2d.h"
#include "ui/ui_theme.h"

namespace sts::ui {

TargetZone* TargetZone::Create(const cocos2d::Size& size,
                               std::function<void()> on_click) {
  auto* zone = new (std::nothrow) TargetZone();
  if (zone != nullptr && zone->Init(size, std::move(on_click))) {
    zone->autorelease();
    return zone;
  }
  delete zone;
  return nullptr;
}

bool TargetZone::Init(const cocos2d::Size& size,
                      std::function<void()> on_click) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  on_click_ = std::move(on_click);
  setContentSize(size);
  setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
  draw_ = cocos2d::DrawNode::create();
  addChild(draw_);

  auto* touch = cocos2d::EventListenerTouchOneByOne::create();
  touch->setSwallowTouches(true);
  touch->onTouchBegan = [this](cocos2d::Touch* t, cocos2d::Event*) {
    return isVisible() && ContainsWorldPoint(t->getLocation());
  };
  touch->onTouchEnded = [this](cocos2d::Touch* t, cocos2d::Event*) {
    if (ContainsWorldPoint(t->getLocation()) && on_click_) {
      on_click_();
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(touch, this);
  Redraw();
  return true;
}

void TargetZone::SetMode(Mode mode) {
  if (mode_ == mode) {
    return;
  }
  mode_ = mode;
  Redraw();
}

void TargetZone::Redraw() {
  draw_->clear();
  if (mode_ == Mode::kIdle) {
    return;
  }
  const cocos2d::Size size = getContentSize();
  const bool valid = mode_ == Mode::kValidTarget;
  cocos2d::Color4B color = valid ? TitleColor() : WarningColor();
  cocos2d::Color4B fill = color;
  fill.a = valid ? 36 : 18;
  draw_->drawSolidRect(cocos2d::Vec2::ZERO,
                       cocos2d::Vec2(size.width, size.height),
                       cocos2d::Color4F(fill));
  draw_->drawRect(cocos2d::Vec2::ZERO, cocos2d::Vec2(size.width, size.height),
                  cocos2d::Color4F(color));
}

bool TargetZone::ContainsWorldPoint(const cocos2d::Vec2& world_point) const {
  const cocos2d::Vec2 local = convertToNodeSpace(world_point);
  const cocos2d::Size size = getContentSize();
  const cocos2d::Rect bounds(0.0f, 0.0f, size.width, size.height);
  return bounds.containsPoint(local);
}

}  // namespace sts::ui
