// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_BATTLE_LAYOUT_H_
#define STS_UI_BATTLE_LAYOUT_H_

#include <functional>
#include <optional>
#include <string>

#include "cocos2d.h"
#include "combat/battle.h"
#include "combat/card.h"
#include "combat/combatant.h"
#include "ui/menu_button.h"
#include "ui/menu_button.h"
#include "ui/target_zone.h"

namespace sts::ui {

// 单机 GameScene 与联机 MultiplayerScene 共用的战斗界面布局与绘制：
// 两侧面板位置、意图/状态文字、敌人点击区和手牌说明的位置只写一份。

inline constexpr float kHeroPanelX = 210.0f;
inline constexpr float kHeroZoneWidth = 330.0f;
inline constexpr float kHeroBarWidth = 280.0f;
inline constexpr float kEnemyRegionCenterX = 830.0f;
inline constexpr float kEnemyRegionWidth = 860.0f;
inline constexpr float kEnemySlotSpacing = 280.0f;
inline constexpr float kEnemyZoneWidth = 266.0f;
inline constexpr float kEnemyBarWidth = 230.0f;
// 相对面板血条中心的纵坐标。
inline constexpr float kPanelNameY = 450.0f;
inline constexpr float kPanelBarY = 408.0f;
inline constexpr float kPanelStatusY = 364.0f;
inline constexpr float kZoneHeight = 150.0f;
inline constexpr float kHandY = 130.0f;
inline constexpr float kSelectedCardLift = 26.0f;
inline constexpr float kNoteX = 24.0f;
inline constexpr float kNoteGap = 12.0f;
inline constexpr float kNoteMinWidth = 150.0f;
inline constexpr float kNoteMaxWidth = 280.0f;
inline constexpr float kNoteRaise = 150.0f;

// "意图：攻击 6" / "意图：防御 5"；敌人被冰冻或被猎网击落导致意图取消时
// 显示 "意图：已取消（冰冻）" / "意图：已取消（被击落）"。
std::string IntentText(const combat::Enemy& enemy);

// "力量 2    易伤 2    中毒 3" 之类的状态文字；没有状态时为空。
std::string StatusText(const combat::Combatant& unit);

// 以血条中心为原点创建一个战斗单位面板：点击区、名字、血条、状态文字。
// 返回的节点由 `parent` 接管，失败时为 nullptr。`on_click` 不能为空。
cocos2d::Node* CreateUnitPanel(cocos2d::Node* parent,
                               const combat::Combatant& unit,
                               const std::string& display_name,
                               const std::string& status, float bar_width,
                               float zone_width, float name_font_size,
                               float status_font_size,
                               const cocos2d::Color4B& status_color,
                               TargetZone::Mode zone_mode,
                               std::function<void()> on_click);

// 重建敌人一行（每个存活敌人一个面板，按数量居中缩放）。
// `selected_side` 有值时高亮合法/非法目标；点击面板回调敌人序号。
void BuildEnemyRow(cocos2d::Node* layer, const combat::Battle& battle,
                   std::optional<combat::TargetSide> selected_side,
                   const std::function<void(int)>& on_enemy_clicked);

// 在手牌正左侧画出选中牌的说明（地方不够时移到手牌左上方）。
// `first_card_x` 是手牌第一张牌的中心横坐标。
void AddHandNote(cocos2d::Node* layer, const combat::Card* picked,
                 float first_card_x);

// 战斗界面的固定部件（左上日志、中央提示、牌堆、右下结束按钮、右上地图按钮），
// 单机 GameScene 与联机 MultiplayerScene 共用同一套位置、字号和颜色。
cocos2d::Label* AddBattleLogLabel(cocos2d::Node* parent);
cocos2d::Label* AddBattleMessageLabel(cocos2d::Node* parent);
cocos2d::Label* AddBattlePileLabel(cocos2d::Node* parent);
MenuButton* AddEndTurnButton(cocos2d::Node* parent,
                             std::function<void()> on_click);
MenuButton* AddMapButton(cocos2d::Node* parent, std::function<void()> on_click);
// "抽牌堆 3    弃牌堆 2    消耗堆 0"。
std::string PileText(const combat::Deck& deck);
// 按 warning 切换提示文字的颜色。
void SetBattleMessage(cocos2d::Label* label, const std::string& text,
                      bool warning);

}  // namespace sts::ui

#endif  // STS_UI_BATTLE_LAYOUT_H_
