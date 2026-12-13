// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/card_gallery_scene.h"

#include <cstddef>
#include <new>
#include <string>

#include "cocos2d.h"
#include "gallery/card_catalog.h"
#include "scenes/scene_manager.h"
#include "ui/card_view.h"
#include "ui/scene_widgets.h"
#include "ui/scroll_area.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr std::size_t kColumns = 7;
constexpr float kFirstColumnX = 76.0f;
constexpr float kColumnStep = 138.0f;
constexpr float kRowStep = 190.0f;

// The deck icon in the right margin. The node is anchored at its bottom-left
// so its children can use plain 0..200, 0..280 coordinates.
constexpr float kDeckIconX = 1050.0f;
constexpr float kDeckIconY = 230.0f;
constexpr float kDeckIconWidth = 200.0f;
constexpr float kDeckIconHeight = 280.0f;

void AddDeckIcon(cocos2d::Node* parent) {
  auto* icon = cocos2d::Node::create();
  if (icon == nullptr) {
    return;
  }
  icon->setContentSize(
      cocos2d::Size(kDeckIconWidth, kDeckIconHeight));
  icon->setPosition(kDeckIconX, kDeckIconY);
  parent->addChild(icon);

  auto* draw = cocos2d::DrawNode::create();
  if (draw != nullptr) {
    // Three cards fanned out towards the back.
    draw->drawSolidRect(cocos2d::Vec2(44.0f, 100.0f),
                        cocos2d::Vec2(144.0f, 260.0f),
                        cocos2d::Color4F(ui::ButtonDisabledColor()));
    draw->drawRect(cocos2d::Vec2(44.0f, 100.0f),
                   cocos2d::Vec2(144.0f, 260.0f),
                   cocos2d::Color4F(ui::MutedTextColor()));
    draw->drawSolidRect(cocos2d::Vec2(50.0f, 86.0f),
                        cocos2d::Vec2(150.0f, 246.0f),
                        cocos2d::Color4F(ui::ButtonColor()));
    draw->drawRect(cocos2d::Vec2(50.0f, 86.0f),
                   cocos2d::Vec2(150.0f, 246.0f),
                   cocos2d::Color4F(ui::ButtonBorderColor()));
    draw->drawSolidRect(cocos2d::Vec2(56.0f, 72.0f),
                        cocos2d::Vec2(156.0f, 232.0f),
                        cocos2d::Color4F(ui::SkillCardColor()));
    draw->drawRect(cocos2d::Vec2(56.0f, 72.0f),
                   cocos2d::Vec2(156.0f, 232.0f),
                   cocos2d::Color4F(ui::TitleColor()));
    draw->drawDot(cocos2d::Vec2(106.0f, 152.0f), 24.0f,
                  cocos2d::Color4F(ui::TitleColor()));
    draw->drawDot(cocos2d::Vec2(106.0f, 152.0f), 16.0f,
                  cocos2d::Color4F(ui::SkillCardColor()));
    icon->addChild(draw);
  }
  ui::AddLabel(icon, "卡组", 28.0f, ui::TitleColor(),
               cocos2d::Vec2(100.0f, 46.0f));
  ui::AddLabel(icon, "点击进入", 16.0f, ui::MutedTextColor(),
               cocos2d::Vec2(100.0f, 14.0f));

  auto* touch = cocos2d::EventListenerTouchOneByOne::create();
  touch->setSwallowTouches(true);
  touch->onTouchBegan = [icon](cocos2d::Touch* t, cocos2d::Event*) {
    return icon->isVisible() &&
           icon->getBoundingBox().containsPoint(t->getLocation());
  };
  touch->onTouchEnded = [icon](cocos2d::Touch* t, cocos2d::Event*) {
    if (icon->getBoundingBox().containsPoint(t->getLocation())) {
      GoTo(SceneId::kDecks);
    }
  };
  cocos2d::Director::getInstance()
      ->getEventDispatcher()
      ->addEventListenerWithSceneGraphPriority(touch, icon);
}

}  // namespace

