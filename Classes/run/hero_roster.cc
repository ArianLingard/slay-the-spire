// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "run/hero_roster.h"

namespace sts::run {

HeroTemplate HeroForSlot(int slot) {
  switch (slot) {
    case 1:
      return HeroTemplate{"护卫", "格挡 / 盾击 / 急救", 90, 3, 2};
    case 2:
      return HeroTemplate{"武者", "七伤拳 / 自在极意 / 蓄力", 70, 3, 3};
    case 3:
      return HeroTemplate{"法师", "冰冻 / 灼烧 / 全体攻击", 65, 3, 4};
    case 4:
      return HeroTemplate{"猎人", "巫毒 / 回复 / 控场", 70, 3, 5};
    default:
      return HeroTemplate{"战士", "劈砍 / 重击 / 均衡", 80, 3, 1};
  }
}

}  // namespace sts::run
