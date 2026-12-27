// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_RUN_RUN_H_
#define STS_RUN_RUN_H_

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "combat/battle.h"
#include "combat/card.h"
#include "combat/deck.h"
#include "combat/hero.h"
#include "combat/relic_manager.h"
#include "gallery/card_catalog.h"
#include "run/hero_roster.h"
#include "sandbox/map_def.h"

namespace sts::run {

enum class RunState {
  kChoosingLevel,  // Waiting for the player to pick one of available_levels().
  kInBattle,       // A battle was created and has not been settled yet.
  kWon,            // The last level was cleared.
  kLost,           // The hero died.
};

using ShopItem = sandbox::ShopItem;

// The price in gold and the Chinese name of `item`.
int ShopPrice(ShopItem item);
const char* ShopItemName(ShopItem item);

// The outcome of Run::Buy(). `message` is one line for the player; it names
// the card for a magic potion.
struct PurchaseResult {
  bool ok = false;
  std::string message;
};

// One card offered after a battle.
struct RewardCard {
  std::string card_id;  // An id of the card catalog.
  bool taken = false;
  std::string reason;  // 非空表示这张牌符合当前英雄的偏好
  std::string synergy;  // 与已装备遗物的配合理由

  int Weight() const {
    return 1 + (reason.empty() ? 0 : 1) + (synergy.empty() ? 0 : 1);
  }
};

// The result of a finished battle, shown on the settlement screen.
struct Settlement {
  int level_id = 0;
  bool won = false;
  combat::BattleSummary summary;
  int hero_hp = 0;
  int hero_max_hp = 0;
  bool run_finished = false;  // True after the last level or a defeat.
  int gold_earned = 0;        // Paid for the enemies of the level.
  int gold_total = 0;
  std::optional<combat::RelicInfo> relic_reward;  // 本关新获得的遗物
  int compass_heal = 0;
};

// 宝箱与战斗各自保存奖励，避免覆盖上一场的结算
struct ChestReward {
  sandbox::ChestTemplate type;
  int gold;
  std::optional<combat::RelicInfo> relic;
  bool pool_empty = false;
};

// One playthrough of one map. It owns everything that outlives a single
// battle: the hero (so hp carries over), the deck (so the card collection
// and its piles carry over), a copy of the map and the position on it.
//
// 战斗、商店和宝箱使用各自的入口，事件仍可直接通过
//
//   kChoosingLevel --EnterLevel--> kInBattle --Settle--> kChoosingLevel
//                                                    \-> kWon / kLost
class Run {
 public:
  // `seed` drives all shuffling of the run. `map` should be playable (see
  // MapDef::PlayProblem()); on an unplayable map no level is available.
  Run(std::uint32_t seed, int hero_slot, sandbox::MapDef map);
  // Builds the hero from `hero` itself, so a custom hero (with its own name,
  // hp, energy and card list) plays exactly like a preset one.
  Run(std::uint32_t seed, HeroTemplate hero, sandbox::MapDef map);

  Run(const Run&) = delete;
  Run& operator=(const Run&) = delete;

  RunState state() const { return state_; }
  const combat::Hero& hero() const { return hero_; }
  const combat::Deck& deck() const { return deck_; }
  const sandbox::MapDef& map() const { return map_; }
  // The template the hero was built from. A custom hero has slot -1.
  const HeroTemplate& hero_template() const { return hero_template_; }
  const std::vector<combat::RelicId>& drops() const { return drops_; }
  std::vector<combat::RelicInfo> EquippedRelics() const {
    return relics_.EquippedInfo();
  }
  bool HasRelic(combat::RelicId id) const { return relics_.HasRelic(id); }
  int hero_slot() const { return hero_slot_; }

  // Levels the player may enter now. Empty unless state() is kChoosingLevel.
  const std::vector<int>& available_levels() const { return available_; }
  // Levels that were cleared, in the order they were played.
  const std::vector<int>& cleared_levels() const { return cleared_; }

  // Builds the battle of level `id` and moves to kInBattle. Returns nullptr
  // (and changes nothing) unless `id` is in available_levels() and is a
  // battle level with known enemies. The caller starts the battle with
  // Battle::Start().
  combat::Battle* EnterLevel(int id);

  // 只接受当前可达的宝箱，成功后立即完成该节点
  std::optional<ChestReward> OpenChest(int id);

  // 事件和商店可直接通过，宝箱必须先结算
  bool PassLevel(int id);

  // The gold carried through the run.
  int gold() const { return gold_; }
  void AddGold(int amount) { gold_ = std::max(0, gold_ + amount); }

  // The cards offered after the last won battle: up to 3 catalog cards the
  // hero does not own. They stay open until the next level is entered.
  const std::vector<RewardCard>& reward_cards() const { return rewards_; }
  // Adds reward card `index` to the deck. Only one of the offered cards can
  // be taken: returns false for a bad index, once any card was taken, or
  // while a battle is going on.
  bool TakeRewardCard(std::size_t index);

