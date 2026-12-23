// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_HERO_CARD_H_
#define STS_UI_HERO_CARD_H_

#include <functional>

#include "cocos2d.h"
#include "run/hero_roster.h"
#include "ui/menu_button.h"

namespace sts::ui {

// 单机 CharacterSelectScene 与联机 MultiplayerScene 大厅共用的英雄选择界面：
// 横向滚动窗口、英雄信息卡片的位置和内容只写一份。

inline constexpr float kHeroModuleWidth = 260.0f;
inline constexpr float kHeroModuleHeight = 400.0f;
inline constexpr float kHeroModuleGap = 30.0f;
inline constexpr float kHeroContentPadding = 40.0f;
inline constexpr float kHeroWindowX = 25.0f;
inline constexpr float kHeroWindowY = 110.0f;
inline constexpr float kHeroWindowWidth = 1230.0f;
inline constexpr float kHeroWindowHeight = 460.0f;

// `modules` 张卡片排成一行的内容宽度（含左右留白与间距）。
float HeroContentWidth(int modules);

// 添加一张英雄卡片（整张可点击）。`selected` 时加高亮框并显示「已选择」。
// 返回按钮节点，失败时为 nullptr。`on_click` 不能为空。
MenuButton* AddHeroModule(cocos2d::Node* content,
                          const run::HeroTemplate& hero, int slot, int index,
                          bool selected, std::function<void()> on_click);

}  // namespace sts::ui

#endif  // STS_UI_HERO_CARD_H_
