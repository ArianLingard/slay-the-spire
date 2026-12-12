// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/card_view.h"

#include <new>
#include <string>
#include <utility>

#include "cocos2d.h"
#include "combat/card.h"
#include "ui/ui_theme.h"

namespace sts::ui {

CardView* CardView::Create(const combat::Card& card, bool affordable,
                           bool selected, std::function<void()> on_click) {
  auto* view = new (std::nothrow) CardView();
  if (view != nullptr &&
      view->Init(card, affordable, selected, std::move(on_click))) {
    view->autorelease();
    return view;
  }
  delete view;
  return nullptr;
}

bool CardView::Init(const combat::Card& card, bool affordable, bool selected,
                    std::function<void()> on_click) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  on_click_ = std::move(on_click);
  const cocos2d::Size size(kCardWidth, kCardHeight);
  setContentSize(size);
  setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

  cocos2d::Color4B body = card.kind() == combat::CardKind::kAttack
                              ? AttackCardColor()
                              : SkillCardColor();
  if (!affordable) {
    body = ButtonDisabledColor();
  }
  auto* draw = cocos2d::DrawNode::create();
  draw->drawSolidRect(cocos2d::Vec2::ZERO,
                      cocos2d::Vec2(size.width, size.height),
                      cocos2d::Color4F(body));
  draw->drawRect(cocos2d::Vec2::ZERO, cocos2d::Vec2(size.width, size.height),
                 cocos2d::Color4F(affordable ? ButtonBorderColor()
                                             : MutedTextColor()));
  if (selected) {
    draw->drawRect(cocos2d::Vec2(-3.0f, -3.0f),
                   cocos2d::Vec2(size.width + 3.0f, size.height + 3.0f),
                   cocos2d::Color4F(TitleColor()));
    draw->drawRect(cocos2d::Vec2(-4.0f, -4.0f),
                   cocos2d::Vec2(size.width + 4.0f, size.height + 4.0f),
                   cocos2d::Color4F(TitleColor()));
  }
  draw->drawDot(cocos2d::Vec2(18.0f, size.height - 18.0f), 15.0f,
                cocos2d::Color4F(cocos2d::Color4B(30, 30, 40, 255)));
  addChild(draw);

  const cocos2d::Color4B text_color = affordable ? TextColor()
                                                 : MutedTextColor();
  auto* cost = cocos2d::Label::createWithTTF(std::to_string(card.cost()),
                                             kFontPath, kBodyFontSize);
  auto* name = cocos2d::Label::createWithTTF(card.name(), kFontPath,
                                             kButtonFontSize - 4.0f);
  auto* description = cocos2d::Label::createWithTTF(
      card.Description(), kFontPath, kSmallFontSize,
      cocos2d::Size(size.width - 16.0f, 70.0f), cocos2d::TextHAlignment::CENTER,
      cocos2d::TextVAlignment::TOP);
  if (cost == nullptr || name == nullptr || description == nullptr) {
    return false;
  }
  cost->setTextColor(affordable ? EnergyColor() : MutedTextColor());
  cost->setPosition(18.0f, size.height - 18.0f);
  name->setTextColor(text_color);
  name->setPosition(size.width / 2, size.height - 62.0f);
  description->setTextColor(text_color);
  description->setPosition(size.width / 2, 52.0f);
  addChild(cost, 1);
  addChild(name, 1);
  addChild(description, 1);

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
  return true;
}

bool CardView::ContainsWorldPoint(const cocos2d::Vec2& world_point) const {
  const cocos2d::Vec2 local = convertToNodeSpace(world_point);
  const cocos2d::Size size = getContentSize();
  const cocos2d::Rect bounds(0.0f, 0.0f, size.width, size.height);
  return bounds.containsPoint(local);
}

}  // namespace sts::ui
