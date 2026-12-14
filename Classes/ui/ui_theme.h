// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_UI_THEME_H_
#define STS_UI_UI_THEME_H_

#include "cocos2d.h"

namespace sts::ui {

inline constexpr char kWindowTitle[] = "Spire Echoes";
inline constexpr char kFontPath[] = "fonts/NotoSansSC-Regular.otf";

inline constexpr int kDesignWidth = 1280;
inline constexpr int kDesignHeight = 720;

// Colors are functions because cocos2d::Color4B has no constexpr constructor
// and static-storage objects must not be dynamically initialized.

inline constexpr float kTitleFontSize = 84.0f;
inline constexpr float kHeadingFontSize = 52.0f;
inline constexpr float kBodyFontSize = 26.0f;
inline constexpr float kButtonFontSize = 30.0f;

inline constexpr float kButtonWidth = 360.0f;
inline constexpr float kButtonHeight = 64.0f;

inline cocos2d::Color4B BackgroundColor() {
  return cocos2d::Color4B(18, 20, 30, 255);
}
inline cocos2d::Color4B ButtonColor() {
  return cocos2d::Color4B(48, 54, 82, 255);
}
inline cocos2d::Color4B ButtonDisabledColor() {
  return cocos2d::Color4B(34, 36, 48, 255);
}
inline cocos2d::Color4B ButtonHoverColor() {
  return cocos2d::Color4B(78, 88, 134, 255);
}
inline cocos2d::Color4B ButtonPressedColor() {
  return cocos2d::Color4B(32, 36, 58, 255);
}
inline cocos2d::Color4B ButtonBorderColor() {
  return cocos2d::Color4B(190, 160, 90, 255);
}
inline cocos2d::Color4B TitleColor() {
  return cocos2d::Color4B(235, 200, 110, 255);
}
inline cocos2d::Color4B TextColor() {
  return cocos2d::Color4B(225, 228, 240, 255);
}
inline cocos2d::Color4B MutedTextColor() {
  return cocos2d::Color4B(140, 146, 170, 255);
}

// Battle screen.
inline constexpr float kHpBarWidth = 320.0f;
inline constexpr float kHpBarHeight = 22.0f;
inline constexpr float kCardWidth = 118.0f;
inline constexpr float kCardHeight = 168.0f;
inline constexpr float kCardSpacing = 124.0f;
inline constexpr float kSmallFontSize = 20.0f;

inline cocos2d::Color4B HpGoodColor() {
  return cocos2d::Color4B(70, 170, 90, 255);
}
inline cocos2d::Color4B HpWarnColor() {
  return cocos2d::Color4B(220, 150, 50, 255);
}
inline cocos2d::Color4B HpDangerColor() {
  return cocos2d::Color4B(200, 60, 60, 255);
}
inline cocos2d::Color4B BlockOverlayColor() {
  return cocos2d::Color4B(150, 154, 166, 215);
}
inline cocos2d::Color4B EnergyColor() {
  return cocos2d::Color4B(250, 215, 90, 255);
}
inline cocos2d::Color4B ActiveCardColor() {
  return cocos2d::Color4B(96, 44, 48, 255);
}
inline cocos2d::Color4B PassiveCardColor() {
  return cocos2d::Color4B(40, 66, 98, 255);
}
inline cocos2d::Color4B SkillCardColor() {
  return cocos2d::Color4B(40, 94, 58, 255);
}
inline cocos2d::Color4B ConsumableCardColor() {
  return cocos2d::Color4B(84, 86, 92, 255);
}
inline cocos2d::Color4B WarningColor() {
  return cocos2d::Color4B(240, 110, 100, 255);
}

}  // namespace sts::ui

#endif  // STS_UI_UI_THEME_H_