  // Steps into the rest point `id` (it must be available and of kind rest)
  // so that Buy() works. The level is only cleared by LeaveShop().
  bool EnterShop(int id);
  // The rest point being visited, or -1.
  int shop_level() const { return shop_level_; }
  bool ShopOffers(ShopItem item) const;
  // True while a strength potion waits for the next battle.
  bool strength_potion_pending() const { return strength_potion_pending_; }
  // Buys `item` at the rest point being visited. Nothing is spent when the
  // purchase fails.
  PurchaseResult Buy(ShopItem item);
  // Return to the map without advancing.
  bool LeaveShop();
  bool AdvanceShop();
  bool AtShopStop() const;

  // The current battle, or nullptr when none was entered yet. It stays valid
  // until the next EnterLevel() call or the end of the run.
    combat::Battle* battle() { return battle_.get(); }
  const combat::Battle* battle() const { return battle_.get(); }
  int current_level() const { return current_level_; }
  // Checkpoints are map positions, never partially executed battles.
  std::string Checkpoint(int pending = -1) const;
  static std::shared_ptr<Run> Restore(const std::string& data, std::uint32_t seed);
  int resume_level() const { return resume_level_; }

  // Settles the finished battle: records the result, moves to the next state
  // and resets the hero's block and energy. The hero's hp is kept as it is.
  // Returns nullptr while the battle is still going. Calling it again returns
  // the same settlement without changing anything.
  const Settlement* Settle();

 private:
  bool CanEnter(int id) const;
  void AddCatalogCard(const std::string& card_id);
  void RollRewards();
  std::optional<combat::RelicInfo> AwardRelic(
      bool high_tier,
      std::optional<combat::RelicRarity> rarity = std::nullopt);
  // Marks `id` as cleared and moves to the next state.
  void CompleteLevel(int id);

  int hero_slot_ = -1;
  HeroTemplate hero_template_;
  combat::Hero hero_;
  combat::Deck deck_;
  combat::RelicManager relics_;
  std::vector<combat::RelicId> drops_;  // 按获得顺序重建同优先级的遗物
  sandbox::MapDef map_;
  RunState state_ = RunState::kChoosingLevel;
  std::vector<int> available_;
  std::vector<int> cleared_;
  std::unique_ptr<combat::Battle> battle_;
  int current_level_ = -1;
  int resume_level_ = -1;
  bool settled_ = false;
  Settlement settlement_;
  std::mt19937 rng_;
  int gold_ = 0;
  std::vector<RewardCard> rewards_;
  int shop_level_ = -1;
  bool strength_potion_pending_ = false;
};

// ---- Single-player building blocks reused by the co-op mode (same rules) ----

// The relic a preset hero slot starts with; nullptr for an unknown slot (a
// custom hero starts with none).
std::unique_ptr<combat::Relic> MakeStarterRelic(int hero_slot);

// Starting cards of `hero` as ready-to-play battle cards.
std::vector<std::unique_ptr<combat::Card>> MakeStarterCards(
    const HeroTemplate& hero);

// Enemies of a map node, with duplicate names suffixed. Shared by Run and
// the co-op mode.
std::vector<std::unique_ptr<combat::Enemy>> BuildEnemies(
    const sandbox::NodeDef& node, std::mt19937& rng);

// Gold paid by clearing a battle node (sum of its enemies' tag weights).
int GoldForNode(const sandbox::NodeDef& node);

// Hero-preference explanation of a reward card (empty when none), and the
// relic-synergy explanation (empty when none).
std::string RewardReason(int hero_slot, const gallery::CardEntry& card);
std::string RelicReason(const combat::RelicManager& relics,
                        const gallery::CardEntry& card);

// Rolls the up-to-3 reward cards of one battle for a hero, using the same
// weights and exclusions as single-player.
std::vector<RewardCard> RollRewardCards(
    int hero_slot, const combat::RelicManager& relics,
    const std::vector<std::string>& owned_names, std::mt19937& rng);

// Picks a random drop relic for a chest, elite or boss win and equips it.
// With `rarity` set (chests) only relics of that rarity are candidates and
// they are drawn uniformly; otherwise `high_tier` weights elite/boss pools.
// `drops` records it when not null. Returns nullopt when the pool has no new
// relic of the wanted kind.
std::optional<combat::RelicInfo> AwardRelic(
    combat::RelicManager& relics, std::vector<combat::RelicId>* drops,
    int hero_slot, bool high_tier, std::mt19937& rng,
    std::optional<combat::RelicRarity> rarity = std::nullopt);

// The relic tier of a chest template: wooden = common, iron = rare,
// golden = legendary.
combat::RelicRarity ChestRelicRarity(sandbox::ChestTemplate type);

// Gold and relic chance of a chest template (every chest yields one relic).
int RollChestGold(sandbox::ChestTemplate type, std::mt19937& rng);
bool ChestYieldsRelic(sandbox::ChestTemplate type, std::mt19937& rng);

// The starting cards of `hero`: its own `card_ids` when set, otherwise the
// cards of its preset deck. Falls back to a plain warrior deck when neither
// source has any usable card.
std::vector<combat::CardSpec> DeckRecipeForHero(const HeroTemplate& hero);

// The starting cards of the hero in `hero_slot` (see DeckRecipeForHero).
std::vector<combat::CardSpec> DeckRecipeForSlot(int hero_slot);

}  // namespace sts::run

#endif  // STS_RUN_RUN_H_
