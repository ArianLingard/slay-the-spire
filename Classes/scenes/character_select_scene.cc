// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/character_select_scene.h"

#include <algorithm>
#include <cstddef>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "cocos2d.h"
#include "gallery/card_catalog.h"
#include "gallery/deck_library.h"
#include "run/hero_roster.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/horizontal_scroll_area.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kModuleWidth = 260.0f;
constexpr float kModuleHeight = 400.0f;
constexpr float kModuleGap = 30.0f;
constexpr float kContentPadding = 40.0f;

constexpr float kWindowX = 25.0f;
constexpr float kWindowY = 110.0f;
constexpr float kWindowWidth = 1230.0f;  // Wide enough to peek at the next card.
constexpr float kWindowHeight = 460.0f;

// The preset deck whose id is `deck_id`, or nullptr.
const gallery::DeckEntry* PresetDeck(int deck_id) {
  for (const gallery::DeckEntry& deck : gallery::PresetDecks()) {
    if (deck.id == deck_id) {
      return &deck;
    }
  }
  return nullptr;
}

// "打击×5 防御×4 重击×1" for the cards of `deck`, in first-seen order.
std::string DeckComposition(const gallery::DeckEntry& deck) {
  const gallery::CardCatalog& catalog = gallery::CardCatalog::Default();
  std::vector<std::pair<std::string, int>> counts;
  for (const std::string& id : deck.card_ids) {
    const gallery::CardEntry* entry = catalog.Find(id);
    const std::string name = entry != nullptr ? entry->name : id;
    auto it = std::find_if(
        counts.begin(), counts.end(),
        [&name](const std::pair<std::string, int>& pair) {
          return pair.first == name;
        });
    if (it != counts.end()) {
      ++it->second;
    } else {
      counts.emplace_back(name, 1);
    }
  }
  std::string out;
  for (const auto& pair : counts) {
    if (!out.empty()) {
      out += "  ";
    }
    out += pair.first + "×" + std::to_string(pair.second);
  }
  return out;
}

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

// The card-like module of one preset hero. The whole module is a button so
// clicking anywhere on it picks the hero.
void AddHeroModule(cocos2d::Node* content, const run::HeroTemplate& hero,
                   int slot, int index) {
  const float center_x =
      kContentPadding + kModuleWidth / 2.0f +
      static_cast<float>(index) * (kModuleWidth + kModuleGap);
  const float center_y = kWindowHeight / 2.0f;
  auto* button = ui::AddSizedButton(
      content, " ", cocos2d::Size(kModuleWidth, kModuleHeight),
      cocos2d::Vec2(center_x, center_y),
      [hero]() {
        SetSelectedHero(hero);
        GoTo(SceneId::kMapSelect);
      },
      20.0f);
  if (button == nullptr) {
    return;
  }

  const float middle = kModuleWidth / 2.0f;
  ui::AddLabel(button, "栏位 " + std::to_string(slot + 1), 18.0f,
               ui::MutedTextColor(), cocos2d::Vec2(middle, 372.0f));
  ui::AddLabel(button, hero.name, 34.0f, ui::TitleColor(),
               cocos2d::Vec2(middle, 328.0f));
  ui::AddLabel(button,
               "生命 " + std::to_string(hero.max_hp) + "   能量 " +
                   std::to_string(hero.base_energy),
               22.0f, ui::TextColor(), cocos2d::Vec2(middle, 280.0f));

  cocos2d::Label* role =
      ui::AddLabel(button, hero.role, ui::kSmallFontSize, ui::TitleColor(),
                   cocos2d::Vec2(middle, 240.0f));
  if (role != nullptr) {
    role->setLineBreakWithoutSpace(true);
    role->setMaxLineWidth(230.0f);
    role->setAlignment(cocos2d::TextHAlignment::CENTER);
  }

  auto* line = cocos2d::DrawNode::create();
  if (line != nullptr) {
    line->drawSegment(cocos2d::Vec2(20.0f, 202.0f),
                      cocos2d::Vec2(kModuleWidth - 20.0f, 202.0f), 1.0f,
                      cocos2d::Color4F(ui::MutedTextColor()));
    button->addChild(line);
  }

  const gallery::DeckEntry* deck = PresetDeck(hero.deck_id);
  ui::AddLabel(button, "初始卡组", 18.0f, ui::MutedTextColor(),
               cocos2d::Vec2(middle, 178.0f));
  ui::AddLabel(button, deck != nullptr ? deck->name : "未找到卡组", 22.0f,
               ui::TextColor(), cocos2d::Vec2(middle, 148.0f));
  if (deck != nullptr) {
    cocos2d::Label* composition = ui::AddLabel(
        button, DeckComposition(*deck), 18.0f, ui::MutedTextColor(),
        cocos2d::Vec2(middle, 106.0f));
    if (composition != nullptr) {
      composition->setLineBreakWithoutSpace(true);
      composition->setMaxLineWidth(232.0f);
      composition->setAlignment(cocos2d::TextHAlignment::CENTER);
    }
    ui::AddLabel(button,
                 "共 " + std::to_string(deck->card_ids.size()) + " 张", 18.0f,
                 ui::MutedTextColor(), cocos2d::Vec2(middle, 62.0f));
  }
  ui::AddLabel(button, "点击选择", 20.0f, ui::EnergyColor(),
               cocos2d::Vec2(middle, 28.0f));
}

