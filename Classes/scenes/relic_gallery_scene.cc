// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/relic_gallery_scene.h"

#include <cstddef>
#include <new>
#include <string>

#include "cocos2d.h"
#include "scenes/scene_manager.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kColumnX[2] = {190.0f, 400.0f};
constexpr float kListFirstY = 578.0f;
constexpr float kListStepY = 50.0f;
constexpr std::size_t kRows = 11;
constexpr float kDetailX = 900.0f;

const char* CategoryName(combat::RelicCategory category) {
  switch (category) {
    case combat::RelicCategory::kEnergy:
      return "能量";
    case combat::RelicCategory::kGold:
      return "金币";
    case combat::RelicCategory::kAttack:
      return "进攻";
    case combat::RelicCategory::kDefense:
      return "防御";
    case combat::RelicCategory::kDraw:
      return "抽牌";
    case combat::RelicCategory::kHealth:
      return "血量";
    case combat::RelicCategory::kMap:
      return "地图";
  }
  return "其他";
}

const char* RarityName(combat::RelicRarity rarity) {
  switch (rarity) {
    case combat::RelicRarity::kCommon:
      return "普通";
    case combat::RelicRarity::kRare:
      return "稀有";
    case combat::RelicRarity::kLegendary:
      return "传说";
  }
  return "普通";
}

cocos2d::Color4B RelicColor(const combat::RelicInfo& info) {
  if (info.starter) return {120, 228, 182, 255};
  if (info.rarity == combat::RelicRarity::kLegendary) return ui::TitleColor();
  if (info.rarity == combat::RelicRarity::kRare) return {139, 194, 255, 255};
  return ui::TextColor();
}

}  // namespace

RelicGalleryScene* RelicGalleryScene::Create() {
  auto* scene = new (std::nothrow) RelicGalleryScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool RelicGalleryScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "遗物图册");
  ui::AddSizedButton(this, "返回主菜单", cocos2d::Size(200.0f, 52.0f),
                     cocos2d::Vec2(120.0f, 665.0f),
                     []() { GoTo(SceneId::kMainMenu); }, 24.0f);
  ui::AddLeftLabel(this, "初始遗物与掉落遗物    点击左侧遗物查看效果与来源",
                   ui::kSmallFontSize, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, 612.0f));
  relics_ = combat::StarterPool();
  for (const auto& info : combat::DropPool()) {
    relics_.push_back(info);
  }
  Rebuild();
  return true;
}

void RelicGalleryScene::Rebuild() {
  if (content_ != nullptr) {
    content_->removeFromParent();
  }
  content_ = cocos2d::Node::create();
  addChild(content_);
  if (relics_.empty()) {
    return;
  }
  if (selected_ >= relics_.size()) {
    selected_ = 0;
  }
  for (std::size_t i = 0; i < relics_.size(); ++i) {
    const std::string name = relics_[i].name;
    const std::size_t column = i / kRows;
    const std::size_t row = i % kRows;
    const float x = kColumnX[column < 2 ? column : 1];
    const float y = kListFirstY - kListStepY * static_cast<float>(row);
    auto* button = ui::AddSizedButton(
        content_, i == selected_ ? "【" + name + "】" : name,
        cocos2d::Size(196.0f, 44.0f), cocos2d::Vec2(x, y),
        [this, i]() {
          selected_ = i;
          RequestRebuild();
        }, 24.0f);
    if (button != nullptr) {
      auto* mark = cocos2d::LayerColor::create(RelicColor(relics_[i]), 5, 32);
      if (mark != nullptr) {
        mark->setPosition(6, 6);
        button->addChild(mark, 2);
      }
    }
  }

  const combat::RelicInfo& info = relics_[selected_];
  ui::AddLabel(content_, info.name, 40.0f, ui::TitleColor(),
               cocos2d::Vec2(kDetailX, 540.0f));
  ui::AddLabel(content_, std::string("分类：") + CategoryName(info.category) +
                             "    稀有度：" + RarityName(info.rarity) +
                             "    优先级：" + std::to_string(info.priority),
               22.0f, RelicColor(info), cocos2d::Vec2(kDetailX, 480.0f));
  auto* description = ui::AddLabel(content_, info.description, 26.0f,
                                   ui::TextColor(),
                                   cocos2d::Vec2(kDetailX, 420.0f));
  if (description != nullptr) {
    description->setAnchorPoint(cocos2d::Vec2(0.5f, 1.0f));
    description->setLineBreakWithoutSpace(true);
    description->setMaxLineWidth(440.0f);
    description->setAlignment(cocos2d::TextHAlignment::CENTER);
  }
  ui::AddLabel(content_,
               info.starter ? "来源：英雄初始遗物（开局自动装备）"
                            : "来源：精英战、Boss 战掉落或宝箱",
               22.0f, ui::MutedTextColor(), cocos2d::Vec2(kDetailX, 280.0f));
  ui::AddLabel(content_,
               info.starter ? "每名英雄的专属遗物在开局装备，联机两人各自装备"
                            : "同一次掉落中每名玩家各获得一件，可重复",
               20.0f, ui::MutedTextColor(), cocos2d::Vec2(kDetailX, 236.0f));
}

}  // namespace sts::scenes
