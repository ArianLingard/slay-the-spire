// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_REWARD_VIEW_H_
#define STS_UI_REWARD_VIEW_H_

#include <functional>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "run/run.h"

namespace sts::ui {

// 战后奖励选牌区：单机 GameScene 结算页与联机 MultiplayerScene 奖励页共用。
// 在 `layer` 上画出三张奖励牌、职业/遗物推荐理由、预选说明与「确认加入」。
// `locked` 为 true 时不能再选（单机已领取，联机已锁定或跳过）；
// `hint` 为空时使用单机的默认说明；`on_skip` 为空时不显示「跳过」。
void BuildRewardCards(cocos2d::Node* layer,
                      const std::vector<run::RewardCard>& rewards,
                      int pending, bool locked, const std::string& hint,
                      std::function<void(int)> on_pick,
                      std::function<void(int)> on_confirm,
                      std::function<void()> on_skip = nullptr);

}  // namespace sts::ui

#endif  // STS_UI_REWARD_VIEW_H_