// The dashed module at the far right that opens the custom hero editor.
void AddCustomModule(cocos2d::Node* content, int index) {
  const float center_x =
      kContentPadding + kModuleWidth / 2.0f +
      static_cast<float>(index) * (kModuleWidth + kModuleGap);
  const float center_y = kWindowHeight / 2.0f;

  auto* panel = cocos2d::Node::create();
  if (panel == nullptr) {
    return;
  }
  panel->setContentSize(cocos2d::Size(kModuleWidth, kModuleHeight));
  panel->setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));
  panel->setPosition(center_x, center_y);
  content->addChild(panel);

  auto* draw = cocos2d::DrawNode::create();
  if (draw != nullptr) {
    DrawDashedRect(draw,
                   cocos2d::Rect(0.0f, 0.0f, kModuleWidth, kModuleHeight),
                   cocos2d::Color4F(ui::ButtonBorderColor()));
    const float middle = kModuleWidth / 2.0f;
    draw->drawSegment(cocos2d::Vec2(middle - 34.0f, 272.0f),
                      cocos2d::Vec2(middle + 34.0f, 272.0f), 4.0f,
                      cocos2d::Color4F(ui::TitleColor()));
    draw->drawSegment(cocos2d::Vec2(middle, 238.0f),
                      cocos2d::Vec2(middle, 306.0f), 4.0f,
                      cocos2d::Color4F(ui::TitleColor()));
    panel->addChild(draw);
  }

  ui::AddLabel(panel, "自定义英雄", 30.0f, ui::TitleColor(),
               cocos2d::Vec2(kModuleWidth / 2.0f, 170.0f));
  ui::AddLabel(panel, "设置名称与属性", 20.0f, ui::TextColor(),
               cocos2d::Vec2(kModuleWidth / 2.0f, 120.0f));
  ui::AddLabel(panel, "自由搭配已有卡组", 20.0f, ui::TextColor(),
               cocos2d::Vec2(kModuleWidth / 2.0f, 90.0f));
  ui::AddLabel(panel, "点击创建", 20.0f, ui::EnergyColor(),
               cocos2d::Vec2(kModuleWidth / 2.0f, 28.0f));

  auto contains = [panel](const cocos2d::Vec2& world_point) {
    const cocos2d::Vec2 local = panel->convertToNodeSpace(world_point);
    const cocos2d::Rect bounds(0.0f, 0.0f, kModuleWidth, kModuleHeight);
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
      cocos2d::Size(kWindowWidth, kWindowHeight));
  if (area != nullptr) {
    area->setPosition(kWindowX, kWindowY);
    addChild(area);
  }

  const int module_count = run::kHeroSlotCount + 1;
  const float content_width =
      kContentPadding * 2.0f + kModuleWidth * static_cast<float>(module_count) +
      kModuleGap * static_cast<float>(module_count - 1);
  if (area != nullptr) {
    area->SetContentWidth(content_width);
  }
  cocos2d::Node* content = area != nullptr ? area->content() : nullptr;
  if (content != nullptr) {
    for (int slot = 0; slot < run::kHeroSlotCount; ++slot) {
      AddHeroModule(content, run::HeroForSlot(slot), slot, slot);
    }
    AddCustomModule(content, run::kHeroSlotCount);
  }

  ui::AddSizedButton(this, "返回主菜单", cocos2d::Size(240.0f, 56.0f),
                     cocos2d::Vec2(ui::kDesignWidth / 2.0f, 60.0f),
                     []() { GoTo(SceneId::kMainMenu); }, 26.0f);
  return true;
}

}  // namespace sts::scenes
