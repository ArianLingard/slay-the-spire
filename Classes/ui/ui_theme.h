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

}  // namespace sts::ui

#endif  // STS_UI_UI_THEME_H_
