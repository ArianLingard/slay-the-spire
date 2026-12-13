// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/horizontal_scroll_area.h"

#include <algorithm>
#include <new>

#include "cocos2d.h"
#include "ui/ui_theme.h"

namespace sts::ui {

namespace {

constexpr char kScrollAreaName[] = "horizontal_scroll_area";
constexpr float kWheelStep = 90.0f;
constexpr float kBarHeight = 5.0f;
constexpr float kBarBottom = 3.0f;
constexpr float kMinThumb = 40.0f;

}  // namespace

HorizontalScrollArea* HorizontalScrollArea::Create(
    const cocos2d::Size& size) {
  auto* area = new (std::nothrow) HorizontalScrollArea();
  if (area != nullptr && area->Init(size)) {
    area->autorelease();
    return area;
  }
  delete area;
  return nullptr;
}

bool HorizontalScrollArea::Init(const cocos2d::Size& size) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  setName(kScrollAreaName);
  window_size_ = size;
  setContentSize(size);
  setClippingRegion(cocos2d::Rect(0.0f, 0.0f, size.width, size.height));

  content_ = cocos2d::Node::create();
  if (content_ == nullptr) {
    return false;
  }
  content_->setAnchorPoint(cocos2d::Vec2::ZERO);
  content_->setContentSize(size);
  addChild(content_);

  bar_ = cocos2d::DrawNode::create();
  if (bar_ == nullptr) {
    return false;
  }
  addChild(bar_, 10);

  // Dragging empty space. Buttons are children of content() and are asked
  // first, so this only sees touches that hit nothing.
  auto* touch = cocos2d::EventListenerTouchOneByOne::create();
  touch->setSwallowTouches(false);
  touch->onTouchBegan = [this](cocos2d::Touch* t, cocos2d::Event*) {
    if (!isVisible() || !ContainsLocal(convertToNodeSpace(t->getLocation()))) {
      return false;
    }
    dragging_ = true;
    return true;
  };
  touch->onTouchMoved = [this](cocos2d::Touch* t, cocos2d::Event*) {
    if (dragging_) {
      ScrollBy(t->getLocation().x - t->getPreviousLocation().x);
    }
  };
  touch->onTouchEnded = [this](cocos2d::Touch*, cocos2d::Event*) {
    dragging_ = false;
  };
  touch->onTouchCancelled = touch->onTouchEnded;
  _eventDispatcher->addEventListenerWithSceneGraphPriority(touch, this);

  auto* mouse = cocos2d::EventListenerMouse::create();
  mouse->onMouseScroll = [this](cocos2d::Event* event) {
    auto* e = static_cast<cocos2d::EventMouse*>(event);
    const cocos2d::Vec2 local = convertToNodeSpace(e->getLocationInView());
    if (!ContainsLocal(local) || e->getScrollY() == 0.0f) {
      return;
    }
    // Wheel down (negative) shows content further to the right.
    ScrollBy(e->getScrollY() * kWheelStep);
  };
  mouse->onMouseMove = [this](cocos2d::Event* event) {
    auto* e = static_cast<cocos2d::EventMouse*>(event);
    const auto button = e->getMouseButton();
    if (button == cocos2d::EventMouse::MouseButton::BUTTON_MIDDLE ||
        button == cocos2d::EventMouse::MouseButton::BUTTON_RIGHT) {
      if (ContainsLocal(convertToNodeSpace(e->getLocationInView()))) {
        ScrollBy(e->getLocationInView().x -
                 e->getPreviousLocationInView().x);
      }
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(mouse, this);

  Apply();
  return true;
}

void HorizontalScrollArea::SetContentWidth(float width) {
  content_width_ = std::max(0.0f, width);
  content_->setContentSize(
      cocos2d::Size(content_width_, window_size_.height));
  ScrollToLeft();
}

void HorizontalScrollArea::ScrollToLeft() {
  offset_x_ = 0.0f;
  Apply();
}

void HorizontalScrollArea::ScrollBy(float delta) {
  if (content_width_ <= window_size_.width) {
    return;
  }
  offset_x_ += delta;
  Apply();
}

void HorizontalScrollArea::Apply() {
  if (content_ == nullptr || bar_ == nullptr) {
    return;
  }
  const float min_offset =
      std::min(0.0f, window_size_.width - content_width_);
  // Content narrower than the window sits at the left edge.
  const float max_offset =
      std::max(0.0f, window_size_.width - content_width_);
  offset_x_ = std::clamp(offset_x_, min_offset, max_offset);
  content_->setPosition(offset_x_, 0.0f);

  bar_->clear();
  if (content_width_ <= window_size_.width || content_width_ <= 0.0f) {
    return;
  }
  const float track_y = kBarBottom;
  bar_->drawSolidRect(
      cocos2d::Vec2(0.0f, track_y),
      cocos2d::Vec2(window_size_.width, track_y + kBarHeight),
      cocos2d::Color4F(ButtonDisabledColor()));
  const float thumb = std::max(
      kMinThumb, window_size_.width * window_size_.width / content_width_);
  // 0 at the left of the list, 1 at the right.
  const float progress =
      -min_offset > 0.0f ? (max_offset - offset_x_) / -min_offset : 0.0f;
  const float x = (window_size_.width - thumb) * progress;
  bar_->drawSolidRect(cocos2d::Vec2(x, track_y),
                      cocos2d::Vec2(x + thumb, track_y + kBarHeight),
                      cocos2d::Color4F(TitleColor()));
}

bool HorizontalScrollArea::ContainsLocal(
    const cocos2d::Vec2& local_point) const {
  return cocos2d::Rect(0.0f, 0.0f, window_size_.width, window_size_.height)
      .containsPoint(local_point);
}

bool HorizontalScrollArea::IsClippedOut(const cocos2d::Node* node,
                                        const cocos2d::Vec2& world_point) {
  for (const cocos2d::Node* parent = node->getParent(); parent != nullptr;
       parent = parent->getParent()) {
    if (parent->getName() == kScrollAreaName) {
      const auto* area = static_cast<const HorizontalScrollArea*>(parent);
      return !area->ContainsLocal(area->convertToNodeSpace(world_point));
    }
  }
  return false;
}

}  // namespace sts::ui
