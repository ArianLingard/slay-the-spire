// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/sandbox_scene.h"

#include <algorithm>
#include <new>
#include <string>

#include "cocos2d.h"
#include "sandbox/map_library.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr std::size_t kRowsPerPage = 5;
constexpr float kFirstRowY = 540.0f;
constexpr float kRowStepY = 78.0f;

}  // namespace

SandboxScene* SandboxScene::Create() {
  auto* scene = new (std::nothrow) SandboxScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool SandboxScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "地图沙盒");
  ui::AddLeftLabel(this, "点击地图名称查看和编辑；地图会自动保存",
                   ui::kSmallFontSize, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, 610.0f));
  ui::AddSizedButton(this, "新增地图", cocos2d::Size(240.0f, 56.0f),
                     cocos2d::Vec2(400.0f, 60.0f),
                     [this]() {
                       const std::size_t count = Maps().maps().size();
                       Maps().AddMap("新地图 " + std::to_string(count + 1));
                       SaveMaps();
                       pending_delete_id_ = -1;
                       page_ = Maps().maps().size() / kRowsPerPage;
                       RequestRebuild();
                     },
                     26.0f);
  ui::AddSizedButton(this, "返回主菜单", cocos2d::Size(240.0f, 56.0f),
                     cocos2d::Vec2(880.0f, 60.0f),
                     []() { GoTo(SceneId::kMainMenu); }, 26.0f);
  Rebuild();
  return true;
}

void SandboxScene::Rebuild() {
  if (content_ != nullptr) {
    content_->removeFromParent();
  }
  content_ = cocos2d::Node::create();
  addChild(content_);

  const auto& maps = Maps().maps();
  const std::size_t pages =
      std::max<std::size_t>(1, (maps.size() + kRowsPerPage - 1) / kRowsPerPage);
  page_ = std::min(page_, pages - 1);

  if (maps.empty()) {
    ui::AddLabel(content_, "还没有地图，点「新增地图」创建一个",
                 ui::kBodyFontSize, ui::MutedTextColor(),
                 cocos2d::Vec2(ui::kDesignWidth / 2.0f, 400.0f));
  }
  for (std::size_t row = 0; row < kRowsPerPage; ++row) {
    const std::size_t index = page_ * kRowsPerPage + row;
    if (index >= maps.size()) {
      break;
    }
    const sandbox::MapDef& map = maps[index];
    const int id = map.id();
    const float y = kFirstRowY - kRowStepY * static_cast<float>(row);
    ui::AddSizedButton(
        content_,
        ui::Shorten(map.name(), 12) + "（" +
            std::to_string(map.nodes().size()) + " 个关卡）",
        cocos2d::Size(560.0f, 60.0f), cocos2d::Vec2(420.0f, y),
        [id]() {
          Editing().map_id = id;
          Editing().node_id = -1;
          GoTo(SceneId::kMapEditor);
        },
        26.0f);
    const bool confirming = pending_delete_id_ == id;
    ui::AddSizedButton(
        content_, confirming ? "确认删除？" : "删除",
        cocos2d::Size(200.0f, 60.0f), cocos2d::Vec2(860.0f, y),
        [this, id]() {
          if (pending_delete_id_ == id) {
            Maps().RemoveMap(id);
            SaveMaps();
            pending_delete_id_ = -1;
          } else {
            pending_delete_id_ = id;
          }
          RequestRebuild();
        },
        26.0f);
  }

  if (pages > 1) {
    const float y = 150.0f;
    ui::AddSizedButton(content_, "上一页", cocos2d::Size(180.0f, 48.0f),
                       cocos2d::Vec2(400.0f, y),
                       [this]() {
                         if (page_ > 0) {
                           --page_;
                           RequestRebuild();
                         }
                       },
                       24.0f);
    ui::AddSizedButton(content_, "下一页", cocos2d::Size(180.0f, 48.0f),
                       cocos2d::Vec2(880.0f, y),
                       [this, pages]() {
                         if (page_ + 1 < pages) {
                           ++page_;
                           RequestRebuild();
                         }
                       },
                       24.0f);
    ui::AddLabel(content_,
                 "第 " + std::to_string(page_ + 1) + "/" +
                     std::to_string(pages) + " 页",
                 ui::kBodyFontSize, ui::MutedTextColor(),
                 cocos2d::Vec2(640.0f, y));
  }
}

}  // namespace sts::scenes
