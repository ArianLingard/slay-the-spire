// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_RELIC_H_
#define STS_COMBAT_RELIC_H_

#include <string>

#include "combat/battle_log.h"
#include "combat/hero.h"

namespace sts::combat
{

// 遗物抽象基类
class Relic
{
  public:
    virtual ~Relic() = default;

    // 返回遗物名称
    virtual std::string Name() const = 0;

    // 返回遗物效果说明
    virtual std::string Description() const = 0;

    // 战斗开始时触发
    virtual void OnBattleStart(Hero &hero, BattleLog &log);
};

// 余烬护符
class EmberCharm final : public Relic
{
  public:
    std::string Name() const override;

    std::string Description() const override;

    void OnBattleStart(Hero &hero, BattleLog &log) override;
};

} // namespace sts::combat

#endif // STS_COMBAT_RELIC_H_