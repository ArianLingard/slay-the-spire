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

    log.Add("[遗物] " + Name() + "：获得" + std::to_string(gained) +
            "点护盾（当前" + std::to_string(hero.block()) + "）");
}

const RelicInfo MoltenBadge::kInfo{
    RelicId::kMoltenBadge, RelicCategory::kDefense, RelicRarity::kCommon,
    "熔火徽章", "每回合首次打出主动牌时获得2点基础护盾", true, 10};

const RelicInfo& MoltenBadge::info() const {
  return kInfo;
}

void MoltenBadge::OnTurnStart(Hero&, BattleLog&) {
  used_ = false;
}

const RelicInfo VenomFang::kInfo{
    RelicId::kVenomFang, RelicCategory::kAttack, RelicRarity::kCommon,
    "淬毒獠牙", "每回合首次成功施毒时，给第一个中毒的存活敌人额外施加1层中毒", true, 10};

const RelicInfo& VenomFang::info() const {
  return kInfo;
}

void VenomFang::OnTurnStart(Hero&, BattleLog&) {
  used_ = false;
}

const RelicInfo StarCrystal::kInfo{
    RelicId::kStarCrystal, RelicCategory::kEnergy, RelicRarity::kCommon,
    "星辉水晶", "每场首次打出技能牌或施加冰冻、灼烧时获得1点能量", true, 10};

const RelicInfo& StarCrystal::info() const {
  return kInfo;
}

void StarCrystal::OnBattleStart(Hero&, BattleLog&) {
  used_ = false;
}

const RelicInfo QiDanTian::kInfo{
    RelicId::kQiDanTian, RelicCategory::kEnergy, RelicRarity::kCommon,
    "气沉丹田", "回合结束时每点未使用的能量使下回合获得2点力量", true, 10};

const RelicInfo& QiDanTian::info() const {
  return kInfo;
}

void QiDanTian::OnTurnEnd(Hero& hero, BattleLog& log) {
  const int left = hero.energy();
  if (left <= 0) return;
  hero.AddStrength(2 * left);
  log.Add("[遗物] " + Name() + "：留存" + std::to_string(left) +
          "点能量，下回合力量+" + std::to_string(2 * left) + "（当前力量" +
          std::to_string(hero.strength()) + "）");
}

const RelicInfo ForestHeart::kInfo{
    RelicId::kForestHeart, RelicCategory::kHealth, RelicRarity::kCommon,
    "森林之心", "战斗胜利时恢复3点生命", true, 10};

const RelicInfo& ForestHeart::info() const {
  return kInfo;
}

void MoltenBadge::OnCardPlayed(const RelicCardEvent& event, Hero& hero,
                               BattleLog& log) {
  if (used_ || event.kind != CardKind::kActive) return;
  used_ = true;
  const int before = hero.block();
  hero.GainBlock(2);
  log.Add("[遗物] " + Name() + "：获得" +
          std::to_string(hero.block() - before) + "点护盾（当前" +
          std::to_string(hero.block()) + "）");
}

void VenomFang::OnCardPlayed(const RelicCardEvent& event, Hero&,
                             BattleLog& log) {
  if (used_ || !event.poisoned || !event.poisoned->IsAlive()) return;
  used_ = true;
  event.poisoned->AddPoison(1);
  log.Add("[遗物] " + Name() + "：" + event.poisoned->name() +
          "额外中毒1层（当前" + std::to_string(event.poisoned->poison()) +
          "层）");
}

void StarCrystal::OnCardPlayed(const RelicCardEvent& event, Hero& hero,
                               BattleLog& log) {
  if (used_ || (event.kind != CardKind::kSkill && !event.applied_element)) {
    return;
  }
  used_ = true;
  hero.GainEnergy(1);
  log.Add("[遗物] " + Name() + "：获得1点能量（当前" +
          std::to_string(hero.energy()) + "）");
}

void ForestHeart::OnBattleWon(Hero& hero, BattleLog& log) {
  const int healed = hero.Heal(3);
  log.Add("[遗物] " + Name() + "：恢复" + std::to_string(healed) +
          "点生命（当前" + std::to_string(hero.hp()) + "/" +
          std::to_string(hero.max_hp()) + "）");
}

// 只保存不可变的定义。触发次数属于每个玩家装备的实例
const std::vector<RelicInfo>& StarterPool() {
  static const std::vector<RelicInfo> pool = [] {
    std::vector<RelicInfo> items;
    items.push_back(EmberCharm().info());
    items.push_back(MoltenBadge().info());
    items.push_back(VenomFang().info());
    items.push_back(StarCrystal().info());
    items.push_back(ForestHeart().info());
    items.push_back(QiDanTian().info());
    return items;
  }();
  return pool;
}

