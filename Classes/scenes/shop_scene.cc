// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/shop_scene.h"

#include <memory>
#include <new>
#include <string>

#include "cocos2d.h"
#include "run/run.h"
#include "scenes/scene_manager.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

struct ShopRow {
  run::ShopItem item;
  const char* effect;
};

const ShopRow kRows[] = {
    {run::ShopItem::kHealPotion, "恢复 10% 的生命值上限"},
    {run::ShopItem::kStrengthPotion, "下一场战斗的前 5 回合，所有伤害 +1"},
    {run::ShopItem::kMagicPotion, "牌组加入一张冰霜、火花或雷击（随机）"},
    {run::ShopItem::kRattanArmor, "牌组加入一张藤甲"},
    {run::ShopItem::kAdrenaline, "牌组加入一张肾上腺素（回满能量）"},
    {run::ShopItem::kGoldenBell, "牌组加入一张金钟罩（下一回合无敌）"},
    {run::ShopItem::kHuntingNet, "牌组加入一张猎网（清除飞行状态，消耗）"},
    {run::ShopItem::kBloodPact, "牌组加入一张血之契约（0 费，回复上轮失血，消耗）"},
};

constexpr float kRowX = 640.0f;
constexpr float kFirstRowY = 515.0f;
constexpr float kRowStep = 52.0f;

}  // namespace

ShopScene* ShopScene::Create() {
  const std::shared_ptr<run::Run> run = CurrentRun();
  if (run == nullptr || run->shop_level() < 0) {
    return nullptr;
  }
  auto* scene = new (std::nothrow) ShopScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool ShopScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "商店");
  Rebuild();
  return true;
}

void ShopScene::Rebuild() {
  if (content_ != nullptr) {
    content_->removeFromParent();
  }
  content_ = cocos2d::Node::create();
  addChild(content_);

  const std::shared_ptr<run::Run> run = CurrentRun();
  if (run == nullptr) {
    return;
  }
  const combat::Hero& hero = run->hero();
  const float center_x = ui::kDesignWidth / 2.0f;
  ui::AddLabel(content_,
               "金币 " + std::to_string(run->gold()) + "    生命 " +
                   std::to_string(hero.hp()) + "/" +
                   std::to_string(hero.max_hp()) + "    牌组 " +
                   std::to_string(run->deck().total_cards()) + " 张",
               ui::kBodyFontSize, ui::TitleColor(),
               cocos2d::Vec2(center_x, 600.0f));
  ui::AddLabel(content_,
               run->strength_potion_pending()
                   ? "力量药水已备好，将在下一场战斗生效"
                   : "点击商品查看价格，确认后扣款",
               ui::kSmallFontSize, ui::MutedTextColor(),
               cocos2d::Vec2(center_x, 555.0f));

  if (pending_item_ >= 0) {
    const auto item = static_cast<run::ShopItem>(pending_item_);
    const int price = run::ShopPrice(item);
    ui::AddLabel(content_, std::string("购买「") + run::ShopItemName(item) +
                     "」？", 34, ui::TitleColor(), {center_x, 430});
    ui::AddLabel(content_, "价格 " + std::to_string(price) + " 金币    当前余额 " +
                     std::to_string(run->gold()) + " 金币",
                 25, ui::TextColor(), {center_x, 365});
    ui::AddSizedButton(content_, "取消", {220, 56}, {495, 245}, [this]() {
      pending_item_ = -1;
      RequestRebuild();
    }, 24);
    ui::AddSizedButton(content_, "确认购买", {220, 56}, {785, 245}, [this, item]() {
      if (pending_item_ != static_cast<int>(item)) return;
      pending_item_ = -1;
      const auto current = CurrentRun();
      if (!current) return;
      const auto result = current->Buy(item);
      if (result.ok) SaveProgress();
      message_ = result.message;
      message_ok_ = result.ok;
      RequestRebuild();
    }, 24);
    return;
  }

  int shown = 0;
  for (const ShopRow& row : kRows) {
    if (!run->ShopOffers(row.item)) continue;
    const float y = kFirstRowY - kRowStep * shown++;
    const std::string label = std::string(run::ShopItemName(row.item)) +
                              "    " +
                              std::to_string(run::ShopPrice(row.item)) +
                              " 金币";
    const run::ShopItem item = row.item;
    ui::AddSizedButton(
        content_, label, cocos2d::Size(360.0f, 52.0f),
        cocos2d::Vec2(kRowX - 330.0f, y),
        [this, item]() {
          pending_item_ = static_cast<int>(item);
          message_.clear();
          RequestRebuild();
        },
        26.0f);
    ui::AddLeftLabel(content_, row.effect, ui::kSmallFontSize + 2.0f,
                     ui::TextColor(), cocos2d::Vec2(kRowX - 120.0f, y));
  }

  if (shown == 0) {
    ui::AddLabel(content_, "本店暂无商品", ui::kBodyFontSize,
                 ui::MutedTextColor(), cocos2d::Vec2(center_x, 360.0f));
  }
  if (!message_.empty()) {
    ui::AddLabel(content_, message_, ui::kBodyFontSize,
                 message_ok_ ? ui::TitleColor() : ui::WarningColor(),
                 cocos2d::Vec2(center_x, 135.0f));
  }
  ui::AddSizedButton(content_, "离开商店", cocos2d::Size(260.0f, 56.0f),
                     cocos2d::Vec2(center_x, 70.0f),
                     []() {
                       const std::shared_ptr<run::Run> current = CurrentRun();
                       if (current != nullptr) {
                         current->LeaveShop();
                       }
                       GoTo(SceneId::kLevelMap);
                     },
                     26.0f);
}

}  // namespace sts::scenes
