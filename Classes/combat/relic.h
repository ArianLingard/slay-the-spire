// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_RELIC_H_
#define STS_COMBAT_RELIC_H_

#include <string>

#include "combat/battle_log.h"
#include "combat/hero.h"

namespace sts::combat
{
// 遗物唯一编号
enum class RelicId
{
    kEmberCharm = 1
};
// 遗物功能分类
enum class RelicCategory
{
    kEnergy,  // 能量
    kGold,    // 金币
    kAttack,  // 进攻
    kDefense, // 防御
    kDraw,    // 抽牌
    kHealth,  // 血量
    kMap      // 地图跳跃
};
// 遗物稀有度
enum class RelicRarity
{
    kCommon,   // 普通
    kRare,     // 稀有
    kLegendary // 传说
};
// 遗物的基础信息
struct RelicInfo
{
    RelicId id;
    RelicCategory category;
    RelicRarity rarity;

    std::string name;
    std::string description;

    bool starter;
    int priority;
};
// 遗物抽象基类
class Relic
{
  public:
    virtual ~Relic() = default;

    // 获取具体遗物的基础信息
    virtual const RelicInfo &info() const = 0;

    const std::string &Name() const;

    const std::string &Description() const;

    // 战斗开始时触发
    virtual void OnBattleStart(Hero &hero, BattleLog &log);
};

// 余烬护符
class EmberCharm final : public Relic
{
  public:
    const RelicInfo &info() const override;

    void OnBattleStart(Hero &hero, BattleLog &log) override;

  private:
    static const RelicInfo kInfo;
};

} // namespace sts::combat

#endif // STS_COMBAT_RELIC_H_