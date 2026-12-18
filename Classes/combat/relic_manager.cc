// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/relic_manager.h"

#include <algorithm>
#include <utility>

namespace sts::combat
{

// 查找是否已经装备指定遗物
bool RelicManager::HasRelic(RelicId id) const
{
    return std::any_of(relics_.begin(), relics_.end(), [id](const auto &item) { return item->info().id == id; });
}

// 添加遗物并按照触发优先级排序
bool RelicManager::AddRelic(std::unique_ptr<Relic> relic)
{
    if (!relic || HasRelic(relic->info().id))
    {
        return false;
    }

    relics_.push_back(std::move(relic));

    // 优先级相同时保留原来的获得顺序
    std::stable_sort(relics_.begin(), relics_.end(),
                     [](const auto &a, const auto &b) { return a->info().priority < b->info().priority; });

    return true;
}

std::vector<RelicInfo> RelicManager::EquippedInfo() const {
  std::vector<RelicInfo> result;
  result.reserve(relics_.size());
  for (const auto& relic : relics_) result.push_back(relic->info());
  return result;
}

// 依次触发所有遗物的开战效果
void RelicManager::OnBattleStart(Hero &hero, BattleLog &log)
{
    for (const auto &relic : relics_)
    {
        relic->OnBattleStart(hero, log);
    }
}

void RelicManager::OnTurnStart(Hero& hero, BattleLog& log) {
  for (const auto& relic : relics_) {
    relic->OnTurnStart(hero, log);
  }
}

void RelicManager::OnCardPlayed(const RelicCardEvent& event, Hero& hero, BattleLog& log) {
  for (const auto& relic : relics_) {
    relic->OnCardPlayed(event, hero, log);
  }
}

void RelicManager::OnTurnEnd(Hero& hero, BattleLog& log) {
  for (const auto& relic : relics_) {
    relic->OnTurnEnd(hero, log);
  }
}

void RelicManager::OnBattleWon(Hero& hero, BattleLog& log) {
  for (const auto& relic : relics_) {
    relic->OnBattleWon(hero, log);
  }
}

} // namespace sts::combat