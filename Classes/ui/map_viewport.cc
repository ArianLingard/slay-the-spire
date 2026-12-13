// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/map_viewport.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <new>
#include <utility>

#include "cocos2d.h"
#include "ui/menu_button.h"
#include "ui/ui_theme.h"

namespace sts::ui {

namespace {

constexpr char kViewportName[] = "map_viewport";
constexpr float kMinZoom = 0.15f;
constexpr float kMaxZoom = 3.0f;
constexpr float kMargin = 30.0f;
constexpr float kWheelStep = 1.12f;
constexpr float kButtonZoomStep = 1.25f;
constexpr float kKeyPanStep = 80.0f;

}  // namespace

MapViewport* MapViewport::Create(const cocos2d::Rect& area,
                                 const cocos2d::Size& content_size,
                                 MapViewState* state) {
  auto* viewport = new (std::nothrow) MapViewport();
  if (viewport != nullptr && viewport->Init(area, content_size, state)) {
    viewport->autorelease();
    return viewport;
  }
  delete viewport;
  return nullptr;
}

bool MapViewport::Init(const cocos2d::Rect& area,
                       const cocos2d::Size& content_size,
                       MapViewState* state) {
  if (!cocos2d::Node::init() || state == nullptr) {
    return false;
  }
  setName(kViewportName);
  state_ = state;
  content_size_ = content_size;
  window_size_ = area.size;
  setPosition(area.origin);
  setClippingRegion(cocos2d::Rect(0.0f, 0.0f, area.size.width,
                                  area.size.height));

  content_ = cocos2d::Node::create();
  content_->setAnchorPoint(cocos2d::Vec2::ZERO);
  addChild(content_);

  if (state_->auto_fit) {
    FitAll();
  } else {
    Apply();
  }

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
      Pan(t->getLocation() - t->getPreviousLocation());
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
    // Scrolling away from the player (negative) zooms in.
    ZoomAt(std::pow(kWheelStep, -e->getScrollY()), local);
  };
  mouse->onMouseMove = [this](cocos2d::Event* event) {
    auto* e = static_cast<cocos2d::EventMouse*>(event);
    const auto button = e->getMouseButton();
    if (button == cocos2d::EventMouse::MouseButton::BUTTON_MIDDLE ||
        button == cocos2d::EventMouse::MouseButton::BUTTON_RIGHT) {
      if (ContainsLocal(convertToNodeSpace(e->getLocationInView()))) {
        Pan(e->getLocationInView() - e->getPreviousLocationInView());
      }
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(mouse, this);

  auto* keyboard = cocos2d::EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode key,
                                  cocos2d::Event*) {
    using Key = cocos2d::EventKeyboard::KeyCode;
    if (key == Key::KEY_LEFT_ARROW) {
      Pan(cocos2d::Vec2(kKeyPanStep, 0.0f));
    } else if (key == Key::KEY_RIGHT_ARROW) {
      Pan(cocos2d::Vec2(-kKeyPanStep, 0.0f));
    } else if (key == Key::KEY_UP_ARROW) {
      Pan(cocos2d::Vec2(0.0f, -kKeyPanStep));
    } else if (key == Key::KEY_DOWN_ARROW) {
      Pan(cocos2d::Vec2(0.0f, kKeyPanStep));
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(keyboard, this);

  AddControls();
  return true;
}

void MapViewport::AddControls() {
  const float top = window_size_.height - 24.0f;
  const float right = window_size_.width;
  auto add = [this, top](const char* text, const cocos2d::Size& size, float x,
                         std::function<void()> on_click) {
    auto* button = MenuButton::Create(text, size, std::move(on_click), 20.0f);
    if (button != nullptr) {
      button->setPosition(x, top);
      addChild(button, 5);
    }
  };
  add("适应", cocos2d::Size(76.0f, 34.0f), right - 48.0f,
      [this]() {
        FitAll();
        if (on_fit_) on_fit_();
      });
  const cocos2d::Vec2 middle(window_size_.width / 2.0f,
                             window_size_.height / 2.0f);
  add("＋", cocos2d::Size(40.0f, 34.0f), right - 116.0f,
      [this, middle]() { ZoomAt(kButtonZoomStep, middle); });
  add("－", cocos2d::Size(40.0f, 34.0f), right - 164.0f,
      [this, middle]() { ZoomAt(1.0f / kButtonZoomStep, middle); });

  if (!state_->show_hint) return;
  auto* hint = cocos2d::Label::createWithTTF(
      "滚轮缩放 · 拖动空白处或用方向键平移 · 适应=显示全部", kFontPath, 16.0f);
  if (hint != nullptr) {
    hint->setTextColor(MutedTextColor());
    hint->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
    hint->setPosition(10.0f, 14.0f);
    addChild(hint, 5);
  }
}

void MapViewport::FitAll() {
  float scale = 1.0f;  // Never enlarge a small map past its natural size.
  if (content_size_.width > 0.0f && content_size_.height > 0.0f) {
    const float across = (window_size_.width - 2 * kMargin) /
                         content_size_.width;
    const float down = (window_size_.height - 2 * kMargin) /
                       content_size_.height;
    scale = std::min(scale, std::min(across, down));
  }
  state_->scale = std::max(kMinZoom, scale);
  state_->offset = cocos2d::Vec2::ZERO;  // Apply() centers a small map.
  state_->auto_fit = true;
  Apply();
}

void MapViewport::ZoomAt(float factor, const cocos2d::Vec2& local_center) {
  const float scale = std::clamp(state_->scale * factor, kMinZoom, kMaxZoom);
  const float applied = scale / state_->scale;
  state_->offset = local_center - (local_center - state_->offset) * applied;
  state_->scale = scale;
  state_->auto_fit = false;
  Apply();
}

void MapViewport::Pan(const cocos2d::Vec2& delta) {
  state_->offset += delta;
  state_->auto_fit = false;
  Apply();
}

void MapViewport::Apply() {
  const float width = content_size_.width * state_->scale;
  const float height = content_size_.height * state_->scale;
  cocos2d::Vec2 offset = state_->offset;
  if (width + 2 * kMargin <= window_size_.width) {
    offset.x = (window_size_.width - width) / 2.0f;  // Small: centered.
  } else {
    offset.x = std::clamp(offset.x, window_size_.width - width - kMargin,
                          kMargin);
  }
  if (height + 2 * kMargin <= window_size_.height) {
    offset.y = (window_size_.height - height) / 2.0f;
  } else {
    offset.y = std::clamp(offset.y, window_size_.height - height - kMargin,
                          kMargin);
  }
  state_->offset = offset;
  content_->setScale(state_->scale);
  content_->setPosition(offset);
}

bool MapViewport::ContainsLocal(const cocos2d::Vec2& local_point) const {
  return cocos2d::Rect(0.0f, 0.0f, window_size_.width, window_size_.height)
      .containsPoint(local_point);
}

bool MapViewport::IsClippedOut(const cocos2d::Node* node,
                               const cocos2d::Vec2& world_point) {
  for (const cocos2d::Node* parent = node->getParent(); parent != nullptr;
       parent = parent->getParent()) {
    if (parent->getName() == kViewportName) {
      const auto* viewport = static_cast<const MapViewport*>(parent);
      return !viewport->ContainsLocal(
          viewport->convertToNodeSpace(world_point));
    }
  }
  return false;
}

}  // namespace sts::ui
