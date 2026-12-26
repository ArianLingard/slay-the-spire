// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/reward_view.h"

#include <cstddef>
#include <utility>

#include "cocos2d.h"
#include "gallery/card_catalog.h"
#include "ui/card_view.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::ui {

void BuildRewardCards(cocos2d::Node* layer,
                      const std::vector<run::RewardCard>& rewards,
                      int pending, bool locked, const std::string& hint,
                      std::function<void(int)> on_pick,
                      std::function<void(int)> on_confirm,
                      std::function<void()> on_skip) {
  if (layer == nullptr) return;
  layer->removeAllChildren();
  if (rewards.empty()) return;
  const float center_x = kDesignWidth / 2.0f;
  const gallery::CardCatalog& catalog = gallery::CardCatalog::Default();
  bool any_taken = locked;
  for (const run::RewardCard& reward : rewards) {
    any_taken = any_taken || reward.taken;
  }
  const std::string text =
      hint.empty()
          ? (any_taken
                 ? std::string("已领取奖励")
                 : std::string("点击预选，再确认加入牌组。直接进入下一关将放弃未确认的奖励。"))
          : hint;
  AddLabel(layer, text, 22.0f, MutedTextColor(),
           cocos2d::Vec2(center_x, 440.0f));
  const float first_x =
      center_x - 170.0f * static_cast<float>(rewards.size() - 1) / 2.0f;
  for (std::size_t i = 0; i < rewards.size(); ++i) {
    const gallery::CardEntry* entry = catalog.Find(rewards[i].card_id);
    if (entry == nullptr) continue;
    const float x = first_x + 170.0f * static_cast<float>(i);
    const bool taken = rewards[i].taken;
    const bool is_pending =
        !any_taken && pending == static_cast<int>(i);
    auto* view = CardView::Create(
        entry->name, entry->cost, entry->kind, entry->description, !any_taken,
        is_pending, [on_pick, i, any_taken]() {
          if (any_taken || !on_pick) return;
          on_pick(static_cast<int>(i));
        });
    const auto& reason = rewards[i].reason;
    const auto& synergy = rewards[i].synergy;
    const bool recommended = !reason.empty() || !synergy.empty();
    const char* tag = synergy.empty() ? (reason.empty() ? "点击预选" : "职业推荐")
                                      : (reason.empty() ? "遗物配合" : "双重推荐");
    if (is_pending) {
      // Keep long hints inside the right column, clear of the third card.
      auto hint_line = [layer](const std::string& text, cocos2d::Color4B color,
                               float y) {
        auto* line = AddLabel(layer, text, 18, color, {1050, y});
        if (!line) return;
        line->setDimensions(320, 29);
        line->setOverflow(cocos2d::Label::Overflow::SHRINK);
        line->setAlignment(cocos2d::TextHAlignment::CENTER,
                           cocos2d::TextVAlignment::CENTER);
      };
      if (!reason.empty()) hint_line("职业 · " + reason, TitleColor(), 402);
      if (!synergy.empty()) hint_line("遗物 · " + synergy, EnergyColor(), 371);
      AddSizedButton(layer, "确认加入", cocos2d::Size(180, 50),
                     cocos2d::Vec2(1010, 320),
                     [on_confirm, i]() {
                       if (on_confirm) on_confirm(static_cast<int>(i));
                     },
                     24);
    }
    if (view != nullptr) {
      view->setPosition(x, 320.0f);
      layer->addChild(view);
    }
    AddLabel(layer,
             taken ? "已加入牌组"
                   : any_taken ? "未选"
                               : is_pending ? "待确认" : tag,
             kSmallFontSize,
             any_taken ? MutedTextColor()
                       : recommended ? TitleColor() : TextColor(),
             cocos2d::Vec2(x, 212.0f));
  }
  if (on_skip && !any_taken) {
    AddSizedButton(layer, "跳过", cocos2d::Size(150, 44),
                   cocos2d::Vec2(800, 320), std::move(on_skip), 22);
  }
}

}  // namespace sts::ui
