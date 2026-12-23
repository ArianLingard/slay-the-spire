// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/relic_view.h"

#include <string>
#include <utility>

#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::ui {

const char* RelicRank(const combat::RelicInfo& info) {
  if (info.starter) return "初始";
  if (info.rarity == combat::RelicRarity::kLegendary) return "传说";
  if (info.rarity == combat::RelicRarity::kRare) return "稀有";
  return "普通";
}

cocos2d::Color4B RelicColor(const combat::RelicInfo& info) {
  if (info.starter) return {120, 228, 182, 255};
  if (info.rarity == combat::RelicRarity::kLegendary) return TitleColor();
  if (info.rarity == combat::RelicRarity::kRare) return {139, 194, 255, 255};
  return TextColor();
}

void AddRelicButton(cocos2d::Node* parent, const combat::RelicInfo& info,
                    const cocos2d::Vec2& pos, float width,
                    std::function<void()> click) {
  auto* button = AddSizedButton(parent, info.name, {width, 44}, pos,
                                std::move(click), 21);
  if (!button) return;
  auto* mark = cocos2d::LayerColor::create(RelicColor(info), 5, 32);
  mark->setPosition(6, 6);
  button->addChild(mark, 2);
}

std::string RelicBattleSummary(const combat::BattleLog& log,
                               const std::string& relic_name) {
  const std::string prefix = "[遗物] " + relic_name + "：";
  int count = 0;
  std::string summary;
  for (const auto& line : log.entries()) {
    if (line.find(prefix) != 0) continue;
    ++count;
    summary = line.substr(prefix.size());
  }
  if (count == 0) return std::string();
  return "本场记录 " + std::to_string(count) + " 次，最近一次\n" + summary;
}

void ShowRelicScreen(const std::vector<RelicEntry>& entries,
                     std::optional<combat::RelicId> selected) {
  auto* scene = cocos2d::Scene::create();
  if (!scene) return;
  AddBackground(scene);
  std::size_t owned = 0;
  for (const auto& entry : entries) {
    if (entry.equipped) ++owned;
  }
  AddLeftLabel(scene, "遗物图鉴", 42, TitleColor(), {62, 651});
  AddLeftLabel(scene, "本局已装备 " + std::to_string(owned) + " 件",
               23, TextColor(), {290, 647});
  AddSizedButton(scene, "返回对局", {174, 48}, {1130, 650}, []() {
    cocos2d::Director::getInstance()->popScene();
  }, 23);

  auto* panel = cocos2d::LayerColor::create({32, 36, 55, 255}, 404, 490);
  panel->setPosition(818, 90);
  scene->addChild(panel);
  auto* detail = cocos2d::Node::create();
  panel->addChild(detail);
  auto* border = cocos2d::DrawNode::create();
  scene->addChild(border, 3);
  // 当前最多 1 件初始遗物和 15 件掉落遗物，按四列排布
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const RelicEntry& entry = entries[i];
    const auto& info = entry.info;
    const float x = 146.0f + 188.0f * (i % 4);
    const float y = 520.0f - 125.0f * (i / 4);
    AddLabel(scene, entry.status, 18,
             entry.equipped ? RelicColor(info) : MutedTextColor(), {x, y - 44});
    // 回调按值保存展示信息，不引用函数结束时销毁的 entries
    auto show = [detail, border, entry, x, y]() {
      detail->removeAllChildren();
      border->clear();
      border->drawRect({x - 87, y - 27}, {x + 87, y + 27},
                       cocos2d::Color4F(RelicColor(entry.info)));
      AddLeftLabel(detail, entry.status, 21, RelicColor(entry.info),
                   {30, 433});
      AddLeftLabel(detail, entry.info.name, 38, TextColor(), {30, 364});
      auto* text = AddLeftLabel(detail, entry.info.description, 24,
                                TextColor(), {30, 292});
      if (text) {
        text->setAnchorPoint({0, 1});
        text->setLineBreakWithoutSpace(true);
        text->setMaxLineWidth(344);
      }
      // 显示本场战斗中最近一次遗物效果
      if (!entry.summary.empty()) {
        auto* record = AddLeftLabel(detail, entry.summary, 19, EnergyColor(),
                                    {30, 174});
        if (record) {
          record->setAnchorPoint({0, 1});
          record->setLineBreakWithoutSpace(true);
          record->setMaxLineWidth(344);
        }
      }
      AddLeftLabel(detail,
                   entry.equipped ? "本局已装备" : "来源：精英、Boss 或宝箱",
                   19, MutedTextColor(), {30, 55});
    };
    AddRelicButton(scene, info, {x, y}, 164, show);
    if (selected ? *selected == info.id : i == 0) show();
  }
  cocos2d::Director::getInstance()->pushScene(scene);
}

}  // namespace sts::ui
