// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/enemy_gallery_scene.h"

#include <new>
#include <string>

#include "cocos2d.h"
#include "sandbox/enemy_catalog.h"
#include "scenes/scene_manager.h"
#include "ui/hp_bar.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kListX = 300.0f;
constexpr float kListFirstY = 540.0f;
constexpr float kListStepY = 58.0f;
constexpr float kDetailX = 880.0f;

}  // namespace

EnemyGalleryScene* EnemyGalleryScene::Create() {
  auto* scene = new (std::nothrow) EnemyGalleryScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool EnemyGalleryScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "敌人图册");
  ui::AddLeftLabel(this, "点击左侧的敌人，查看基本信息", ui::kSmallFontSize,
                   ui::MutedTextColor(), cocos2d::Vec2(120.0f, 610.0f));
  ui::AddSizedButton(this, "返回主菜单", cocos2d::Size(240.0f, 56.0f),
                     cocos2d::Vec2(ui::kDesignWidth / 2.0f, 60.0f),
                     []() { GoTo(SceneId::kMainMenu); }, 26.0f);
  Rebuild();
  return true;
}

void EnemyGalleryScene::Rebuild() {
  if (content_ != nullptr) {
    content_->removeFromParent();
  }
  content_ = cocos2d::Node::create();
  addChild(content_);

  const auto& entries = sandbox::EnemyCatalog::Default().entries();
  if (selected_ >= entries.size()) {
    selected_ = 0;
  }
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const std::string name = entries[i].spec.name;
    ui::AddSizedButton(content_, i == selected_ ? "【" + name + "】" : name,
                       cocos2d::Size(300.0f, 50.0f),
                       cocos2d::Vec2(kListX, kListFirstY - kListStepY * i),
                       [this, i]() {
                         selected_ = i;
                         RequestRebuild();
                       },
                       28.0f);
  }
  if (entries.empty()) {
    return;
  }

  const combat::EnemySpec& spec = entries[selected_].spec;
  ui::AddLabel(content_, spec.name, 38.0f, ui::TitleColor(),
               cocos2d::Vec2(kDetailX, 548.0f));
  ui::AddLabel(content_, combat::TagLine(spec), 22.0f,
               ui::MutedTextColor(), cocos2d::Vec2(kDetailX, 496.0f));
  auto* bar = ui::HpBar::Create(cocos2d::Size(400.0f, 26.0f));
  if (bar != nullptr) {
    bar->SetValue(spec.max_hp, spec.max_hp, 0);
    bar->setPosition(kDetailX, 450.0f);
    content_->addChild(bar);
  }
  ui::AddLabel(content_, "生命值上限：" + std::to_string(spec.max_hp),
               ui::kBodyFontSize, ui::TextColor(),
               cocos2d::Vec2(kDetailX, 400.0f));
  ui::AddLabel(content_, "行动模式", 28.0f, ui::TitleColor(),
               cocos2d::Vec2(kDetailX, 348.0f));
  constexpr float kPatternTop = 314.0f;
  constexpr float kPatternHeight = kPatternTop - 104.0f;
  auto* pattern = ui::AddLabel(content_, sandbox::DescribeAction(spec),
                               24.0f, ui::TextColor(),
                               cocos2d::Vec2(kDetailX, kPatternTop));
  if (pattern != nullptr) {
    pattern->setAnchorPoint(cocos2d::Vec2(0.5f, 1.0f));
    pattern->setMaxLineWidth(620.0f);
    pattern->setAlignment(cocos2d::TextHAlignment::CENTER);
    // Reflow before scaling so longer descriptions retain crisp glyphs.
    for (float size = 22.0f;
         size >= 18.0f && pattern->getContentSize().height > kPatternHeight;
         size -= 2.0f) {
      pattern->setTTFConfig(cocos2d::TTFConfig(ui::kFontPath, size));
    }
    const float height = pattern->getContentSize().height;
    if (height > kPatternHeight) {
      pattern->setScale(kPatternHeight / height);
    }
  }
}

}  // namespace sts::scenes
