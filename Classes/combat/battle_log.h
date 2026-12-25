// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_BATTLE_LOG_H_
#define STS_COMBAT_BATTLE_LOG_H_

#include <cstddef>
#include <string>
#include <vector>

namespace sts::coop { class ViewCodec; }

namespace sts::combat {

// An append-only record of battle events, in the order they happened.
// Every change to battle state (damage, block, draw, card play, enemy action,
// turn change, result) adds one entry, so a log can be used to trace and to
// assert the order of effects.
class BattleLog {
  friend class sts::coop::ViewCodec;

 public:
  void Add(std::string message);

  const std::vector<std::string>& entries() const { return entries_; }

  // Returns the most recent `count` entries, oldest first. Returns fewer if
  // the log is shorter.
  std::vector<std::string> Last(std::size_t count) const;

  void Clear();

 private:
  std::vector<std::string> entries_;
};

}  // namespace sts::combat

#endif  // STS_COMBAT_BATTLE_LOG_H_
