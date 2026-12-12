// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/map_editor_scene.h"

#include <new>
#include <string>

#include "cocos2d.h"
#include "scenes/map_layout.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/scene_widgets.h"
#include "ui/text_input.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kNodeWidth = 170.0f;
constexpr float kNodeHeight = 50.0f;
constexpr float kToolbarY = 58.0f;
constexpr float kStatusY = 118.0f;
constexpr float kProblemY = 148.0f;

std::string Quote(const sandbox::NodeDef* node) {
  return node == nullptr ? "?" : "「" + ui::Shorten(node->title, 8) + "」";
}

}  // namespace

MapEditorScene* MapEditorScene::Create() {
  auto* scene = new (std::nothrow) MapEditorScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

sandbox::MapDef* MapEditorScene::map() { return Maps().FindMutable(map_id_); }

bool MapEditorScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  map_id_ = Editing().map_id;
  sandbox::MapDef* current = map();
  if (current == nullptr) {
    return false;
  }
  status_ = "点击一个关卡来选择它";

  ui::AddBackground(this);
  ui::AddLeftLabel(this, "地图名称", 26.0f, ui::TitleColor(),
                   cocos2d::Vec2(60.0f, 670.0f));
  auto* name_input = ui::TextInput::Create(
      cocos2d::Size(520.0f, 48.0f), current->name(), "地图名称", 16, false,
      [this](const std::string& value) {
        sandbox::MapDef* edited = map();
        if (edited != nullptr) {
          edited->set_name(value.empty() ? "未命名地图" : value);
          SaveMaps();
        }
      });
  if (name_input != nullptr) {
    name_input->setPosition(450.0f, 670.0f);
    addChild(name_input, 2);
  }
  ui::AddSizedButton(this, "返回沙盒", cocos2d::Size(200.0f, 48.0f),
                     cocos2d::Vec2(1150.0f, 670.0f),
                     []() { GoTo(SceneId::kSandbox); }, 24.0f);
  Rebuild();
  return true;
}

void MapEditorScene::SetStatus(const std::string& text, bool warning) {
  status_ = text;
  status_is_warning_ = warning;
}

void MapEditorScene::Rebuild() {
  if (content_ != nullptr) {
    content_->removeFromParent();
  }
  content_ = cocos2d::Node::create();
  addChild(content_);

  sandbox::MapDef* current = map();
  if (current == nullptr) {
    GoTo(SceneId::kSandbox);
    return;
  }
  if (current->Find(selected_) == nullptr) {
    selected_ = -1;
    mode_ = Mode::kSelect;
  }

  const std::vector<NodePlacement> placements = LayoutMap(
      *current, cocos2d::Rect(80.0f, 190.0f, 1120.0f, 400.0f), 260.0f, 100.0f);
  auto find_center = [&placements](int id) {
    for (const NodePlacement& placement : placements) {
      if (placement.id == id) {
        return placement.center;
      }
    }
    return cocos2d::Vec2::ZERO;
  };

  // Connections first, so the nodes are drawn on top of them.
  auto* lines = cocos2d::DrawNode::create();
  content_->addChild(lines);
  const cocos2d::Color4F line_color(0.74f, 0.63f, 0.35f, 1.0f);
  for (const sandbox::NodeDef& node : current->nodes()) {
    for (int next_id : node.next) {
      const cocos2d::Vec2 from =
          find_center(node.id) + cocos2d::Vec2(kNodeWidth / 2.0f, 0.0f);
      const cocos2d::Vec2 to =
          find_center(next_id) - cocos2d::Vec2(kNodeWidth / 2.0f, 0.0f);
      lines->drawLine(from, to, line_color);
      lines->drawSolidCircle(to, 5.0f, 0.0f, 12, line_color);
    }
  }

  for (const NodePlacement& placement : placements) {
    const sandbox::NodeDef* node = current->Find(placement.id);
    if (node == nullptr) {
      continue;
    }
    const int id = node->id;
    if (id == selected_) {
      const cocos2d::Vec2 half(kNodeWidth / 2.0f + 5.0f,
                               kNodeHeight / 2.0f + 5.0f);
      lines->drawRect(placement.center - half, placement.center + half,
                      cocos2d::Color4F(ui::TitleColor()));
    }
    ui::AddSizedButton(content_, ui::Shorten(node->title, 7),
                       cocos2d::Size(kNodeWidth, kNodeHeight),
                       placement.center, [this, id]() { OnNodeClicked(id); },
                       22.0f);
    std::string caption = sandbox::LevelTypeName(node->type);
    if (current->ParentOf(id) == -1) {
      caption += "·起点";
    }
    ui::AddLabel(content_, caption, 16.0f, ui::MutedTextColor(),
                 placement.center - cocos2d::Vec2(0.0f, 38.0f));
  }
  if (current->nodes().empty()) {
    ui::AddLabel(content_, "这张地图还没有关卡，点「新增节点」", 
                 ui::kBodyFontSize, ui::MutedTextColor(),
                 cocos2d::Vec2(ui::kDesignWidth / 2.0f, 390.0f));
  }

  // Status and playability.
  ui::AddLabel(content_, status_, 24.0f,
               status_is_warning_ ? ui::WarningColor() : ui::TextColor(),
               cocos2d::Vec2(ui::kDesignWidth / 2.0f, kStatusY));
  const std::string problem = current->PlayProblem();
  ui::AddLabel(content_, problem.empty() ? "这张地图可以游玩"
                                         : "暂不可游玩：" + problem,
               20.0f, problem.empty() ? ui::HpGoodColor() : ui::WarningColor(),
               cocos2d::Vec2(ui::kDesignWidth / 2.0f, kProblemY));

  // Toolbar.
  const cocos2d::Size size(200.0f, 48.0f);
  ui::AddSizedButton(content_, "新增节点", size,
                     cocos2d::Vec2(180.0f, kToolbarY),
                     [this]() { OnAddNode(); }, 24.0f);
  ui::AddSizedButton(content_, "删除节点", size,
                     cocos2d::Vec2(410.0f, kToolbarY),
                     [this]() { OnRemoveNode(); }, 24.0f);
  ui::AddSizedButton(content_, "查看节点", size,
                     cocos2d::Vec2(640.0f, kToolbarY),
                     [this]() { OnViewNode(); }, 24.0f);
  ui::AddSizedButton(
      content_, mode_ == Mode::kConnectTo ? "取消连接" : "新增连接", size,
      cocos2d::Vec2(870.0f, kToolbarY),
      [this]() { OnToggleMode(Mode::kConnectTo); }, 24.0f);
  ui::AddSizedButton(
      content_, mode_ == Mode::kDisconnectFrom ? "取消删除" : "删除连接", size,
      cocos2d::Vec2(1100.0f, kToolbarY),
      [this]() { OnToggleMode(Mode::kDisconnectFrom); }, 24.0f);
}