const std::vector<RelicInfo>& DropPool() {
  static const std::vector<RelicInfo> pool = {
      {RelicId::kDawnCell, RelicCategory::kEnergy, RelicRarity::kCommon,
       "朝露电池", "开战获得1点能量", false, 20},
      {RelicId::kTideClock, RelicCategory::kEnergy, RelicRarity::kRare,
       "潮汐钟", "每3回合获得1点能量", false, 20},
      {RelicId::kSunCore, RelicCategory::kEnergy, RelicRarity::kLegendary,
       "曜石核心", "每回合开始获得1点能量", false, 20},
      {RelicId::kIronSeal, RelicCategory::kAttack, RelicRarity::kRare,
       "铸铁印", "开战获得1点力量", false, 20},
      {RelicId::kRedQuill, RelicCategory::kAttack, RelicRarity::kLegendary,
       "赤羽笔", "每打出3张主动牌获得1点力量", false, 20},
      {RelicId::kBriar, RelicCategory::kAttack, RelicRarity::kCommon,
       "荆棘种", "开战获得1层荆棘", false, 20},
      {RelicId::kShell, RelicCategory::kDefense, RelicRarity::kCommon,
       "贝壳扣", "开战获得4点基础护盾", false, 20},
      {RelicId::kSilk, RelicCategory::kDefense, RelicRarity::kRare,
       "流云绸", "开战获得1点敏捷", false, 5},
      {RelicId::kNightWall, RelicCategory::kDefense, RelicRarity::kLegendary,
       "暮色城墙", "回合结束时若无护盾，获得5点基础护盾", false, 20},
      {RelicId::kNotebook, RelicCategory::kDraw, RelicRarity::kCommon,
       "旧手札", "首回合额外抽1张牌", false, 20},
      {RelicId::kAtlas, RelicCategory::kDraw, RelicRarity::kRare,
       "星图卷", "每个偶数回合额外抽1张牌", false, 20},
      {RelicId::kDew, RelicCategory::kHealth, RelicRarity::kCommon,
       "甘露瓶", "开战恢复2点生命", false, 20},
      {RelicId::kRoot, RelicCategory::kHealth, RelicRarity::kRare,
       "长青根", "开战获得2层再生", false, 20},
      {RelicId::kPurse, RelicCategory::kGold, RelicRarity::kCommon,
       "铜铃钱袋", "每场胜利多获2枚金币", false, 20},
      {RelicId::kCompass, RelicCategory::kMap, RelicRarity::kRare,
       "岔路罗盘", "战胜有多条出口的关卡后恢复3点生命", false, 20},
  };
  return pool;
}

namespace {

class DropRelic final : public Relic {
 public:
  explicit DropRelic(const RelicInfo& info) : info_(info) {}
  const RelicInfo& info() const override { return info_; }
  void OnBattleStart(Hero& hero, BattleLog& log) override;
  void OnTurnStart(Hero& hero, BattleLog& log) override;
  void OnTurnEnd(Hero& hero, BattleLog& log) override;
  void OnCardPlayed(const RelicCardEvent& event, Hero& hero,
                    BattleLog& log) override;

 private:
  const RelicInfo& info_;
  int turn_ = 0;
  int attacks_ = 0;
};

void DropRelic::OnBattleStart(Hero& hero, BattleLog& log) {
  turn_ = 0;
  attacks_ = 0;
  const int hp = hero.hp();
  const int block = hero.block();
  switch (info_.id) {
    case RelicId::kDawnCell: hero.GainEnergy(1); break;
    case RelicId::kIronSeal: hero.AddStrength(1); break;
    case RelicId::kBriar: hero.AddThorns(1); break;
    case RelicId::kShell: hero.GainBlock(4); break;
    case RelicId::kSilk: hero.AddDexterity(1); break;
    case RelicId::kDew: hero.Heal(2); break;
    case RelicId::kRoot: hero.AddRegeneration(2); break;
    default: return;
  }
  std::string text = Description();
  if (info_.id == RelicId::kDew) {
    text = "恢复" + std::to_string(hero.hp() - hp) + "点生命（当前" +
           std::to_string(hero.hp()) + "）";
  } else if (info_.id == RelicId::kShell) {
    text = "获得" + std::to_string(hero.block() - block) + "点护盾（当前" +
           std::to_string(hero.block()) + "）";
  }
  log.Add("[遗物] " + Name() + "：" + text);
}

void DropRelic::OnTurnStart(Hero& hero, BattleLog& log) {
  ++turn_;
  if (info_.id == RelicId::kSunCore ||
      (info_.id == RelicId::kTideClock && turn_ % 3 == 0)) {
    hero.GainEnergy(1);
    log.Add("[遗物] " + Name() + "：获得1点能量（当前" +
            std::to_string(hero.energy()) + "）");
  }
}

void DropRelic::OnTurnEnd(Hero& hero, BattleLog& log) {
  if (info_.id != RelicId::kNightWall || hero.block() != 0) return;
  hero.GainBlock(5);
  log.Add("[遗物] " + Name() + "：获得" + std::to_string(hero.block()) +
          "点护盾");
}

void DropRelic::OnCardPlayed(const RelicCardEvent& event, Hero& hero,
                             BattleLog& log) {
  if (info_.id != RelicId::kRedQuill || event.kind != CardKind::kActive) return;
  if (++attacks_ % 3 == 0) {
    hero.AddStrength(1);
    log.Add("[遗物] " + Name() + "：力量+1（当前" +
            std::to_string(hero.strength()) + "）");
  }
}

}  // namespace

std::unique_ptr<Relic> MakeDropRelic(RelicId id) {
  for (const auto& info : DropPool()) {
    if (info.id == id) return std::make_unique<DropRelic>(info);
  }
  return nullptr;
}

} // namespace sts::combat