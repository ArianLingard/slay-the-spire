// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/battle_layout.h"

#include <algorithm>
#include <utility>

#include "ui/hp_bar.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::ui {

std::string IntentText(const combat::Enemy& enemy) {
  if (enemy.knocked_down()) return "意图：已取消（被击落）";
  if (enemy.freeze() > 0) return "意图：已取消（冰冻）";
  const combat::Intent& intent = enemy.intent();
  switch (intent.kind) {
    case combat::IntentKind::kAttack:
      // A special attack names itself instead of the plain "attack".
      return "意图：" + (intent.special.empty() ? std::string("攻击")
                                                 : intent.special) +
             " " + std::to_string(intent.value);
    case combat::IntentKind::kDefend:
      return "意图：防御 " + std::to_string(intent.value);
    case combat::IntentKind::kUnknown:
      break;
  }
  return "意图：未知";
}

std::string StatusText(const combat::Combatant& unit) {
  const struct {
    const char* name;
    int stacks;
  } marks[] = {
      {"力量", unit.strength()},     {"敏捷", unit.dexterity()},
      {"易伤", unit.vulnerable()},   {"虚弱", unit.weak()},
      {"脆弱", unit.frail()},        {"中毒", unit.poison()},
      {"灼烧", unit.burn()},         {"冰冻", unit.freeze()},
      {"眩晕", unit.stun()},         {"固守", unit.fortify()},
      {"专注", unit.focus()},        {"再生", unit.regeneration()},
      {"荆棘", unit.thorns()},
  };
  std::string text;
  for (const auto& mark : marks) {
    if (mark.stacks <= 0) {
      continue;
    }
    if (!text.empty()) {
      text += "    ";
    }
    text += mark.name;
    text += " " + std::to_string(mark.stacks);
  }
  const auto* enemy = dynamic_cast<const combat::Enemy*>(&unit);
  if (enemy != nullptr && enemy->flying_layers() > 0) {
    if (!text.empty()) text += "    ";
    text += "飞行 " + std::to_string(enemy->flying_layers());
  }
  if (unit.poison_penalty()) text += "  中毒输出 -2";
  if (unit.flow()) {
    if (!text.empty()) {
      text += "    ";
    }
    text += "心流";
  }
  if (unit.invincible()) {
    if (!text.empty()) {
      text += "    ";
    }
    text += "无敌";
  }
  if (unit.dodge_next_attack()) {
    if (!text.empty()) {
      text += "    ";
    }
    text += "闪避";
  }
  return text;
}

cocos2d::Node* CreateUnitPanel(cocos2d::Node* parent,
                               const combat::Combatant& unit,
                               const std::string& display_name,
                               const std::string& status, float bar_width,
                               float zone_width, float name_font_size,
                               float status_font_size,
                               const cocos2d::Color4B& status_color,
                               TargetZone::Mode zone_mode,
                               std::function<void()> on_click) {
  auto* panel = cocos2d::Node::create();
  if (panel == nullptr) {
    return nullptr;
  }
  // The panel is laid out around its health bar and scaled about it.
  auto* zone = TargetZone::Create(
      cocos2d::Size(zone_width, kZoneHeight), std::move(on_click));
  if (zone != nullptr) {
    zone->SetMode(zone_mode);
    panel->addChild(zone);
  }
  AddLabel(panel, display_name, name_font_size, TitleColor(),
           cocos2d::Vec2(0.0f, kPanelNameY - kPanelBarY));
  auto* bar = HpBar::Create(cocos2d::Size(bar_width, kHpBarHeight));
  if (bar != nullptr) {
    bar->SetValue(unit.hp(), unit.max_hp(), unit.block());
    panel->addChild(bar);
  }
  cocos2d::Label* status_label =
      AddLabel(panel, status, status_font_size, status_color,
               cocos2d::Vec2(0.0f, kPanelStatusY - kPanelBarY));
  if (status_label != nullptr) {
    status_label->setLineBreakWithoutSpace(true);
    status_label->setMaxLineWidth(zone_width);
  }
  if (parent != nullptr) {
    parent->addChild(panel);
  }
  return panel;
}

