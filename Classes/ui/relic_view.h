// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_RELIC_VIEW_H_
#define STS_UI_RELIC_VIEW_H_

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "combat/battle.h"
#include "combat/relic.h"

namespace sts::ui {

// 单机 GameScene 与联机 MultiplayerScene 共用的遗物显示：
// 稀有度文字与颜色、遗物按钮和「遗物图鉴」整页界面。

// "初始" / "传说" / "稀有" / "普通"。
const char* RelicRank(const combat::RelicInfo& info);

cocos2d::Color4B RelicColor(const combat::RelicInfo& info);

// 名称和稀有度都用文字显示，左侧色条用于快速识别。
void AddRelicButton(cocos2d::Node* parent, const combat::RelicInfo& info,
                    const cocos2d::Vec2& pos, float width,
                    std::function<void()> click);

// 图鉴里的一件遗物；`status` 形如 "初始 · 已装备"、"普通 · 未获得"。
struct RelicEntry {
  combat::RelicInfo info;
  std::string status;
  bool equipped = false;
  std::string summary;  // 本场战斗中的最近一条效果记录，可为空
};

// 统计 `log` 中 "…[遗物] <name>：" 开头的条目，返回
// "本场记录 N 次，最近一次\n<最新一条>"；没有记录时返回空字符串。
std::string RelicBattleSummary(const combat::BattleLog& log,
                               const std::string& relic_name);

// 用独立场景暂停下层输入，返回时保留选牌和重抽状态。
// 布局与单机原版相同：四列遗物按钮、右侧详情面板与「返回对局」。
void ShowRelicScreen(const std::vector<RelicEntry>& entries,
                     std::optional<combat::RelicId> selected);

}  // namespace sts::ui

#endif  // STS_UI_RELIC_VIEW_H_
