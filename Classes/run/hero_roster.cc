// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "run/hero_roster.h"

namespace sts::run {

HeroTemplate HeroForSlot(int slot) {
  switch (slot) {
    case 1:
      return HeroTemplate{"守誓者", "护盾 / 荆棘 / 续航", 90, 3, 2};
    case 2:
      return HeroTemplate{"游侠", "多段 / 抽牌 / 节奏", 70, 3, 3};
    case 3:
      return HeroTemplate{"咒术师", "易伤 / 减益 / 爆发", 65, 3, 4};
    case 4:
      return HeroTemplate{"影刃", "中毒 / 弃牌 / 持续伤害", 60, 3, 5};
    default:
      return HeroTemplate{"铁卫", "力量 / 卖血 / 单段高伤", 80, 3, 1};
  }
}

}  // namespace sts::run
