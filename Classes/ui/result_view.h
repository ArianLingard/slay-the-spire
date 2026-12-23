// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_RESULT_VIEW_H_
#define STS_UI_RESULT_VIEW_H_

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "combat/relic.h"
#include "ui/menu_button.h"

namespace sts::ui {

// 结算页：单机 GameScene 与联机 MultiplayerScene 共用同一套标题、统计文字、
// 遗物面板和底部按钮布局。背景遮挡层会吃掉空白处的点击。
struct ResultButton {
  std::string text;
  std::function<void()> on_click;
};

struct ResultView {
  cocos2d::Node* overlay = nullptr;      // 已加入 `parent`，z=10
  cocos2d::Node* reward_layer = nullptr;  // 供 BuildRewardCards 使用
  cocos2d::Label* title = nullptr;
  cocos2d::Label* stats = nullptr;
  cocos2d::Label* extra = nullptr;
  std::vector<MenuButton*> buttons;
};

// `success` 决定标题颜色；`stats_text` 可多行居中；`extra_text` 为空时不显示；
// `relic` 有值时在左侧（无奖励牌时居中）显示单机的遗物奖励面板。
ResultView CreateResultView(
    cocos2d::Node* parent, const std::string& title, bool success,
    const std::string& stats_text, const std::string& extra_text,
    const std::optional<combat::RelicInfo>& relic, bool only_relic,
    const std::function<void(combat::RelicId)>& on_relic_click,
    const std::vector<ResultButton>& buttons);

}  // namespace sts::ui

#endif  // STS_UI_RESULT_VIEW_H_
