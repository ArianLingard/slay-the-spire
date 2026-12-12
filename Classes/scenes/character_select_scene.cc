// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/character_select_scene.h"

#include <new>
#include <string>

#include "cocos2d.h"
#include "run/hero_roster.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kSlotWidth = 200.0f;
constexpr float kSlotHeight = 260.0f;
constexpr float kSlotGap = 50.0f;
constexpr float kSlotY = 380.0f;

}  // namespace

CharacterSelectScene* CharacterSelectScene::Create() {
  auto* scene = new (std::nothrow) CharacterSelectScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool CharacterSelectScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "选择英雄");
  ui::AddLabel(this, "点击一个英雄，然后选择地图", ui::kBodyFontSize,
               ui::MutedTextColor(), cocos2d::Vec2(ui::kDesignWidth / 2.0f,
                                                   600.0f));

  const float row_width = run::kHeroSlotCount * kSlotWidth +
                          (run::kHeroSlotCount - 1) * kSlotGap;
  const float first_x =
      (ui::kDesignWidth - row_width) / 2.0f + kSlotWidth / 2.0f;
  for (int slot = 0; slot < run::kHeroSlotCount; ++slot) {
    const run::HeroTemplate hero = run::HeroForSlot(slot);
    const float x = first_x + (kSlotWidth + kSlotGap) * slot;
    ui::AddLabel(this, "栏位 " + std::to_string(slot + 1), ui::kSmallFontSize,
                 ui::MutedTextColor(), cocos2d::Vec2(x, kSlotY + 160.0f));
    ui::AddSizedButton(this, hero.name,
                       cocos2d::Size(kSlotWidth, kSlotHeight),
                       cocos2d::Vec2(x, kSlotY),
                       [slot]() {
                         SetSelectedHeroSlot(slot);
                         GoTo(SceneId::kMapSelect);
                       },
                       40.0f);
    ui::AddLabel(this,
                 "生命 " + std::to_string(hero.max_hp) + "  能量 " +
                     std::to_string(hero.base_energy),
                 ui::kSmallFontSize, ui::TextColor(),
                 cocos2d::Vec2(x, kSlotY - 160.0f));
  }
  ui::AddSizedButton(this, "返回主菜单", cocos2d::Size(240.0f, 56.0f),
                     cocos2d::Vec2(ui::kDesignWidth / 2.0f, 80.0f),
                     []() { GoTo(SceneId::kMainMenu); }, 26.0f);
  return true;
}

}  // namespace sts::scenes
