// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/deck_scene.h"

#include <algorithm>
#include <cstddef>
#include <new>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "gallery/card_catalog.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/card_view.h"
#include "ui/scene_widgets.h"
#include "ui/scroll_area.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kScrollX = 80.0f;
constexpr float kScrollY = 120.0f;
constexpr float kScrollWidth = 1120.0f;
constexpr float kScrollHeight = 470.0f;

constexpr float kRowHeight = 92.0f;
constexpr float kRowStep = 116.0f;
constexpr float kRowTopGap = 20.0f;

constexpr float kPlusHeight = 120.0f;
constexpr float kPlusWidth = 1060.0f;
constexpr float kPlusBottomGap = 20.0f;

constexpr std::size_t kColumns = 7;
constexpr std::size_t kMaxShownCards = 21;
constexpr float kFirstColumnX = 420.0f;
constexpr float kNoteX = 30.0f;
constexpr float kNoteWidth = 290.0f;
constexpr float kColumnStep = 130.0f;
constexpr float kFirstRowY = 480.0f;
constexpr float kRowYStep = 190.0f;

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

// The dashed card at the bottom of the list.
void AddCreateCard(cocos2d::Node* parent, float y) {
  auto* card = cocos2d::Node::create();
  if (card == nullptr) {
    return;
  }
  card->setContentSize(cocos2d::Size(kPlusWidth, kPlusHeight));
  card->setPosition(30.0f, y);
  parent->addChild(card);

  auto* draw = cocos2d::DrawNode::create();
  if (draw != nullptr) {
    DrawDashedRect(draw, cocos2d::Rect(0.0f, 0.0f, kPlusWidth, kPlusHeight),
                   cocos2d::Color4F(ui::ButtonBorderColor()));
    const float center_x = kPlusWidth / 2.0f;
    draw->drawSegment(cocos2d::Vec2(center_x - 24.0f, 74.0f),
                      cocos2d::Vec2(center_x + 24.0f, 74.0f), 4.0f,
                      cocos2d::Color4F(ui::TitleColor()));
    draw->drawSegment(cocos2d::Vec2(center_x, 50.0f),
                      cocos2d::Vec2(center_x, 98.0f), 4.0f,
                      cocos2d::Color4F(ui::TitleColor()));
    card->addChild(draw);
  }
  ui::AddLabel(card, "新建自定义卡组", 24.0f, ui::MutedTextColor(),
               cocos2d::Vec2(kPlusWidth / 2.0f, 30.0f));

  auto* touch = cocos2d::EventListenerTouchOneByOne::create();
  touch->setSwallowTouches(true);
  auto contains = [card](const cocos2d::Vec2& world_point) {
    const cocos2d::Vec2 local = card->convertToNodeSpace(world_point);
    const cocos2d::Rect bounds(0.0f, 0.0f, kPlusWidth, kPlusHeight);
    return card->isVisible() && bounds.containsPoint(local) &&
           !ui::ScrollArea::IsClippedOut(card, world_point);
  };
  touch->onTouchBegan = [contains](cocos2d::Touch* t, cocos2d::Event*) {
    return contains(t->getLocation());
  };
  touch->onTouchEnded = [contains](cocos2d::Touch* t, cocos2d::Event*) {
    if (contains(t->getLocation())) {
      SetEditingDeckId(-1);
      GoTo(SceneId::kCustomDeck);
    }
  };
  cocos2d::Director::getInstance()
      ->getEventDispatcher()
      ->addEventListenerWithSceneGraphPriority(touch, card);
}

