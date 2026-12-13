// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_CARD_VIEW_H_
#define STS_UI_CARD_VIEW_H_

#include <functional>
#include <string>

#include "cocos2d.h"
#include "combat/card.h"

namespace sts::ui {

// A clickable picture of one hand card: cost badge, name and effect text.
// Cards the hero cannot afford are drawn dimmed but stay clickable, so the
// game can explain why the play is refused. A selected card (chosen but not
// yet played) gets a bright frame.
class CardView : public cocos2d::Node {
 public:
  // Returns an autoreleased view, or nullptr on failure. `card` is only read
  // while creating the view. `on_click` must not be empty.
  static CardView* Create(const combat::Card& card, bool affordable,
                          bool selected, std::function<void()> on_click);

  // The same picture built from plain values, for cards that are not part of
  // a battle (the gallery and deck pages). `on_click` may be empty.
  static CardView* Create(const std::string& name, int cost,
                          combat::CardKind kind,
                          const std::string& description, bool affordable,
                          bool selected, std::function<void()> on_click);

  CardView(const CardView&) = delete;
  CardView& operator=(const CardView&) = delete;

 private:
  CardView() = default;

  bool Init(const std::string& name, int cost, combat::CardKind kind,
            const std::string& description, bool affordable, bool selected,
            std::function<void()> on_click);
  bool ContainsWorldPoint(const cocos2d::Vec2& world_point) const;

  std::function<void()> on_click_;
};

}  // namespace sts::ui

#endif  // STS_UI_CARD_VIEW_H_
