// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/battle_log.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace sts::combat {

void BattleLog::Add(std::string message) {
  entries_.push_back(std::move(message));
}

std::vector<std::string> BattleLog::Last(std::size_t count) const {
  const std::size_t start =
      entries_.size() > count ? entries_.size() - count : 0;
  return std::vector<std::string>(entries_.begin() + start, entries_.end());
}

void BattleLog::Clear() { entries_.clear(); }

}  // namespace sts::combat
