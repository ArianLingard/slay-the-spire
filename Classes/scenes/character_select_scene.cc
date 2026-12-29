// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/character_select_scene.h"

#include <algorithm>
#include <new>
#include <string>

#include "cocos2d.h"
#include "run/hero_roster.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/hero_card.h"
#include "ui/horizontal_scroll_area.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

// 英雄卡片及滚动窗口的尺寸来自 ui/hero_card，与联机大厅共用。
using ui::kHeroContentPadding;
using ui::kHeroModuleGap;
using ui::kHeroModuleHeight;
using ui::kHeroModuleWidth;
using ui::kHeroWindowHeight;

void DrawDashedLine(cocos2d::DrawNode* draw, const cocos2d::Vec2& from,
                    const cocos2d::Vec2& to, float dash, float gap,
                    const cocos2d::Color4F& color) {
  const cocos2d::Vec2 delta = to - from;
  const float length = delta.length();
  if (length <= 0.0f) {
    return;
  }
  const cocos2d::Vec2 unit(delta.x / length, delta.y / length);
  for (float start = 0.0f; start < length; start += dash + gap) {
    const float end = std::min(start + dash, length);
    draw->drawSegment(from + unit * start, from + unit * end, 1.5f, color);
  }
}

void DrawDashedRect(cocos2d::DrawNode* draw, const cocos2d::Rect& rect,
                    const cocos2d::Color4F& color) {
  const float right = rect.origin.x + rect.size.width;
  const float top = rect.origin.y + rect.size.height;
  DrawDashedLine(draw, cocos2d::Vec2(rect.origin.x, rect.origin.y),
                 cocos2d::Vec2(right, rect.origin.y), 14.0f, 9.0f, color);
  DrawDashedLine(draw, cocos2d::Vec2(rect.origin.x, top),
                 cocos2d::Vec2(right, top), 14.0f, 9.0f, color);
  DrawDashedLine(draw, cocos2d::Vec2(rect.origin.x, rect.origin.y),
                 cocos2d::Vec2(rect.origin.x, top), 14.0f, 9.0f, color);
  DrawDashedLine(draw, cocos2d::Vec2(right, rect.origin.y),
                 cocos2d::Vec2(right, top), 14.0f, 9.0f, color);
}

// The dashed module at the far right that opens the custom hero editor.
void AddCustomModule(cocos2d::Node* content, int index) {
  const float center_x =
      kHeroContentPadding + kHeroModuleWidth / 2.0f +
      static_cast<float>(index) * (kHeroModuleWidth + kHeroModuleGap);
  const float center_y = kHeroWindowHeight / 2.0f;

  auto* panel = cocos2d::Node::create();
  if (panel == nullptr) {
    return;
  }
  panel->setContentSize(cocos2d::Size(kHeroModuleWidth, kHeroModuleHeight));
  panel->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
  panel->setPosition(center_x, center_y);
  content->addChild(panel);

  auto* draw = cocos2d::DrawNode::create();
  if (draw != nullptr) {
    DrawDashedRect(draw,
                   cocos2d::Rect(0.0f, 0.0f, kHeroModuleWidth, kHeroModuleHeight),
                   cocos2d::Color4F(ui::ButtonBorderColor()));
    const float middle = kHeroModuleWidth / 2.0f;
    draw->drawSegment(cocos2d::Vec2(middle - 34.0f, 272.0f),
                      cocos2d::Vec2(middle + 34.0f, 272.0f), 4.0f,
                      cocos2d::Color4F(ui::TitleColor()));
    draw->drawSegment(cocos2d::Vec2(middle, 238.0f),
                      cocos2d::Vec2(middle, 306.0f), 4.0f,
                      cocos2d::Color4F(ui::TitleColor()));
    panel->addChild(draw);
  }

  ui::AddLabel(panel, "自定义英雄", 30.0f, ui::TitleColor(),
               cocos2d::Vec2(kHeroModuleWidth / 2.0f, 170.0f));
  ui::AddLabel(panel, "设置名称与属性", 20.0f, ui::TextColor(),
               cocos2d::Vec2(kHeroModuleWidth / 2.0f, 120.0f));
  ui::AddLabel(panel, "自由搭配已有卡组", 20.0f, ui::TextColor(),
               cocos2d::Vec2(kHeroModuleWidth / 2.0f, 90.0f));
  ui::AddLabel(panel, "点击创建", 20.0f, ui::EnergyColor(),
               cocos2d::Vec2(kHeroModuleWidth / 2.0f, 28.0f));

  auto contains = [panel](const cocos2d::Vec2& world_point) {
    const cocos2d::Vec2 local = panel->convertToNodeSpace(world_point);
    const cocos2d::Rect bounds(0.0f, 0.0f, kHeroModuleWidth, kHeroModuleHeight);
    return panel->isVisible() && bounds.containsPoint(local) &&
           !ui::HorizontalScrollArea::IsClippedOut(panel, world_point);
  };
  auto* touch = cocos2d::EventListenerTouchOneByOne::create();
  touch->setSwallowTouches(true);
  touch->onTouchBegan = [contains](cocos2d::Touch* t, cocos2d::Event*) {
    return contains(t->getLocation());
  };
  touch->onTouchEnded = [contains](cocos2d::Touch* t, cocos2d::Event*) {
    if (contains(t->getLocation())) {
      GoTo(SceneId::kCustomHero);
    }
  };
  cocos2d::Director::getInstance()
      ->getEventDispatcher()
      ->addEventListenerWithSceneGraphPriority(touch, panel);
}

}  // namespace

CharacterSelectScene* CharacterSelectScene::Create() {
  auto* scene = new (std::nothrow) CharacterSelectScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool CharacterSelectScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "选择英雄");
  ui::AddLabel(this, "滚轮左右滑动查看全部英雄，点击英雄后选择地图",
               ui::kBodyFontSize, ui::MutedTextColor(),
               cocos2d::Vec2(ui::kDesignWidth / 2.0f, 606.0f));

  ui::HorizontalScrollArea* area = ui::HorizontalScrollArea::Create(
      cocos2d::Size(ui::kHeroWindowWidth, kHeroWindowHeight));
  if (area != nullptr) {
    area->setPosition(ui::kHeroWindowX, ui::kHeroWindowY);
    addChild(area);
  }

  const int module_count = run::HeroSlotCount() + 1;
  if (area != nullptr) {
    area->SetContentWidth(ui::HeroContentWidth(module_count));
  }
  cocos2d::Node* content = area != nullptr ? area->content() : nullptr;
  if (content != nullptr) {
    for (int slot = 0; slot < run::HeroSlotCount(); ++slot) {
      ui::AddHeroModule(content, run::HeroForSlot(slot), slot, slot, false,
                        [hero = run::HeroForSlot(slot)]() {
                          SetSelectedHero(hero);
                          GoTo(SceneId::kMapSelect);
                        });
    }
    AddCustomModule(content, run::HeroSlotCount());
  }

  ui::AddSizedButton(this, "返回主菜单", cocos2d::Size(240.0f, 56.0f),
                     cocos2d::Vec2(ui::kDesignWidth / 2.0f, 60.0f),
                     []() { GoTo(SceneId::kMainMenu); }, 26.0f);
  return true;
}

}  // namespace sts::scenes
