// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/card_view.h"

#include <new>
#include <string>
#include <utility>

#include "cocos2d.h"
#include "combat/card.h"
#include "ui/scroll_area.h"
#include "ui/ui_theme.h"

namespace sts::ui {

CardView* CardView::Create(const combat::Card& card, bool affordable,
                           bool selected, std::function<void()> on_click) {
  return Create(card.name(), card.cost(), card.kind(), card.Description(),
                affordable, selected, std::move(on_click));
}

CardView* CardView::Create(const std::string& name, int cost,
                           combat::CardKind kind,
                           const std::string& description, bool affordable,
                           bool selected, std::function<void()> on_click) {
  auto* view = new (std::nothrow) CardView();
  if (view != nullptr &&
      view->Init(name, cost, kind, description, affordable, selected,
                 std::move(on_click))) {
    view->autorelease();
    return view;
  }
  delete view;
  return nullptr;
}

bool CardView::Init(const std::string& name, int cost,
                    combat::CardKind kind, const std::string& description,
                    bool affordable, bool selected,
                    std::function<void()> on_click) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  on_click_ = std::move(on_click);
  const cocos2d::Size size(kCardWidth, kCardHeight);
  setContentSize(size);
  setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

  cocos2d::Color4B body = SkillCardColor();
  switch (kind) {
    case combat::CardKind::kAttack:
      body = AttackCardColor();
      break;
    case combat::CardKind::kSkill:
      break;
    case combat::CardKind::kRecovery:
      body = RecoveryCardColor();
      break;
    case combat::CardKind::kEquipment:
      body = EquipmentCardColor();
      break;
  }
  const bool yellow = affordable && kind == combat::CardKind::kSkill &&
                      (name == "疾走" || name == "狂袭");
  if (yellow) {
    body = cocos2d::Color4B(244, 202, 76, 255);
  }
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

  const auto text_color = yellow ? cocos2d::Color4B(42, 32, 12, 255)
                                 : (affordable ? TextColor() : MutedTextColor());
  auto* cost_label = cocos2d::Label::createWithTTF(
      std::to_string(cost), kFontPath, kBodyFontSize);
  auto* name_label = cocos2d::Label::createWithTTF(name, kFontPath,
                                                   kButtonFontSize - 6.0f);
  // Leave room for seven Chinese characters on an explicit detail line.
  const float description_size = description.find('\n') == std::string::npos
                                     ? kSmallFontSize - 3.0f : 14.0f;
  auto* description_label = cocos2d::Label::createWithTTF(
      description, kFontPath, description_size,
      cocos2d::Size(size.width - 12.0f, 84.0f), cocos2d::TextHAlignment::CENTER,
      cocos2d::TextVAlignment::TOP);
  if (cost_label == nullptr || name_label == nullptr ||
      description_label == nullptr) {
    return false;
  }
  cost_label->setTextColor(affordable ? EnergyColor() : MutedTextColor());
  cost_label->setPosition(18.0f, size.height - 18.0f);
  name_label->setTextColor(text_color);
  name_label->setPosition(size.width / 2, size.height - 56.0f);
  description_label->setTextColor(text_color);
  description_label->setPosition(size.width / 2, 46.0f);
  addChild(cost_label, 1);
  addChild(name_label, 1);
  addChild(description_label, 1);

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
  if (ScrollArea::IsClippedOut(this, world_point)) return false;
  const cocos2d::Vec2 local = convertToNodeSpace(world_point);
  const cocos2d::Size size = getContentSize();
  const cocos2d::Rect bounds(0.0f, 0.0f, size.width, size.height);
  return bounds.containsPoint(local);
}

}  // namespace sts::ui
