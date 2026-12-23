// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/result_view.h"

#include "cocos2d.h"
#include "ui/relic_view.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::ui {

ResultView CreateResultView(
    cocos2d::Node* parent, const std::string& title_text, bool success,
    const std::string& stats_text, const std::string& extra_text,
    const std::optional<combat::RelicInfo>& relic, bool only_relic,
    const std::function<void(combat::RelicId)>& on_relic_click,
    const std::vector<ResultButton>& buttons) {
  ResultView view;
  const float center_x = kDesignWidth / 2.0f;
  // 结算独占画面，避免旧的遗物数量和手牌透出来
  auto* overlay = cocos2d::LayerColor::create(BackgroundColor());
  if (overlay == nullptr) return view;
  // 子按钮先响应，空白区域的点击在这里停止
  auto* blocker = cocos2d::EventListenerTouchOneByOne::create();
  blocker->setSwallowTouches(true);
  blocker->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) { return true; };
  cocos2d::Director::getInstance()->getEventDispatcher()
      ->addEventListenerWithSceneGraphPriority(blocker, overlay);

  view.title = AddLabel(overlay, title_text, kTitleFontSize,
                        success ? TitleColor() : WarningColor(),
                        cocos2d::Vec2(center_x, 650.0f));
  view.stats = AddLabel(overlay, stats_text, kBodyFontSize, TextColor(),
                        cocos2d::Vec2(center_x, 565.0f));
  if (view.stats != nullptr) {
    view.stats->setAlignment(cocos2d::TextHAlignment::CENTER);
  }
  if (!extra_text.empty()) {
    view.extra = AddLabel(overlay, extra_text, kBodyFontSize, TitleColor(),
                          cocos2d::Vec2(center_x, 495.0f));
  }

  if (relic) {
    const auto& info = *relic;
    auto* panel = cocos2d::LayerColor::create({32, 36, 55, 255}, 294, 226);
    if (panel != nullptr) {
      // 有卡牌时留出中间的选牌区域，通关时单独展示遗物
      panel->setPosition(only_relic ? center_x - 147.0f : 48.0f,
                         only_relic ? 222.0f : 202.0f);
      overlay->addChild(panel);
      AddLabel(panel, std::string("已装备 · ") + RelicRank(info), 20,
               RelicColor(info), {147, 192});
      AddRelicButton(panel, info, {147, 140}, 222,
                     [on_relic_click, id = info.id]() {
                       if (on_relic_click) on_relic_click(id);
                     });
      auto* effect = AddLabel(panel, info.description, 19, TextColor(),
                              {147, 63});
      if (effect) {
        effect->setLineBreakWithoutSpace(true);
        effect->setMaxLineWidth(262);
        effect->setAlignment(cocos2d::TextHAlignment::CENTER);
      }
    }
  }

  view.reward_layer = cocos2d::Node::create();
  if (view.reward_layer != nullptr) overlay->addChild(view.reward_layer);
  view.overlay = overlay;
  float button_y = 150.0f;
  for (const ResultButton& button : buttons) {
    MenuButton* node = AddButton(overlay, button.text,
                                 cocos2d::Vec2(center_x, button_y),
                                 button.on_click);
    view.buttons.push_back(node);
    button_y -= 80.0f;
  }
  if (parent != nullptr) parent->addChild(overlay, 10);
  return view;
}

}  // namespace sts::ui
