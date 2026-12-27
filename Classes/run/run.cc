// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "run/run.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "gallery/card_catalog.h"
#include "gallery/deck_library.h"
#include "sandbox/enemy_catalog.h"
#include "sandbox/map_library.h"

namespace sts::run {

namespace {

using combat::CardKind;
using combat::CardSpec;
using combat::TargetScope;

std::vector<std::unique_ptr<combat::Card>> MakeStarterCardsImpl(
    const HeroTemplate& hero) {
  std::vector<std::unique_ptr<combat::Card>> cards;
  for (const CardSpec& spec : DeckRecipeForHero(hero)) {
    std::unique_ptr<combat::Card> card = combat::MakeCard(spec);
    if (card != nullptr) {
      cards.push_back(std::move(card));
    }
  }
  return cards;
}

// Builds the enemies of `node` from the catalog, skipping unknown ids. When
// the same enemy appears more than once, the copies get a suffix so the log
// and the screen can tell them apart.
std::vector<std::unique_ptr<combat::Enemy>> BuildEnemiesImpl(
    const sandbox::NodeDef& node, std::mt19937& rng) {
  const sandbox::EnemyCatalog& catalog = sandbox::EnemyCatalog::Default();
  std::vector<combat::EnemySpec> specs;
  for (const std::string& id : node.enemy_ids) {
    const sandbox::EnemyEntry* entry = catalog.Find(id);
    if (entry != nullptr) {
      specs.push_back(entry->spec);
    }
  }
  static const char* const kSuffixes[] = {"甲", "乙", "丙", "丁", "戊", "己"};
  constexpr std::size_t kSuffixCount = sizeof(kSuffixes) / sizeof(kSuffixes[0]);
  std::vector<std::unique_ptr<combat::Enemy>> enemies;
  for (std::size_t i = 0; i < specs.size(); ++i) {
    combat::EnemySpec spec = specs[i];
    const std::string base_name = spec.name;
    const auto same = std::count_if(
        specs.begin(), specs.end(), [&](const combat::EnemySpec& other) {
          return other.name == base_name;
        });
    if (same > 1) {
      const auto before = std::count_if(
          specs.begin(), specs.begin() + static_cast<std::ptrdiff_t>(i),
          [&](const combat::EnemySpec& other) {
            return other.name == base_name;
          });
      spec.name += kSuffixes[static_cast<std::size_t>(before) % kSuffixCount];
    }
    enemies.push_back(combat::MakeEnemy(spec, rng()));
  }
  return enemies;
}


// 根据实际效果判断，避免卡牌改名后失效。自定义英雄保持等权
std::string RewardReasonImpl(int slot, const gallery::CardEntry& card) {
  switch (slot) {
    case 0:
      if (card.kind == CardKind::kActive && card.cost >= 2) return "高费主动牌";
      break;
    case 1:
      if (card.block > 0 || card.fortify > 0) return "增强防御";
      break;
    case 2:
      if (card.poison > 0 || card.refresh_hand || card.redraw_choice ||
          card.draw > 0) return "施毒或过牌";
      if (card.kind == CardKind::kActive && card.cost <= 1) return "低费主动牌";
      break;
    case 3:
      if (card.kind == CardKind::kSkill || card.burn > 0 || card.freeze > 0) {
        return "配合星辉水晶";
      }
      break;
    case 4:
      if (card.heal > 0) return "恢复生命";
      if (card.stun > 0 || card.freeze > 0) return "眩晕或冰冻";
      break;
  }
  return {};
}
// 每张卡最多获得一次遗物加权，优先展示较具体的配合
std::string RelicReasonImpl(const combat::RelicManager& relics,
                            const gallery::CardEntry& card) {
  using combat::RelicId;
  if (card.scaling == combat::CardScaling::kHandSize) {
    if (relics.HasRelic(RelicId::kNotebook)) return "旧手札增加首回合手牌";
    if (relics.HasRelic(RelicId::kAtlas)) return "星图卷增加偶数回合手牌";
  }
  if (card.block > 0 && relics.HasRelic(RelicId::kSilk)) {
    return "流云绸提高护盾";
  }
  if (card.kind == CardKind::kActive && card.cost <= 1 &&
      relics.HasRelic(RelicId::kRedQuill)) {
    return "低费主动牌累积赤羽笔次数";
  }
    if (card.damage > 0 && relics.HasRelic(RelicId::kIronSeal)) {
    return "铸铁印提高攻击伤害";
  }

  // 能量遗物降低高费牌的使用压力
  if (card.cost >= 2) {
    if (relics.HasRelic(RelicId::kSunCore)) {
      return "曜石核心每回合补充能量";
    }
    if (relics.HasRelic(RelicId::kTideClock)) {
      return "潮汐钟每三回合补充能量";
    }
    if (relics.HasRelic(RelicId::kDawnCell)) {
      return "朝露电池首回合补充能量";
    }
  }
  return {};
}

constexpr int kStrengthPotionBonus = 1;
constexpr int kStrengthPotionTurns = 5;

// The gold a cleared level pays: the weight of every enemy it held.
int GoldForNodeImpl(const sandbox::NodeDef& node) {
  const sandbox::EnemyCatalog& catalog = sandbox::EnemyCatalog::Default();
  int gold = 0;
  for (const std::string& id : node.enemy_ids) {
    const sandbox::EnemyEntry* entry = catalog.Find(id);
    if (entry != nullptr) {
      gold += combat::GoldForTag(entry->spec.tag);
    }
  }
  return gold;
}

}  // namespace

std::unique_ptr<combat::Relic> MakeStarterRelic(int hero_slot) {
  switch (hero_slot) {
    case 0:
      return std::make_unique<combat::MoltenBadge>();
    case 1:
      return std::make_unique<combat::EmberCharm>();
    case 2:
      return std::make_unique<combat::QiDanTian>();
    case 3:
      return std::make_unique<combat::StarCrystal>();
    case 4:
      return std::make_unique<combat::ForestHeart>();
    default:
      return nullptr;
  }
}

std::vector<std::unique_ptr<combat::Card>> MakeStarterCards(
    const HeroTemplate& hero) {
  return MakeStarterCardsImpl(hero);
}

std::vector<std::unique_ptr<combat::Enemy>> BuildEnemies(
    const sandbox::NodeDef& node, std::mt19937& rng) {
  return BuildEnemiesImpl(node, rng);
}

int GoldForNode(const sandbox::NodeDef& node) {
  return GoldForNodeImpl(node);
}

std::string RewardReason(int hero_slot, const gallery::CardEntry& card) {
  return RewardReasonImpl(hero_slot, card);
}

std::string RelicReason(const combat::RelicManager& relics,
                        const gallery::CardEntry& card) {
  return RelicReasonImpl(relics, card);
}

std::vector<RewardCard> RollRewardCards(
    int hero_slot, const combat::RelicManager& relics,
    const std::vector<std::string>& owned_names, std::mt19937& rng) {
  std::vector<RewardCard> result;
  constexpr int kCount = 3;
  std::vector<RewardCard> pool;
  std::vector<int> weights;
  for (const auto& entry : gallery::CardCatalog::Default().entries()) {
    if (entry.kind == combat::CardKind::kConsumable) continue;
    if (std::find(owned_names.begin(), owned_names.end(), entry.name) !=
        owned_names.end()) {
      continue;
    }
    pool.push_back({entry.id, false, RewardReasonImpl(hero_slot, entry),
                    RelicReasonImpl(relics, entry)});
    weights.push_back(pool.back().Weight());
  }
  // 每次抽取后同步移除候选和权重，剩余不足三张时全部提供
  while (!pool.empty() && static_cast<int>(result.size()) < kCount) {
    std::discrete_distribution<int> pick(weights.begin(), weights.end());
    const int index = pick(rng);
    result.push_back(pool[index]);
    pool.erase(pool.begin() + index);
    weights.erase(weights.begin() + index);
  }
  return result;
}

std::optional<combat::RelicInfo> AwardRelic(
    combat::RelicManager& relics, std::vector<combat::RelicId>* drops,
    int hero_slot, bool high_tier, std::mt19937& rng,
    std::optional<combat::RelicRarity> rarity) {
  using combat::RelicCategory;
  using combat::RelicRarity;
  std::vector<const combat::RelicInfo*> candidates;
  std::vector<int> weights;
  for (const auto& info : combat::DropPool()) {
    if (relics.HasRelic(info.id)) continue;
    if (rarity.has_value()) {
      // 宝箱按档次抽取：只从同档次的未获得遗物里等概率随机。
      if (info.rarity != *rarity) continue;
      candidates.push_back(&info);
      weights.push_back(1);
      continue;
    }
    int weight = high_tier ? 1 : 6;
    if (info.rarity == RelicRarity::kRare) weight = high_tier ? 4 : 3;
    if (info.rarity == RelicRarity::kLegendary) weight = high_tier ? 8 : 1;
    const bool preferred =
        (hero_slot == 0 && info.category == RelicCategory::kAttack) ||
        (hero_slot == 1 && info.category == RelicCategory::kDefense) ||
        (hero_slot == 2 && info.category == RelicCategory::kDraw) ||
        (hero_slot == 3 && info.category == RelicCategory::kEnergy) ||
        (hero_slot == 4 && info.category == RelicCategory::kHealth);
    candidates.push_back(&info);
    weights.push_back(preferred ? weight * 2 : weight);
  }
  if (candidates.empty()) return std::nullopt;
  std::discrete_distribution<int> pick(weights.begin(), weights.end());
  const auto& info = *candidates[pick(rng)];
  if (!relics.AddRelic(combat::MakeDropRelic(info.id))) return std::nullopt;
  if (drops != nullptr) drops->push_back(info.id);
  return info;
}

combat::RelicRarity ChestRelicRarity(sandbox::ChestTemplate type) {
  using sandbox::ChestTemplate;
  switch (type) {
    case ChestTemplate::kWooden:
      return combat::RelicRarity::kCommon;
    case ChestTemplate::kIron:
      return combat::RelicRarity::kRare;
    case ChestTemplate::kGolden:
      return combat::RelicRarity::kLegendary;
  }
  return combat::RelicRarity::kCommon;
}

int RollChestGold(sandbox::ChestTemplate type, std::mt19937& rng) {
  int low = 3;
  int high = 6;
  if (type == sandbox::ChestTemplate::kIron) {
    low = 6;
    high = 10;
  } else if (type == sandbox::ChestTemplate::kGolden) {
    low = 10;
    high = 16;
  }
  return std::uniform_int_distribution<int>(low, high)(rng);
}

bool ChestYieldsRelic(sandbox::ChestTemplate /*type*/,
                      std::mt19937& /*rng*/) {
  // 三种宝箱各对应一个遗物档次，打开即从该档次随机抽取一件。
  return true;
}

std::vector<CardSpec> DeckRecipeForHero(const HeroTemplate& hero) {
  const gallery::CardCatalog& catalog = gallery::CardCatalog::Default();
  const std::vector<std::string>* card_ids = &hero.card_ids;
  if (hero.card_ids.empty()) {
    for (const gallery::DeckEntry& deck : gallery::PresetDecks()) {
      if (deck.id == hero.deck_id) {
        card_ids = &deck.card_ids;
        break;
      }
    }
  }

  std::vector<CardSpec> recipe;
  for (const std::string& id : *card_ids) {
    const gallery::CardEntry* entry = catalog.Find(id);
    if (entry != nullptr) {
      recipe.push_back(gallery::ToCardSpec(*entry));
    }
  }
  if (!recipe.empty()) {
    return recipe;
  }

  // Fallback for a missing preset deck: the plain warrior deck.
  for (int i = 0; i < 4; ++i) {
    CardSpec strike;
    strike.kind = CardKind::kActive;
    strike.name = "打击";
    strike.cost = 1;
    strike.damage = 6;
    recipe.push_back(strike);
  }
  for (int i = 0; i < 4; ++i) {
    CardSpec defend;
    defend.kind = CardKind::kPassive;
    defend.name = "防御";
    defend.cost = 1;
    defend.block = 5;
    recipe.push_back(defend);
  }
  CardSpec cleave;
  cleave.kind = CardKind::kActive;
  cleave.name = "劈砍";
  cleave.cost = 2;
  cleave.damage = 6;
  cleave.scope = TargetScope::kTargetAndBehind;
  recipe.push_back(cleave);
  CardSpec heavy;
  heavy.kind = CardKind::kActive;
  heavy.name = "重击";
  heavy.cost = 2;
  heavy.damage = 8;
  heavy.stun = 1;
  recipe.push_back(heavy);
  return recipe;
}

std::vector<CardSpec> DeckRecipeForSlot(int hero_slot) {
  return DeckRecipeForHero(HeroForSlot(hero_slot));
}

Run::Run(std::uint32_t seed, int hero_slot, sandbox::MapDef map)
    : Run(seed, HeroForSlot(hero_slot), std::move(map)) {
  hero_slot_ = hero_slot;
}

Run::Run(std::uint32_t seed, HeroTemplate hero, sandbox::MapDef map)
    : hero_template_(std::move(hero)),
      hero_(hero_template_.name, hero_template_.max_hp,
            hero_template_.base_energy),
      deck_(MakeStarterCardsImpl(hero_template_), seed),
      map_(std::move(map)),
      rng_(seed ^ 0x9e3779b9u) {
  // A preset template keeps its slot, so restarting a run still reports the
  // hero it came from. A custom hero carries its own cards and has no slot.
  if (hero_template_.card_ids.empty()) {
    for (int slot = 0; slot < kHeroSlotCount; ++slot) {
      const auto preset = HeroForSlot(slot);
      if (preset.name == hero_template_.name && preset.role == hero_template_.role &&
          preset.max_hp == hero_template_.max_hp &&
          preset.base_energy == hero_template_.base_energy &&
          preset.deck_id == hero_template_.deck_id) {
        hero_slot_ = slot;
        break;
      }
    }
  }
  // 槽位顺序与 HeroForSlot 一致。自定义英雄不自动装备预设遗物
  if (std::unique_ptr<combat::Relic> starter = MakeStarterRelic(hero_slot_)) {
    relics_.AddRelic(std::move(starter));
  }
  if (map_.PlayProblem().empty()) {
    available_ = map_.FirstLayer();
  }
}

std::string Run::Checkpoint(int pending) const {
  if (state_ != RunState::kChoosingLevel) return {};
  if (pending < 0) pending = shop_level_ >= 0 ? shop_level_ : resume_level_;
  if (pending != -1 && !CanEnter(pending)) return {};
  const auto& hero = hero_template_;
  std::ostringstream out;
  out << "SPIRE-RUN-2\n" << std::quoted(hero.name) << ' ' << std::quoted(hero.role)
      << ' ' << hero.max_hp << ' ' << hero.base_energy << ' ' << hero.deck_id
      << ' ' << hero_.hp() << ' ' << gold_ << ' ' << strength_potion_pending_
      << ' ' << pending << '\n';
  out << hero.card_ids.size();
  for (const auto& id : hero.card_ids) out << ' ' << id;
  const auto names = deck_.AllCardNames();
  out << '\n' << names.size();
  const auto& entries = gallery::CardCatalog::Default().entries();
  for (const auto& name : names) {
    const auto it = std::find_if(entries.begin(), entries.end(),
        [&name](const auto& entry) { return entry.name == name; });
    if (it == entries.end()) return {};
    out << ' ' << it->id;
  }
  out << '\n' << cleared_.size();
  for (int id : cleared_) out << ' ' << id;
  out << '\n' << drops_.size();
  for (auto id : drops_) out << ' ' << static_cast<int>(id);
  out << '\n' << std::quoted(sandbox::MapLibrary::SerializeMap(map_)) << "\nEND\n";
  return out.str();
}

std::shared_ptr<Run> Run::Restore(const std::string& data, std::uint32_t seed) {
  std::istringstream in(data);
  HeroTemplate hero;
  std::string version, map_text, end;
  int hp, gold, pending;
  bool potion;
  if (!(in >> version) || (version != "SPIRE-RUN-1" && version != "SPIRE-RUN-2") ||
      !(in >> std::quoted(hero.name) >> std::quoted(hero.role) >> hero.max_hp
           >> hero.base_energy >> hero.deck_id >> hp >> gold >> potion >> pending) ||
      hero.name.empty() || hp < 1 || hp > hero.max_hp || hero.max_hp > 200 ||
      hero.base_energy < 1 || hero.base_energy > 5 || gold < 0) return nullptr;

  const auto& catalog = gallery::CardCatalog::Default();
  auto read_cards = [&](std::vector<std::string>& ids) {
    int count;
    if (!(in >> count) || count < 0 || count > 4096) return false;
    for (int i = 0; i < count; ++i) {
      std::string id;
      if (!(in >> id) || !catalog.Find(id)) return false;
      ids.push_back(id);
    }
    return true;
  };
  std::vector<std::string> remaining;
  int count;
  if (!read_cards(hero.card_ids) || !read_cards(remaining) ||
      !(in >> count) || count < 0 || count > sandbox::kMaxLayers) return nullptr;
  std::vector<int> route(count);
  for (int& id : route) {
    if (!(in >> id)) return nullptr;
  }
  std::vector<combat::RelicId> drops;
  if (version == "SPIRE-RUN-2") {
    int size;
    if (!(in >> size) || size < 0 ||
        size > static_cast<int>(combat::DropPool().size())) return nullptr;
    for (int i = 0; i < size; ++i) {
      int id;
      if (!(in >> id)) return nullptr;
      drops.push_back(static_cast<combat::RelicId>(id));
    }
  }
  sandbox::MapLibrary maps;
  if (!(in >> std::quoted(map_text) >> end) || end != "END" ||
      !(in >> std::ws).eof() || !sandbox::MapLibrary::Parse(map_text, &maps) ||
      maps.maps().size() != 1 || !maps.maps().front().PlayProblem().empty()) {
    return nullptr;
  }
  auto restored = std::make_shared<Run>(seed, hero, maps.maps().front());
  // Replay only graph transitions, never rewards or combat effects.
  for (int id : route) {
    if (!restored->CanEnter(id)) return nullptr;
    if (sandbox::IsBattleType(restored->map_.Find(id)->type)) {
      restored->current_level_ = id;
    }
    restored->CompleteLevel(id);
  }
  if (restored->state_ != RunState::kChoosingLevel ||
      (pending != -1 && !restored->CanEnter(pending))) return nullptr;
  for (auto id : drops) {
    if (!restored->relics_.AddRelic(combat::MakeDropRelic(id))) return nullptr;
    restored->drops_.push_back(id);
  }
  restored->resume_level_ = pending;
  if (restored->AtShopStop()) restored->available_ = {pending};
  restored->gold_ = gold;
  restored->strength_potion_pending_ = potion;
  restored->hero_.TakeDamage(hero.max_hp - hp);
  restored->deck_ = combat::Deck({}, seed);
  for (const auto& id : remaining) restored->AddCatalogCard(id);
  return restored;
}

bool Run::CanEnter(int id) const {
  if (state_ != RunState::kChoosingLevel) {
    return false;
  }
  return std::find(available_.begin(), available_.end(), id) !=
             available_.end() &&
         map_.Find(id) != nullptr;
}

combat::Battle* Run::EnterLevel(int id) {
  if (!CanEnter(id)) {
    return nullptr;
  }
  const sandbox::NodeDef& node = *map_.Find(id);
  if (!sandbox::IsBattleType(node.type)) {
    return nullptr;
  }
  std::vector<std::unique_ptr<combat::Enemy>> enemies = BuildEnemies(node, rng_);
  if (enemies.empty()) {
    return nullptr;
  }
  battle_ = std::make_unique<combat::Battle>(
      hero_, deck_, std::move(enemies), &relics_);
  rewards_.clear();
  if (strength_potion_pending_) {
    battle_->GrantStrength(kStrengthPotionBonus, kStrengthPotionTurns);
    strength_potion_pending_ = false;
  }
  current_level_ = id;
  resume_level_ = -1;
  settled_ = false;
  state_ = RunState::kInBattle;
  return battle_.get();
}

std::optional<ChestReward> Run::OpenChest(int id) {
  if (!CanEnter(id)) return std::nullopt;
  const auto& node = *map_.Find(id);
  if (node.type != sandbox::LevelType::kChest) return std::nullopt;

  using sandbox::ChestTemplate;
  int low = 0;
  int high = 0;
  switch (node.chest) {
    case ChestTemplate::kWooden:
      low = 3;
      high = 6;
      break;
    case ChestTemplate::kIron:
      low = 6;
      high = 10;
      break;
    case ChestTemplate::kGolden:
      low = 10;
      high = 16;
      break;
    default:
      return std::nullopt;
  }

  const int coins = std::uniform_int_distribution<int>(low, high)(rng_);
  ChestReward reward{node.chest, coins, std::nullopt};
  reward.relic = AwardRelic(false, ChestRelicRarity(node.chest));
  reward.pool_empty = !reward.relic.has_value();
  gold_ += coins;
  rewards_.clear();
  CompleteLevel(id);
  return reward;
}

bool Run::PassLevel(int id) {
  if (!CanEnter(id) || sandbox::IsBattleType(map_.Find(id)->type) ||
      map_.Find(id)->type == sandbox::LevelType::kChest) {
    return false;
  }
  rewards_.clear();
  CompleteLevel(id);
  return true;
}

int ShopPrice(ShopItem item) {
  switch (item) {
    case ShopItem::kHealPotion:
      return 4;
    case ShopItem::kStrengthPotion:
    case ShopItem::kMagicPotion:
      return 8;
    case ShopItem::kRattanArmor:
      return 6;
    case ShopItem::kAdrenaline:
      return 4;
    case ShopItem::kGoldenBell:
    case ShopItem::kHuntingNet:
    case ShopItem::kBloodPact:
      return 10;
  }
  return 0;
}

const char* ShopItemName(ShopItem item) {
  switch (item) {
    case ShopItem::kHealPotion:
      return "恢复药水";
    case ShopItem::kStrengthPotion:
      return "力量药水";
    case ShopItem::kMagicPotion:
      return "魔法药水";
    case ShopItem::kRattanArmor:
      return "藤甲";
    case ShopItem::kAdrenaline:
      return "肾上腺素";
    case ShopItem::kGoldenBell:
      return "金钟罩";
    case ShopItem::kHuntingNet:
      return "猎网";
    case ShopItem::kBloodPact:
      return "血之契约";
  }
  return "";
}

void Run::AddCatalogCard(const std::string& card_id) {
  const gallery::CardEntry* entry =
      gallery::CardCatalog::Default().Find(card_id);
  if (entry != nullptr) {
    deck_.AddCard(combat::MakeCard(gallery::ToCardSpec(*entry)));
  }
}

void Run::RollRewards() {
  rewards_ = RollRewardCards(hero_slot_, relics_, deck_.AllCardNames(), rng_);
}

bool Run::TakeRewardCard(std::size_t index) {
  if (state_ == RunState::kInBattle || index >= rewards_.size()) {
    return false;
  }
  // Only one of the offered cards may be taken.
  for (const RewardCard& reward : rewards_) {
    if (reward.taken) {
      return false;
    }
  }
  rewards_[index].taken = true;
  AddCatalogCard(rewards_[index].card_id);
  return true;
}

bool Run::EnterShop(int id) {
  if (!CanEnter(id) || map_.Find(id)->type != sandbox::LevelType::kShop) {
    return false;
  }
  rewards_.clear();
  shop_level_ = id;
  available_ = {id};
  resume_level_ = id;
  return true;
}

bool Run::ShopOffers(ShopItem item) const {
  const auto* shop = map_.Find(shop_level_);
  const auto index = static_cast<std::size_t>(item);
  return shop && shop->type == sandbox::LevelType::kShop &&
         index < shop->shop_stock.size() && shop->shop_stock[index];
}

PurchaseResult Run::Buy(ShopItem item) {
  PurchaseResult result;
  if (shop_level_ < 0) {
    result.message = "只有在商店才能购买";
    return result;
  }
  if (!ShopOffers(item)) {
    result.message = "本店未上架该商品";
    return result;
  }
  const int price = ShopPrice(item);
  const std::string name = ShopItemName(item);
  if (gold_ < price) {
    result.message = "金币不足，" + name + "需要 " + std::to_string(price) +
                     " 金币";
    return result;
  }
  switch (item) {
    case ShopItem::kHealPotion: {
      if (hero_.hp() >= hero_.max_hp()) {
        result.message = "生命已满，不需要恢复药水";
        return result;
      }
      const int healed = hero_.Heal(std::max(1, hero_.max_hp() / 10));
      result.message = "喝下恢复药水，恢复 " + std::to_string(healed) +
                       " 点生命";
      break;
    }
    case ShopItem::kStrengthPotion:
      if (strength_potion_pending_) {
        result.message = "已经有一瓶力量药水等着下一场战斗";
        return result;
      }
      strength_potion_pending_ = true;
      result.message = "买下力量药水，下一场战斗前 5 回合伤害 +1";
      break;
    case ShopItem::kMagicPotion: {
      static const char* const kIds[] = {"frost", "spark", "lightning"};
      std::uniform_int_distribution<int> pick(0, 2);
      const std::string id = kIds[pick(rng_)];
      AddCatalogCard(id);
      const gallery::CardEntry* entry =
          gallery::CardCatalog::Default().Find(id);
      result.message = "魔法药水变成了「" +
                       (entry != nullptr ? entry->name : id) +
                       "」，已加入牌组";
      break;
    }
    case ShopItem::kRattanArmor:
      AddCatalogCard("rattan_armor");
      result.message = "买下「藤甲」，已加入牌组";
      break;
    case ShopItem::kAdrenaline:
      AddCatalogCard("adrenaline");
      result.message = "买下「肾上腺素」，已加入牌组";
      break;
    case ShopItem::kGoldenBell:
      AddCatalogCard("golden_bell");
      result.message = "买下「金钟罩」，已加入牌组";
      break;
    case ShopItem::kHuntingNet:
      AddCatalogCard("hunting_net");
      result.message = "买下「猎网」，已加入牌组";
      break;
    case ShopItem::kBloodPact:
      AddCatalogCard("blood_pact");
      result.message = "买下「血之契约」，已加入牌组";
      break;
  }
  gold_ -= price;
  result.ok = true;
  return result;
}

bool Run::LeaveShop() {
  if (shop_level_ < 0) {
    return false;
  }
  shop_level_ = -1;
  return true;
}

bool Run::AtShopStop() const {
  const auto* node = map_.Find(resume_level_);
  return node && node->type == sandbox::LevelType::kShop;
}

bool Run::AdvanceShop() {
  if (shop_level_ >= 0 || !AtShopStop()) return false;
  return PassLevel(resume_level_);
}

void Run::CompleteLevel(int id) {
  resume_level_ = -1;
  cleared_.push_back(id);
  const sandbox::NodeDef* node = map_.Find(id);
  available_ = node != nullptr ? node->next : std::vector<int>();
  state_ = available_.empty() ? RunState::kWon : RunState::kChoosingLevel;
}

// 每件候选遗物有自己的权重。同职业偏好的类别权重翻倍
std::optional<combat::RelicInfo> Run::AwardRelic(
    bool high_tier, std::optional<combat::RelicRarity> rarity) {
  return run::AwardRelic(relics_, &drops_, hero_slot_, high_tier, rng_,
                         rarity);
}

const Settlement* Run::Settle() {
  if (battle_ == nullptr || !battle_->IsOver()) {
    return nullptr;
  }
  if (settled_) {
    return &settlement_;
  }
  settled_ = true;

  const bool won = battle_->phase() == combat::BattlePhase::kVictory;
  settlement_ = Settlement{};
  settlement_.level_id = current_level_;
  settlement_.won = won;
  settlement_.summary = battle_->summary();
  settlement_.hero_hp = hero_.hp();
  settlement_.hero_max_hp = hero_.max_hp();
  if (won) {
    const sandbox::NodeDef* node = map_.Find(current_level_);
    if (node != nullptr) {
      settlement_.gold_earned = GoldForNode(*node);
      // 先结算已有遗物，再发放新遗物，避免追溯奖励
      if (HasRelic(combat::RelicId::kPurse)) settlement_.gold_earned += 2;
      gold_ += settlement_.gold_earned;
      if (node->next.size() > 1 && HasRelic(combat::RelicId::kCompass)) {
        settlement_.compass_heal = hero_.Heal(3);
        settlement_.hero_hp = hero_.hp();
      }
      if (node->type == sandbox::LevelType::kEliteBattle ||
          node->type == sandbox::LevelType::kBossBattle) {
        settlement_.relic_reward =
            AwardRelic(node->type == sandbox::LevelType::kBossBattle);
      }
    }
  }
  settlement_.gold_total = gold_;

  // Hp carries over; block, energy and statuses belong to a single battle.
  hero_.ClearBlock();
  hero_.ClearStatuses();
  hero_.RefillEnergy();

  available_.clear();
  if (!won) {
    state_ = RunState::kLost;
  } else {
    CompleteLevel(current_level_);
  }
  settlement_.run_finished = state_ != RunState::kChoosingLevel;
  if (won && !settlement_.run_finished) {
    RollRewards();
  }
  return &settlement_;
}

}  // namespace sts::run