// The note panel left of the card grid: the full effect text of the picked
// card. A card whose short text already says everything has no note.
void AddCardNote(cocos2d::Node* parent, const gallery::CardEntry& entry) {
  ui::AddLeftLabel(parent, entry.name, 30.0f, ui::TitleColor(),
                   cocos2d::Vec2(kNoteX, 500.0f));
  const bool has_note = entry.detail != entry.description;
  auto* text = ui::AddLeftLabel(
      parent, has_note ? entry.detail : "这张卡牌没有特殊注释",
      ui::kSmallFontSize, has_note ? ui::TextColor() : ui::MutedTextColor(),
      cocos2d::Vec2(kNoteX, 455.0f));
  if (text != nullptr) {
    text->setMaxLineWidth(kNoteWidth);
    text->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
  }
}

}  // namespace

DeckScene* DeckScene::Create() {
  auto* scene = new (std::nothrow) DeckScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool DeckScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  Rebuild();
  return true;
}

std::vector<gallery::DeckEntry> DeckScene::AllDecks() const {
  std::vector<gallery::DeckEntry> decks = gallery::PresetDecks();
  const auto& custom = Decks().custom_decks();
  decks.insert(decks.end(), custom.begin(), custom.end());
  return decks;
}

void DeckScene::Rebuild() {
  if (content_ != nullptr) {
    content_->removeFromParent();
  }
  content_ = cocos2d::Node::create();
  addChild(content_);

  const std::vector<gallery::DeckEntry> decks = AllDecks();
  if (selected_ >= static_cast<int>(decks.size())) {
    selected_ = -1;
    pending_delete_id_ = -1;
  }
  if (selected_ >= 0) {
    BuildDetail(content_, decks);
  } else {
    BuildList(content_, decks);
  }
}

void DeckScene::BuildList(cocos2d::Node* parent,
                          const std::vector<gallery::DeckEntry>& decks) {
  ui::AddHeading(parent, "卡组");
  ui::AddLeftLabel(parent,
                   "四种英雄卡组与自定义卡组，点击查看；自定义卡组可在详情页"
                   "编辑或删除，滚到底部可新建",
                   "五种英雄卡组与自定义卡组，点击查看；自定义卡组可在详情页"
                   "删除，滚到底部可新建",
                   ui::kSmallFontSize, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, 612.0f));

  auto* scroll = ui::ScrollArea::Create(
      cocos2d::Size(kScrollWidth, kScrollHeight));
  if (scroll == nullptr) {
    return;
  }
  scroll->setPosition(kScrollX, kScrollY);
  parent->addChild(scroll);

  const float count = static_cast<float>(decks.size());
  const float content_height =
      kRowTopGap + count * kRowStep + 20.0f + kPlusHeight + kPlusBottomGap;
  scroll->SetContentHeight(content_height);
  cocos2d::Node* inner = scroll->content();

  for (std::size_t i = 0; i < decks.size(); ++i) {
    const gallery::DeckEntry& deck = decks[i];
    const float y =
        content_height - kRowTopGap - kRowHeight / 2.0f -
        kRowStep * static_cast<float>(i);
    ui::AddSizedButton(
        inner, " ", cocos2d::Size(1060.0f, kRowHeight),
        cocos2d::Vec2(560.0f, y),
        [this, i]() {
          selected_ = static_cast<int>(i);
          selected_card_ = -1;
          pending_delete_id_ = -1;
          RequestRebuild();
        },
        10.0f);

    const std::string title =
        deck.name + "    " + std::to_string(deck.card_ids.size()) + " 张";
    ui::AddLeftLabel(inner, title, 30.0f, ui::TextColor(),
                     cocos2d::Vec2(48.0f, y + 18.0f));
    ui::AddLeftLabel(inner, deck.description, 20.0f, ui::MutedTextColor(),
                     cocos2d::Vec2(48.0f, y - 20.0f));
  }

  AddCreateCard(inner, kPlusBottomGap);

  // Added after the scroll area so it wins touches over rows that are
  // scrolled out of the window but still lie under it.
  ui::AddSizedButton(parent, "返回图册", cocos2d::Size(240.0f, 56.0f),
                     cocos2d::Vec2(ui::kDesignWidth / 2.0f, 60.0f),
                     []() { GoTo(SceneId::kCardGallery); }, 26.0f);
}

