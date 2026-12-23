// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_COMBAT_RELIC_H_
#define STS_COMBAT_RELIC_H_

#include <memory>
#include <string>
#include <vector>

#include "combat/battle_log.h"
#include "combat/card.h"
#include "combat/hero.h"

namespace sts::combat
{
// 遗物唯一编号
enum class RelicId
{
    kEmberCharm = 1,
    kMoltenBadge,
    kVenomFang,
    kStarCrystal,
    kForestHeart,
    kQiDanTian = 6,
    // 存档使用这些编号，新增时不要重排
    kDawnCell = 101,
    kTideClock = 102,
    kSunCore = 103,
    kIronSeal = 104,
    kRedQuill = 105,
    kBriar = 106,
    kShell = 107,
    kSilk = 108,
    kNightWall = 109,
    kNotebook = 110,
    kAtlas = 111,
    kDew = 112,
    kRoot = 113,
    kPurse = 114,
    kCompass = 115,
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
// 只在本次回调内借用目标，移除死亡敌人后不能再访问
struct RelicCardEvent {
  CardKind kind;
  Combatant* poisoned = nullptr;
  bool applied_element = false;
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
    virtual void OnTurnStart(Hero&, BattleLog&) {}
    virtual void OnCardPlayed(const RelicCardEvent&, Hero&, BattleLog&) {}
    virtual void OnTurnEnd(Hero&, BattleLog&) {}
    virtual void OnBattleWon(Hero&, BattleLog&) {}
};

// 掉落池不含初始遗物，未知编号返回空指针
const std::vector<RelicInfo>& DropPool();
// 初始遗物池（五名预设英雄的专属遗物与淬毒獠牙），供遗物图册展示。
const std::vector<RelicInfo>& StarterPool();
std::unique_ptr<Relic> MakeDropRelic(RelicId id);

// 余烬护符
class EmberCharm final : public Relic
{
  public:
    const RelicInfo &info() const override;

    void OnBattleStart(Hero &hero, BattleLog &log) override;

  private:
    static const RelicInfo kInfo;
};

// 熔火徽章
class MoltenBadge final : public Relic {
 public:
  const RelicInfo& info() const override;
  void OnTurnStart(Hero&, BattleLog&) override;
  void OnCardPlayed(const RelicCardEvent& event, Hero& hero, BattleLog& log) override;

 private:
  static const RelicInfo kInfo;
  bool used_ = false;
};

// 淬毒獠牙
class VenomFang final : public Relic {
 public:
  const RelicInfo& info() const override;
  void OnTurnStart(Hero&, BattleLog&) override;
  void OnCardPlayed(const RelicCardEvent& event, Hero& hero, BattleLog& log) override;

 private:
  static const RelicInfo kInfo;
  bool used_ = false;
};

// 星辉水晶
class StarCrystal final : public Relic {
 public:
  const RelicInfo& info() const override;
  void OnBattleStart(Hero&, BattleLog&) override;
  void OnCardPlayed(const RelicCardEvent& event, Hero& hero, BattleLog& log) override;

 private:
  static const RelicInfo kInfo;
  bool used_ = false;
};

// 森林之心
class ForestHeart final : public Relic {
 public:
  const RelicInfo& info() const override;
  void OnBattleWon(Hero& hero, BattleLog& log) override;

 private:
  static const RelicInfo kInfo;
};

// 气沉丹田：回合结束时剩余 x 点能量，下回合开始获得 2x 点力量
class QiDanTian final : public Relic {
 public:
  const RelicInfo& info() const override;
  void OnTurnEnd(Hero& hero, BattleLog& log) override;

 private:
  static const RelicInfo kInfo;
};

} // namespace sts::combat

#endif // STS_COMBAT_RELIC_H_