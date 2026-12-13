// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/scroll_area.h"

#include <algorithm>
#include <new>

#include "cocos2d.h"
#include "ui/ui_theme.h"

namespace sts::ui {

namespace {

constexpr char kScrollAreaName[] = "scroll_area";
constexpr float kWheelStep = 70.0f;
constexpr float kBarWidth = 5.0f;
constexpr float kBarRight = 3.0f;
constexpr float kMinThumb = 40.0f;

}  // namespace

ScrollArea* ScrollArea::Create(const cocos2d::Size& size) {
  auto* area = new (std::nothrow) ScrollArea();
  if (area != nullptr && area->Init(size)) {
    area->autorelease();
    return area;
  }
  delete area;
  return nullptr;
}

bool ScrollArea::Init(const cocos2d::Size& size) {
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
      ScrollBy(t->getLocation().y - t->getPreviousLocation().y);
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
    // Wheel down (negative) shows content further down the list.
    ScrollBy(e->getScrollY() * kWheelStep);
  };
  mouse->onMouseMove = [this](cocos2d::Event* event) {
    auto* e = static_cast<cocos2d::EventMouse*>(event);
    const auto button = e->getMouseButton();
    if (button == cocos2d::EventMouse::MouseButton::BUTTON_MIDDLE ||
        button == cocos2d::EventMouse::MouseButton::BUTTON_RIGHT) {
      if (ContainsLocal(convertToNodeSpace(e->getLocationInView()))) {
        ScrollBy(e->getLocationInView().y -
                 e->getPreviousLocationInView().y);
      }
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(mouse, this);

  Apply();
  return true;
}

void ScrollArea::SetContentHeight(float height) {
  content_height_ = std::max(0.0f, height);
  content_->setContentSize(
      cocos2d::Size(window_size_.width, content_height_));
  ScrollToTop();
}

void ScrollArea::ScrollToTop() {
  offset_y_ = window_size_.height - content_height_;
  Apply();
}

void ScrollArea::ScrollBy(float delta) {
  if (content_height_ <= window_size_.height) {
    return;
  }
  offset_y_ += delta;
  Apply();
}

void ScrollArea::Apply() {
  if (content_ == nullptr || bar_ == nullptr) {
    return;
  }
  const float min_offset =
      std::min(0.0f, window_size_.height - content_height_);
  // A short list sits at the top of the window instead of the bottom.
  const float max_offset =
      std::max(0.0f, window_size_.height - content_height_);
  offset_y_ = std::clamp(offset_y_, min_offset, max_offset);
  content_->setPosition(0.0f, offset_y_);

  bar_->clear();
  if (content_height_ <= window_size_.height || content_height_ <= 0.0f) {
    return;
  }
  const float track_x = window_size_.width - kBarRight - kBarWidth;
  bar_->drawSolidRect(
      cocos2d::Vec2(track_x, 0.0f),
      cocos2d::Vec2(track_x + kBarWidth, window_size_.height),
      cocos2d::Color4F(ButtonDisabledColor()));
  const float thumb = std::max(
      kMinThumb, window_size_.height * window_size_.height / content_height_);
  // 0 at the top of the list, 1 at the bottom.
  const float progress = min_offset < 0.0f
                             ? (offset_y_ - min_offset) / -min_offset
                             : 0.0f;
  const float y = (window_size_.height - thumb) * (1.0f - progress);
  bar_->drawSolidRect(cocos2d::Vec2(track_x, y),
                      cocos2d::Vec2(track_x + kBarWidth, y + thumb),
                      cocos2d::Color4F(TitleColor()));
}

bool ScrollArea::ContainsLocal(const cocos2d::Vec2& local_point) const {
  return cocos2d::Rect(0.0f, 0.0f, window_size_.width, window_size_.height)
      .containsPoint(local_point);
}

bool ScrollArea::IsClippedOut(const cocos2d::Node* node,
                              const cocos2d::Vec2& world_point) {
  for (const cocos2d::Node* parent = node->getParent(); parent != nullptr;
       parent = parent->getParent()) {
    if (parent->getName() == kScrollAreaName) {
      const auto* area = static_cast<const ScrollArea*>(parent);
      return !area->ContainsLocal(area->convertToNodeSpace(world_point));
    }
  }
  return false;
}

}  // namespace sts::ui