void DeckScene::BuildDetail(cocos2d::Node* parent,
                            const std::vector<gallery::DeckEntry>& decks) {
  const gallery::DeckEntry& deck = decks[selected_];
  const float center_x = ui::kDesignWidth / 2.0f;

  ui::AddSizedButton(parent, "返回卡组", cocos2d::Size(200.0f, 52.0f),
                     cocos2d::Vec2(130.0f, 665.0f),
                     [this]() {
                       selected_ = -1;
                       selected_card_ = -1;
                       pending_delete_id_ = -1;
                       RequestRebuild();
                     },
                     24.0f);
  ui::AddLabel(parent, ui::Shorten(deck.name, 16), 44.0f, ui::TitleColor(),
               cocos2d::Vec2(center_x, 665.0f));

  const bool custom =
      selected_ >= static_cast<int>(gallery::PresetDecks().size());
  if (custom) {
    const int deck_id = deck.id;
    ui::AddSizedButton(
        parent, "编辑卡组", cocos2d::Size(180.0f, 48.0f),
        cocos2d::Vec2(1150.0f, 602.0f),
        [deck_id]() {
          SetEditingDeckId(deck_id);
          GoTo(SceneId::kCustomDeck);
        },
        24.0f);
    ui::AddSizedButton(
        parent,
        pending_delete_id_ == deck_id ? "确认删除？" : "删除卡组",
        cocos2d::Size(200.0f, 52.0f), cocos2d::Vec2(1150.0f, 665.0f),
        [this, deck_id]() {
          if (pending_delete_id_ == deck_id) {
            if (Decks().RemoveDeck(deck_id)) {
              SaveDecks();
            }
            pending_delete_id_ = -1;
            selected_ = -1;
            selected_card_ = -1;
          } else {
            pending_delete_id_ = deck_id;
          }
          RequestRebuild();
        },
        24.0f);
    if (pending_delete_id_ == deck_id) {
      ui::AddLabel(parent, "再次点击「确认删除？」删除该卡组，删除后不可恢复",
                   18.0f, ui::WarningColor(),
                   cocos2d::Vec2(center_x, 575.0f));
    }
  }

  std::string subtitle = deck.description + "    共 " +
                         std::to_string(deck.card_ids.size()) + " 张";
  if (deck.card_ids.size() > kMaxShownCards) {
    subtitle += "（仅显示前 " + std::to_string(kMaxShownCards) + " 张）";
  }
  ui::AddLabel(parent, subtitle, 22.0f, ui::MutedTextColor(),
               cocos2d::Vec2(center_x, 610.0f));

  const gallery::CardCatalog& catalog = gallery::CardCatalog::Default();
  std::size_t drawn = 0;
  for (const std::string& card_id : deck.card_ids) {
    if (drawn >= kMaxShownCards) {
      break;
    }
    const gallery::CardEntry* entry = catalog.Find(card_id);
    if (entry == nullptr) {
      continue;
    }
    const float x =
        kFirstColumnX + kColumnStep * static_cast<float>(drawn % kColumns);
    const float y =
        kFirstRowY - kRowYStep * static_cast<float>(drawn / kColumns);
    const int position = static_cast<int>(drawn);
    auto* view = ui::CardView::Create(
        entry->name, entry->cost, entry->kind, entry->description, true,
        position == selected_card_, [this, position]() {
          selected_card_ = selected_card_ == position ? -1 : position;
          RequestRebuild();
        });
    if (view != nullptr) {
      view->setPosition(x, y);
      parent->addChild(view);
    }
    if (position == selected_card_) {
      AddCardNote(parent, *entry);
    }
    ++drawn;
  }
  if (drawn == 0) {
    ui::AddLabel(parent, "这个卡组里还没有可显示的卡牌", ui::kBodyFontSize,
                 ui::MutedTextColor(), cocos2d::Vec2(center_x, 350.0f));
  }
}

}  // namespace sts::scenes
