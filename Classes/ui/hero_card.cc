// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/hero_card.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "gallery/card_catalog.h"
#include "gallery/deck_library.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::ui {

namespace {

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

}  // namespace

float HeroContentWidth(int modules) {
  const int count = std::max(1, modules);
  return kHeroContentPadding * 2.0f +
         kHeroModuleWidth * static_cast<float>(count) +
         kHeroModuleGap * static_cast<float>(count - 1);
}

MenuButton* AddHeroModule(cocos2d::Node* content,
                          const run::HeroTemplate& hero, int slot, int index,
                          bool selected, std::function<void()> on_click) {
  const float center_x =
      kHeroContentPadding + kHeroModuleWidth / 2.0f +
      static_cast<float>(index) * (kHeroModuleWidth + kHeroModuleGap);
  const float center_y = kHeroWindowHeight / 2.0f;
  auto* button = AddSizedButton(
      content, " ", cocos2d::Size(kHeroModuleWidth, kHeroModuleHeight),
      cocos2d::Vec2(center_x, center_y), std::move(on_click), 20.0f);
  if (button == nullptr) {
    return nullptr;
  }

  if (selected) {
    auto* frame = cocos2d::DrawNode::create();
    if (frame != nullptr) {
      frame->drawRect(cocos2d::Vec2(0.0f, 0.0f),
                      cocos2d::Vec2(kHeroModuleWidth, kHeroModuleHeight),
                      cocos2d::Color4F(EnergyColor()));
      frame->drawSolidRect(cocos2d::Vec2(0.0f, 0.0f),
                           cocos2d::Vec2(kHeroModuleWidth, 6.0f),
                           cocos2d::Color4F(EnergyColor()));
      button->addChild(frame, 2);
    }
  }

  const float middle = kHeroModuleWidth / 2.0f;
  AddLabel(button, "栏位 " + std::to_string(slot + 1), 18.0f, MutedTextColor(),
           cocos2d::Vec2(middle, 372.0f));
  AddLabel(button, hero.name, 34.0f, TitleColor(),
           cocos2d::Vec2(middle, 328.0f));
  AddLabel(button,
           "生命 " + std::to_string(hero.max_hp) + "   能量 " +
               std::to_string(hero.base_energy),
           22.0f, TextColor(), cocos2d::Vec2(middle, 280.0f));

  cocos2d::Label* role =
      AddLabel(button, hero.role, kSmallFontSize, TitleColor(),
               cocos2d::Vec2(middle, 240.0f));
  if (role != nullptr) {
    role->setLineBreakWithoutSpace(true);
    role->setMaxLineWidth(230.0f);
    role->setAlignment(cocos2d::TextHAlignment::CENTER);
  }

  auto* line = cocos2d::DrawNode::create();
  if (line != nullptr) {
    line->drawSegment(cocos2d::Vec2(20.0f, 202.0f),
                      cocos2d::Vec2(kHeroModuleWidth - 20.0f, 202.0f), 1.0f,
                      cocos2d::Color4F(MutedTextColor()));
    button->addChild(line);
  }

  const gallery::DeckEntry* deck = PresetDeck(hero.deck_id);
  AddLabel(button, "初始卡组", 18.0f, MutedTextColor(),
           cocos2d::Vec2(middle, 178.0f));
  AddLabel(button, deck != nullptr ? deck->name : "未找到卡组", 22.0f,
           TextColor(), cocos2d::Vec2(middle, 148.0f));
  if (deck != nullptr) {
    cocos2d::Label* composition =
        AddLabel(button, DeckComposition(*deck), 18.0f, MutedTextColor(),
                 cocos2d::Vec2(middle, 106.0f));
    if (composition != nullptr) {
      composition->setLineBreakWithoutSpace(true);
      composition->setMaxLineWidth(232.0f);
      composition->setAlignment(cocos2d::TextHAlignment::CENTER);
    }
    AddLabel(button, "共 " + std::to_string(deck->card_ids.size()) + " 张",
             18.0f, MutedTextColor(), cocos2d::Vec2(middle, 62.0f));
  }
  AddLabel(button, selected ? "已选择" : "点击选择", 20.0f, EnergyColor(),
           cocos2d::Vec2(middle, 28.0f));
  return button;
}

}  // namespace sts::ui
