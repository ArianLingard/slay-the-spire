// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_RELIC_MANAGER_H_
#define STS_COMBAT_RELIC_MANAGER_H_

#include <cstddef>
#include <memory>
#include <vector>

#include "combat/relic.h"

namespace sts::combat
{

// 管理当前玩家已经装备的遗物
class RelicManager
{
  public:
    // 添加遗物，拒绝空指针和重复遗物
    bool AddRelic(std::unique_ptr<Relic> relic);

    // 判断是否拥有指定遗物
    bool HasRelic(RelicId id) const;

    std::size_t size() const { return relics_.size(); }

    // 复制展示数据，界面不持有遗物对象的地址
    std::vector<RelicInfo> EquippedInfo() const;

    // 按优先级触发战斗开始效果
    void OnBattleStart(Hero &hero, BattleLog &log);
    void OnTurnStart(Hero& hero, BattleLog& log);
    void OnCardPlayed(const RelicCardEvent& event, Hero& hero, BattleLog& log);
    void OnTurnEnd(Hero& hero, BattleLog& log);
    void OnBattleWon(Hero& hero, BattleLog& log);

  private:
    // 管理器拥有容器中所有遗物的所有权
    std::vector<std::unique_ptr<Relic>> relics_;
};

} // namespace sts::combat

#endif // STS_COMBAT_RELIC_MANAGER_H_