CardGalleryScene* CardGalleryScene::Create() {
  auto* scene = new (std::nothrow) CardGalleryScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool CardGalleryScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "卡组图册");
  ui::AddSizedButton(this, "返回主菜单", cocos2d::Size(200.0f, 52.0f),
                     cocos2d::Vec2(120.0f, 665.0f),
                     []() { GoTo(SceneId::kMainMenu); }, 24.0f);
  ui::AddLeftLabel(this, "红色主动  ·  蓝色被动  ·  绿色技能  ·  灰色消耗（本局仅一次）     滚轮浏览，点击查看详情",
                   ui::kSmallFontSize, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, 612.0f));

  auto* divider = cocos2d::DrawNode::create();
  if (divider != nullptr) {
    divider->drawSegment(cocos2d::Vec2(1020.0f, 120.0f),
                         cocos2d::Vec2(1020.0f, 600.0f), 1.0f,
                         cocos2d::Color4F(ui::ButtonBorderColor()));
    addChild(divider, -1);
  }
  AddDeckIcon(this);
  const auto& entries = gallery::CardCatalog::Default().entries();
  auto* scroll = ui::ScrollArea::Create(cocos2d::Size(996.0f, 560.0f));
  if (scroll == nullptr) return false;
  scroll->setPosition(12.0f, 20.0f);
  addChild(scroll);
  grid_ = scroll;
  const auto rows = (entries.size() + kColumns - 1) / kColumns;
  const float height = kRowStep * static_cast<float>(rows);
  scroll->SetContentHeight(height);

  for (std::size_t i = 0; i < entries.size(); ++i) {
    const gallery::CardEntry& entry = entries[i];
    const float x =
        kFirstColumnX + kColumnStep * static_cast<float>(i % kColumns);
    const float y =
        height - kRowStep * (0.5f + static_cast<float>(i / kColumns));
    auto* view = ui::CardView::Create(
        entry.name, entry.cost, entry.kind, entry.description, true, false,
        [this, i]() {
          selected_ = static_cast<int>(i);
          RequestRebuild();
        });
    if (view != nullptr) {
      view->setPosition(x, y);
      scroll->content()->addChild(view);
    }
  }

  return true;
}

void CardGalleryScene::Rebuild() {
  // Keep the grid alive so closing a preview preserves its scroll offset.
  if (preview_ != nullptr) {
    preview_->removeFromParent();
    preview_ = nullptr;
    _eventDispatcher->resumeEventListenersForTarget(grid_, true);
  }
  const auto& entries = gallery::CardCatalog::Default().entries();
  if (selected_ < 0 || selected_ >= static_cast<int>(entries.size())) {
    return;
  }

  const gallery::CardEntry& entry = entries[selected_];
  const float center_x = ui::kDesignWidth / 2.0f;
  auto* overlay = cocos2d::LayerColor::create(cocos2d::Color4B(0, 0, 0, 215));
  if (overlay == nullptr) {
    return;
  }
  _eventDispatcher->pauseEventListenersForTarget(grid_, true);
  preview_ = overlay;
  addChild(overlay, 20);

  auto* view = ui::CardView::Create(entry.name, entry.cost, entry.kind,
                                    entry.description, true, false, []() {});
  if (view != nullptr) {
    view->setScale(1.8f);
    view->setPosition(center_x, 410.0f);
    overlay->addChild(view);
  }
  ui::AddLabel(overlay, "卡牌详情", 34.0f, ui::TitleColor(),
               cocos2d::Vec2(center_x, 682.0f));
  auto* detail = ui::AddLabel(overlay, entry.detail, 24.0f, ui::TextColor(),
                              cocos2d::Vec2(center_x, 612.0f));
  if (detail != nullptr) {
    detail->setMaxLineWidth(1000.0f);
    detail->setAlignment(cocos2d::TextHAlignment::CENTER);
  }
  ui::AddLabel(overlay, "点击空白处也可关闭", 18.0f, ui::MutedTextColor(),
               cocos2d::Vec2(center_x, 72.0f));
  ui::AddSizedButton(overlay, "关闭", cocos2d::Size(200.0f, 52.0f),
                     cocos2d::Vec2(center_x, 122.0f),
                     [this]() {
                       selected_ = -1;
                       RequestRebuild();
                     },
                     26.0f);

  auto* touch = cocos2d::EventListenerTouchOneByOne::create();
  touch->setSwallowTouches(true);
  touch->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) { return true; };
  touch->onTouchEnded = [this](cocos2d::Touch*, cocos2d::Event*) {
    selected_ = -1;
    RequestRebuild();
  };
  cocos2d::Director::getInstance()
      ->getEventDispatcher()
      ->addEventListenerWithSceneGraphPriority(touch, overlay);
}

}  // namespace sts::scenes