void BuildEnemyRow(cocos2d::Node* layer, const combat::Battle& battle,
                   std::optional<combat::TargetSide> selected_side,
                   const std::function<void(int)>& on_enemy_clicked) {
  if (layer == nullptr) {
    return;
  }
  layer->removeAllChildren();
  const auto& enemies = battle.enemies();
  if (enemies.empty()) {
    return;
  }
  const float count = static_cast<float>(enemies.size());
  const float slot = std::min(kEnemySlotSpacing, kEnemyRegionWidth / count);
  const float scale = slot / kEnemySlotSpacing;
  for (std::size_t i = 0; i < enemies.size(); ++i) {
    const combat::Enemy& enemy = *enemies[i];
    const float x = kEnemyRegionCenterX +
                    (static_cast<float>(i) - (count - 1.0f) / 2.0f) * slot;
    TargetZone::Mode mode = TargetZone::Mode::kIdle;
    if (selected_side.has_value()) {
      mode = *selected_side == combat::TargetSide::kEnemy
                 ? TargetZone::Mode::kValidTarget
                 : TargetZone::Mode::kInvalidTarget;
    }
    std::string status = IntentText(enemy);
    const std::string marks = StatusText(enemy);
    if (!marks.empty()) {
      status += "\n" + marks;
    }
    auto* panel = CreateUnitPanel(
        nullptr, enemy, enemy.name(),
        battle.IsOver() ? std::string() : status, kEnemyBarWidth,
        kEnemyZoneWidth, 32.0f, 22.0f, WarningColor(), mode,
        [on_enemy_clicked, i]() {
          if (on_enemy_clicked) on_enemy_clicked(static_cast<int>(i));
        });
    if (panel == nullptr) {
      continue;
    }
    panel->setPosition(x, kPanelBarY);
    panel->setScale(scale);
    layer->addChild(panel);
  }
}

void AddHandNote(cocos2d::Node* layer, const combat::Card* picked,
                 float first_card_x) {
  if (layer == nullptr || picked == nullptr || picked->note().empty()) {
    return;
  }
  // The selected card's note goes to the left of the hand; a crowded hand
  // leaves no room there, so the note moves above the hand's left end.
  const float hand_left = first_card_x - kCardWidth / 2.0f;
  const bool beside = hand_left - kNoteX - kNoteGap >= kNoteMinWidth;
  const float width =
      beside ? std::min(kNoteMaxWidth, hand_left - kNoteX - kNoteGap)
             : kNoteMaxWidth;
  auto* note = AddLeftLabel(
      layer, picked->name() + "\n" + picked->note(), kSmallFontSize,
      TextColor(), cocos2d::Vec2(kNoteX, beside ? kHandY : kHandY + kNoteRaise));
  if (note != nullptr) {
    note->setMaxLineWidth(width);
    note->setAlignment(cocos2d::TextHAlignment::LEFT);
  }
}

cocos2d::Label* AddBattleLogLabel(cocos2d::Node* parent) {
  if (parent == nullptr) return nullptr;
  cocos2d::Label* label = AddLabel(parent, "", kSmallFontSize,
                                   MutedTextColor(), cocos2d::Vec2(30.0f, 700.0f));
  if (label != nullptr) {
    label->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
    label->setLineBreakWithoutSpace(true);
    label->setMaxLineWidth(620.0f);
  }
  return label;
}

cocos2d::Label* AddBattleMessageLabel(cocos2d::Node* parent) {
  return AddLabel(parent, "", kBodyFontSize, TextColor(),
                  cocos2d::Vec2(kDesignWidth / 2.0f, 300.0f));
}

cocos2d::Label* AddBattlePileLabel(cocos2d::Node* parent) {
  return AddLabel(parent, "", kBodyFontSize, MutedTextColor(),
                  cocos2d::Vec2(kDesignWidth / 2.0f, 260.0f));
}

MenuButton* AddEndTurnButton(cocos2d::Node* parent,
                             std::function<void()> on_click) {
  auto* button = MenuButton::Create("结束回合", cocos2d::Size(200.0f, 56.0f),
                                    std::move(on_click));
  if (button == nullptr) return nullptr;
  button->setPosition(1150.0f, 50.0f);
  if (parent != nullptr) parent->addChild(button);
  return button;
}

MenuButton* AddMapButton(cocos2d::Node* parent, std::function<void()> on_click) {
  return AddSizedButton(parent, "地图 MAP", cocos2d::Size(180.0f, 44.0f),
                        cocos2d::Vec2(1170.0f, 625.0f), std::move(on_click),
                        22.0f);
}

std::string PileText(const combat::Deck& deck) {
  return "抽牌堆 " + std::to_string(deck.draw_pile_size()) +
         "    弃牌堆 " + std::to_string(deck.discard_pile_size()) +
         "    消耗堆 " + std::to_string(deck.exhaust_pile_size());
}

void SetBattleMessage(cocos2d::Label* label, const std::string& text,
                      bool warning) {
  if (label == nullptr) return;
  label->setTextColor(warning ? WarningColor() : TextColor());
  label->setString(text);
}

}  // namespace sts::ui