void MapEditorScene::OnNodeClicked(int id) {
  sandbox::MapDef* current = map();
  if (current == nullptr) {
    return;
  }
  const sandbox::NodeDef* clicked = current->Find(id);
  const sandbox::NodeDef* source = current->Find(selected_);

  if (mode_ == Mode::kConnectTo && source != nullptr) {
    switch (current->AddEdge(selected_, id)) {
      case sandbox::EdgeResult::kOk:
        SetStatus("已连接 " + Quote(source) + " → " + Quote(clicked), false);
        SaveMaps();
        break;
      case sandbox::EdgeResult::kMissingNode:
        SetStatus("关卡不存在", true);
        break;
      case sandbox::EdgeResult::kSameNode:
        SetStatus("不能连接到自己", true);
        break;
      case sandbox::EdgeResult::kDuplicate:
        SetStatus("这条连接已经存在", true);
        break;
      case sandbox::EdgeResult::kSecondParent:
        SetStatus(Quote(clicked) + "已经有前驱了：树形结构里每个关卡只有一个前驱",
                  true);
        break;
      case sandbox::EdgeResult::kWouldCycle:
        SetStatus("会形成环，没有连接", true);
        break;
    }
    mode_ = Mode::kSelect;
  } else if (mode_ == Mode::kDisconnectFrom && source != nullptr) {
    if (current->RemoveEdge(selected_, id)) {
      SetStatus("已断开 " + Quote(source) + " → " + Quote(clicked), false);
      SaveMaps();
    } else {
      SetStatus(Quote(source) + "没有连到" + Quote(clicked), true);
    }
    mode_ = Mode::kSelect;
  } else {
    selected_ = id;
    SetStatus("已选择 " + Quote(clicked), false);
  }
  RequestRebuild();
}

void MapEditorScene::OnAddNode() {
  sandbox::MapDef* current = map();
  if (current == nullptr) {
    return;
  }
  selected_ = current->AddNode("新关卡");
  mode_ = Mode::kSelect;
  SetStatus("已新增节点，现在是选中状态；用「查看节点」设置它", false);
  SaveMaps();
  RequestRebuild();
}

void MapEditorScene::OnRemoveNode() {
  sandbox::MapDef* current = map();
  if (current == nullptr) {
    return;
  }
  const sandbox::NodeDef* node = current->Find(selected_);
  if (node == nullptr) {
    SetStatus("请先选择要删除的关卡", true);
  } else {
    const std::string name = Quote(node);
    current->RemoveNode(selected_);
    selected_ = -1;
    SetStatus("已删除 " + name + " 和它的连接", false);
    SaveMaps();
  }
  mode_ = Mode::kSelect;
  RequestRebuild();
}

void MapEditorScene::OnViewNode() {
  sandbox::MapDef* current = map();
  if (current == nullptr || current->Find(selected_) == nullptr) {
    SetStatus("请先选择要查看的关卡", true);
    RequestRebuild();
    return;
  }
  Editing().map_id = map_id_;
  Editing().node_id = selected_;
  GoTo(SceneId::kNodeEditor);
}

void MapEditorScene::OnToggleMode(Mode mode) {
  if (mode_ == mode) {
    mode_ = Mode::kSelect;
    SetStatus("已取消", false);
  } else if (map() == nullptr || map()->Find(selected_) == nullptr) {
    SetStatus("请先选择起始的关卡", true);
  } else if (mode == Mode::kConnectTo) {
    mode_ = mode;
    SetStatus("请点击要连接到的目标关卡", false);
  } else {
    mode_ = mode;
    SetStatus("请点击要断开的下一个关卡", false);
  }
  RequestRebuild();
}

}  // namespace sts::scenes
