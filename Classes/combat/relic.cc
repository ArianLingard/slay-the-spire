// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/relic.h"

#include <string>

namespace sts::combat
{

// 没有开战效果的遗物默认不执行操作
void Relic::OnBattleStart(Hero &, BattleLog &)
{
}

// 余烬护符的基础信息
const RelicInfo EmberCharm::kInfo{RelicId::kEmberCharm,
                                  RelicCategory::kDefense,
                                  RelicRarity::kCommon,
                                  "余烬护符",
                                  "战斗开始时获得5点基础护盾",
                                  true,
                                  10};

// 返回共享的遗物信息
const RelicInfo &EmberCharm::info() const
{
    return kInfo;
}

// 从遗物信息中读取名称
const std::string &Relic::Name() const
{
    return info().name;
}

// 从遗物信息中读取效果说明
const std::string &Relic::Description() const
{
    return info().description;
}

// 战斗开始时增加护盾
void EmberCharm::OnBattleStart(Hero &hero, BattleLog &log)
{
    const int block_before = hero.block();

    hero.GainBlock(5);

    // 敏捷和脆弱会影响实际获得的护盾
    const int gained = hero.block() - block_before;

    log.Add("[遗物] " + Name() + "触发，获得" + std::to_string(gained) + "点护盾");
}

} // namespace sts::combat