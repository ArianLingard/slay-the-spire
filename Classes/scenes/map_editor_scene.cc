// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/map_editor_scene.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "scenes/map_layout.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/map_viewport.h"
#include "ui/scene_widgets.h"
#include "ui/text_input.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr float kNodeWidth = 170.0f;
constexpr float kNodeHeight = 50.0f;
constexpr float kStatusY = 121.0f;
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
  auto* keys = cocos2d::EventListenerKeyboard::create();
  keys->onKeyPressed = [this, name_input](cocos2d::EventKeyboard::KeyCode key,
                                         cocos2d::Event*) {
    using Key = cocos2d::EventKeyboard::KeyCode;
    if ((key != Key::KEY_DELETE && key != Key::KEY_KP_DELETE) ||
        (name_input && name_input->editing()) || edge_pressed_ ||
        drag_from_ >= 0 || palette_index_ >= 0) return;
    if (selected_ >= 0) {
      OnRemoveNode(selected_);
    } else if (selected_edge_.first >= 0) {
      Disconnect(selected_edge_.first, selected_edge_.second);
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(keys, this);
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
  edge_pressed_ = false;
  palette_index_ = -1;
  drag_from_ = -1;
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
  }
  // The map is laid out at its natural size inside a viewport that the
  // player can zoom and pan.
  const cocos2d::Size node_size(kNodeWidth, kNodeHeight);
  MapLayout layout = LayoutMap(*current, node_size, 80.0f, 50.0f);
  const float pitch = kNodeWidth + 80.0f;
  if (current->LayerCount() < sandbox::kMaxLayers) {
    layout.size.width += pitch;
    layout.columns.push_back({current->LayerCount() + 1,
                              layout.size.width - kNodeWidth / 2});
  }
  // Keep room for an additional row and a new layer even on an empty map.
  layout.size.height = std::max(440.0f, layout.size.height + 100.0f);
  layout.header_y = layout.size.height - 20;
  layout.start_center.y = (layout.size.height - 40) / 2;
  view_state_.show_hint = false;
  auto* viewport = ui::MapViewport::Create(
      cocos2d::Rect(225.0f, 175.0f, 1015.0f, 455.0f), layout.size,
      &view_state_);
  if (viewport == nullptr) {
    return;
  }
  content_->addChild(viewport);
  cocos2d::Node* canvas = viewport->content();

  auto find_center = [&layout](int id) {
    for (const NodePlacement& placement : layout.placements) {
      if (placement.id == id) {
        return placement.center;
      }
    }
    return cocos2d::Vec2::ZERO;
  };

  // Connections first, so the nodes are drawn on top of them.
  auto* lines = cocos2d::DrawNode::create();
  canvas->addChild(lines);
  const cocos2d::Color4F line_color(0.74f, 0.63f, 0.35f, 1.0f);
  const cocos2d::Vec2 half_width(kNodeWidth / 2.0f, 0.0f);
  using Point = cocos2d::Vec2;
  struct Edge {
    std::pair<int, int> ids;
    Point a, b;
  };
  std::vector<Edge> edges;
  auto draw_edge = [&](int from, int to) {
    const Point a = (from < 0 ? layout.start_center : find_center(from)) + half_width;
    const Point b = find_center(to) - half_width;
    edges.push_back({{from, to}, a, b});
    const bool selected = edges.back().ids == selected_edge_;
    const auto color = selected ? cocos2d::Color4F(0.2f, 0.85f, 1, 1) : line_color;
    lines->drawSegment(a, b, selected ? 3.5f : 1.4f, color);
    if (from >= 0) {
      // Inset handles separate branches which share the same endpoint.
      for (float t : {0.18f, 0.82f}) {
        lines->drawSolidCircle(a + (b - a) * t, selected ? 7 : 5, 0, 16, color);
      }
    }
  };
  for (int id : current->FirstLayer()) {
    draw_edge(-1, id);
  }
  for (const sandbox::NodeDef& node : current->nodes()) {
    for (int next_id : node.next) {
      draw_edge(node.id, next_id);
    }
  }

  // The start, then the levels.
  ui::AddSizedButton(canvas, "起点", node_size, layout.start_center,
                     [this]() { OnStartClicked(); }, 22.0f);
  ui::AddLabel(canvas, "入口", 16.0f, ui::MutedTextColor(),
               layout.start_center - cocos2d::Vec2(0.0f, 38.0f));
  for (const MapLayout::Column& column : layout.columns) {
    ui::AddLabel(canvas, (column.layer > current->LayerCount() ? "＋ 第 " : "第 ") + std::to_string(column.layer) + " 层", 20.0f,
                 ui::MutedTextColor(),
                 cocos2d::Vec2(column.x, layout.header_y));
  }
  for (const NodePlacement& placement : layout.placements) {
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
    ui::AddSizedButton(canvas, ui::Shorten(node->title, 7), node_size,
                       placement.center, [this, id]() { OnNodeClicked(id); },
                       22.0f);
    // Place the close control above the connection gesture layer (z = 2).
    auto* close = cocos2d::DrawNode::create();
    close->setPosition(placement.center + cocos2d::Vec2(kNodeWidth / 2 - 3,
                                                       kNodeHeight / 2 - 3));
    canvas->addChild(close, 3);
    close->drawSolidCircle(cocos2d::Vec2::ZERO, 12, 0, 32,
                           cocos2d::Color4F(0.74f, 0.17f, 0.18f, 1));
    close->drawSegment({-4, -4}, {4, 4}, 1.5f, cocos2d::Color4F::WHITE);
    close->drawSegment({-4, 4}, {4, -4}, 1.5f, cocos2d::Color4F::WHITE);
    auto inside = [close](cocos2d::Touch* t) {
      const auto p = t->getLocation();
      return !ui::MapViewport::IsClippedOut(close, p) &&
             close->convertToNodeSpace(p).lengthSquared() <= 14 * 14;
    };
    auto* remove = cocos2d::EventListenerTouchOneByOne::create();
    remove->setSwallowTouches(true);
    remove->onTouchBegan = [inside](cocos2d::Touch* t, cocos2d::Event*) {
      return inside(t);
    };
    remove->onTouchEnded = [this, id, inside](cocos2d::Touch* t, cocos2d::Event*) {
      if (inside(t)) {
        OnRemoveNode(id);
      }
    };
    _eventDispatcher->addEventListenerWithSceneGraphPriority(remove, close);

    ui::AddLabel(canvas, sandbox::LevelTypeName(node->type), 16.0f,
                 ui::MutedTextColor(),
                 placement.center - cocos2d::Vec2(0.0f, 38.0f));
  }

  // Capture node gestures above the buttons; empty space still pans the map.
  auto* preview = cocos2d::DrawNode::create();
  canvas->addChild(preview, 2);
  auto hit = [canvas, nodes = layout.placements](const cocos2d::Vec2& world)
      -> const NodePlacement* {
    if (ui::MapViewport::IsClippedOut(canvas, world)) {
      return nullptr;
    }
    const auto point = canvas->convertToNodeSpace(world);
    for (const auto& node : nodes) {
      if (cocos2d::Rect(node.center.x - kNodeWidth / 2,
                        node.center.y - kNodeHeight / 2, kNodeWidth,
                        kNodeHeight).containsPoint(point)) {
        return &node;
      }
    }
    return nullptr;
  };
  // Node gestures (z=2) and the close button (z=3) take precedence.
  auto* wire = cocos2d::DrawNode::create();
  canvas->addChild(wire, 1);
  struct WireHit {
    int index = -1;
    float position = 0;
  };
  auto nearest = [canvas, edges](Point world) {
    WireHit result;
    float best = 8.0f;
    for (int i = 0; i < static_cast<int>(edges.size()); ++i) {
      const auto a = canvas->convertToWorldSpace(edges[i].a);
      const auto ab = canvas->convertToWorldSpace(edges[i].b) - a;
      if (ab.lengthSquared() == 0) continue;
      const float t = std::clamp((world - a).dot(ab) / ab.lengthSquared(), 0.f, 1.f);
      const float distance = world.distance(a + ab * t);
      if (distance < best) {
        best = distance;
        result = {i, t};
      }
    }
    return result;
  };
  auto blank = [canvas, viewport, hit, nearest, layout](Point p) {
    const auto local = viewport->convertToNodeSpace(p);
    if (ui::MapViewport::IsClippedOut(canvas, p) ||
        (local.x > 815 && local.y > 410) || hit(p) || nearest(p).index >= 0) {
      return false;
    }
    const auto point = canvas->convertToNodeSpace(p);
    if (std::abs(point.y - layout.header_y) < 16) return false;
    auto on_node = [point](Point center) {
      const auto d = point - center;
      return std::abs(d.x) <= kNodeWidth / 2 + 10 && d.y >= -50 && d.y <= 35;
    };
    if (on_node(layout.start_center)) return false;
    for (const auto& node : layout.placements) {
      if (on_node(node.center)) return false;
    }
    return true;
  };
  auto* edge_touch = cocos2d::EventListenerTouchOneByOne::create();
  edge_touch->setSwallowTouches(true);
  edge_touch->onTouchBegan = [this, canvas, nearest, edges](cocos2d::Touch* t,
                                                           cocos2d::Event*) {
    const auto p = t->getLocation();
    if (ui::MapViewport::IsClippedOut(canvas, p) || edge_pressed_) return false;
    const auto h = nearest(p);
    if (h.index < 0 || edges[h.index].ids.first < 0) return false;
    pressed_index_ = h.index;
    pressed_position_ = h.position;
    edge_pressed_ = true;
    last_click_id_ = -1;
    return true;
  };
  auto handle_wire = [this, canvas, wire, edges, blank](cocos2d::Touch* t,
                                                                  bool release) {
    wire->clear();
    if (release) edge_pressed_ = false;
    const WireHit h{pressed_index_, pressed_position_};
    if (h.index < 0) return;
    const auto& edge = edges[h.index];
    if (edge.ids.first < 0) return;
    const auto p = t->getLocation();
    const bool moved = p.distance(t->getStartLocation()) > 7;
    const bool endpoint = h.position <= 0.32f || h.position >= 0.68f;
    const bool detach = moved && endpoint && blank(p);
    if (release) {
      if (detach) {
        Disconnect(edge.ids.first, edge.ids.second);
      } else if (!moved) {
        selected_ = -1;
        selected_edge_ = edge.ids;
        SetStatus("", false);
        RequestRebuild();
      }
      return;
    }
    if (moved && endpoint) {
      const auto fixed = h.position < 0.5f ? edge.b : edge.a;
      wire->drawSegment(fixed, canvas->convertToNodeSpace(p), 3,
                        detach ? cocos2d::Color4F::RED : cocos2d::Color4F(0.65f, 0.65f, 0.65f, 1));
    }
  };
  edge_touch->onTouchMoved = [handle_wire](cocos2d::Touch* t, cocos2d::Event*) {
    handle_wire(t, false);
  };
  edge_touch->onTouchEnded = [handle_wire](cocos2d::Touch* t, cocos2d::Event*) {
    handle_wire(t, true);
  };
  edge_touch->onTouchCancelled = [this, wire](cocos2d::Touch*, cocos2d::Event*) {
    edge_pressed_ = false;
    wire->clear();
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(edge_touch, wire);

  // Keep legacy auto-layout nodes in place when editing one row.
  auto pin_rows = [nodes = layout.placements](sandbox::MapDef* edited) {
    for (const auto& node : nodes) {
      if (auto* existing = edited->FindMutable(node.id)) {
        existing->layout_y = static_cast<int>(std::round(node.center.y));
      }
    }
  };
  viewport->SetOnFit([this, pin_rows, pitch]() {
    auto* current = map();
    if (!current) return;
    auto candidate = *current;
    pin_rows(&candidate);
    if (candidate.ReduceCrossings(static_cast<int>(pitch), static_cast<int>(kNodeWidth))) {
      *current = std::move(candidate);
      SaveMaps();
      RequestRebuild();
    }
  });
  auto* moving = ui::AddLabel(canvas, "", 20, ui::TextColor(), {0, 0});
  if (moving) moving->setLocalZOrder(4);
  auto move_row = [this, canvas, layout, pitch, preview, moving, pin_rows](
                      cocos2d::Touch* t, bool release) {
    const auto world = t->getLocation();
    const auto p = canvas->convertToNodeSpace(world);
    if (std::abs(p.x - drag_center_.x) >= pitch / 2 ||
        ui::MapViewport::IsClippedOut(canvas, world)) {
      return false;
    }
    const float dy = p.y - canvas->convertToNodeSpace(t->getStartLocation()).y;
    if (std::abs(world.y - t->getStartLocation().y) < 5) return false;
    auto* edited = map();
    auto* source = edited ? edited->FindMutable(drag_from_) : nullptr;
    if (!source) return false;
    const int y = static_cast<int>(std::round(drag_center_.y + dy));
    bool valid = y >= 50 && y <= layout.header_y - 70 && y <= 100000;
    const NodePlacement* swap = nullptr;
    for (const auto& node : layout.placements) {
      if (node.id == drag_from_ || node.center.x != drag_center_.x) continue;
      const float distance = std::abs(node.center.y - y);
      if (distance >= 95) continue;
      valid = false;
      // Snap on contact or just past the target, in either direction.
      const bool crossed = (node.center.y - drag_center_.y) *
                           (node.center.y - y) <= 0;
      if ((crossed || std::abs(p.y - node.center.y) <= kNodeHeight / 2) &&
          (!swap || distance < std::abs(swap->center.y - y))) {
        swap = &node;
      }
    }
    if (!release) {
      const auto center = swap ? swap->center : cocos2d::Vec2(drag_center_.x, y);
      const cocos2d::Vec2 half(kNodeWidth / 2, kNodeHeight / 2);
      auto color = cocos2d::Color4F(valid ? ui::HpGoodColor() : ui::WarningColor());
      if (swap) {
        color = cocos2d::Color4F(0.12f, 0.65f, 0.93f, 1.0f);
        preview->drawRect(drag_center_ - half, drag_center_ + half, color);
      }
      preview->drawRect(center - half, center + half, color);
      color.a = 0.75f;
      preview->drawSolidRect(center - half, center + half, color);
      if (moving) {
        moving->setString(swap ? "松开交换位置" : ui::Shorten(source->title, 7));
        moving->setPosition(center);
      }
      return true;
    }
    last_click_id_ = -1;
    if (swap) {
      pin_rows(edited);
      if (edited->SwapRows(drag_from_, swap->id)) {
        SelectNode(drag_from_);
        SaveMaps();
        SetStatus("已交换 " + Quote(source) + " 和 " +
                      Quote(edited->Find(swap->id)) + " 的位置", false);
      }
    } else if (valid) {
      pin_rows(edited);
      source->layout_y = y;
      SelectNode(drag_from_);
      SaveMaps();
      SetStatus("已调整 " + Quote(source) + " 的位置", false);
    } else {
      SetStatus("位置重叠或超出范围，已保留原位置", true);
    }
    RequestRebuild();
    return true;
  };
  auto* drag = cocos2d::EventListenerTouchOneByOne::create();
  drag->setSwallowTouches(true);
  drag->onTouchBegan = [this, hit](cocos2d::Touch* t, cocos2d::Event*) {
    const auto* node = hit(t->getLocation());
    if (!node || drag_from_ >= 0) {
      return false;
    }
    drag_from_ = node->id;
    drag_center_ = node->center;
    return true;
  };
  drag->onTouchMoved = [this, hit, canvas, preview, half_width, moving, move_row](
                           cocos2d::Touch* t, cocos2d::Event*) {
    preview->clear();
    if (moving) moving->setString("");
    if (move_row(t, false)) return;
    const auto* to = hit(t->getLocation());
    if (to && to->id == drag_from_) {
      return;
    }
    auto end = canvas->convertToNodeSpace(t->getLocation());
    cocos2d::Color4F color(ui::TitleColor());
    const bool reverse = end.x < drag_center_.x;
    const auto side = reverse ? -half_width : half_width;
    if (to && map()) {
      const auto* source = map()->Find(drag_from_);
      const auto* target = map()->Find(to->id);
      if (!source || !target) {
        return;
      }
      const auto& next = reverse ? target->next : source->next;
      const int id = reverse ? source->id : target->id;
      const bool exists = std::find(next.begin(), next.end(), id) != next.end();
      if (reverse && exists) {
        color = cocos2d::Color4F(1.0f, 0.55f, 0.12f, 1.0f);
      } else {
        color = cocos2d::Color4F(!reverse && !exists && target->layer == source->layer + 1
                                     ? ui::HpGoodColor() : ui::WarningColor());
      }
      end = to->center - side;
      const cocos2d::Vec2 half(kNodeWidth / 2, kNodeHeight / 2);
      preview->drawRect(to->center - half, to->center + half, color);
    }
    preview->drawSegment(drag_center_ + side, end, 2.0f, color);
  };
  drag->onTouchEnded = [this, hit, preview, moving, move_row](cocos2d::Touch* t, cocos2d::Event*) {
    preview->clear();
    if (moving) moving->setString("");
    if (move_row(t, true)) {
      drag_from_ = -1;
      return;
    }
    const int from = drag_from_;
    drag_from_ = -1;
    const auto* to = hit(t->getLocation());
    if (to && from >= 0) {
      if (from == to->id) {
        OnNodeClicked(from);
      } else {
        Connect(from, to->id);
      }
    }
  };
  drag->onTouchCancelled = [this, preview, moving](cocos2d::Touch*, cocos2d::Event*) {
    drag_from_ = -1;
    if (moving) moving->setString("");
    preview->clear();
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(drag, preview);

  // The palette owns the gesture until release, even outside its bounds.
  ui::AddLabel(content_, "拖入节点", 24, ui::TitleColor(), {126, 604});
  auto* tiles = cocos2d::DrawNode::create();
  content_->addChild(tiles);
  for (int i = 0; i < sandbox::kLevelTypeCount; ++i) {
    const cocos2d::Vec2 center(126, 547 - i * 62);
    const cocos2d::Vec2 half(82, 24);
    tiles->drawSolidRect(center - half, center + half,
                         cocos2d::Color4F(ui::ButtonColor()));
    tiles->drawRect(center - half, center + half, cocos2d::Color4F(ui::TitleColor()));
    ui::AddLabel(content_, sandbox::LevelTypeName(sandbox::LevelTypeAt(i)),
                 21, ui::TextColor(), center);
  }
  auto* ghost = cocos2d::DrawNode::create();
  content_->addChild(ghost, 10);
  auto* hint = ui::AddLabel(content_, "", 19, ui::TitleColor(), {710, 94});
  auto* palette = cocos2d::EventListenerTouchOneByOne::create();
  palette->setSwallowTouches(true);
  palette->onTouchBegan = [this](cocos2d::Touch* t, cocos2d::Event*) {
    const auto p = content_->convertToNodeSpace(t->getLocation());
    for (int i = 0; i < sandbox::kLevelTypeCount; ++i) {
      if (cocos2d::Rect(44, 523 - i * 62, 164, 48).containsPoint(p)) {
        palette_index_ = i;
        last_click_id_ = -1;
        return true;
      }
    }
    return false;
  };
  auto update = [this, viewport, canvas, layout, ghost, hint, pitch, pin_rows](cocos2d::Touch* t,
                                                         bool release) {
    ghost->clear();
    if (hint) hint->setString("");
    if (palette_index_ < 0) return;
    const auto type = sandbox::LevelTypeAt(palette_index_);
    if (release) palette_index_ = -1;
    const auto world = t->getLocation();
    const auto point = canvas->convertToNodeSpace(world);
    const int layer = static_cast<int>(std::round((point.x - kNodeWidth / 2) / pitch));
    const int y = static_cast<int>(std::round(point.y));
    const auto local = viewport->convertToNodeSpace(world);
    bool valid = !ui::MapViewport::IsClippedOut(canvas, world) &&
                 !(local.x > 815 && local.y > 410) &&
                 layer >= 1 && layer <= static_cast<int>(layout.columns.size()) &&
                 y >= 50 && y <= 100000 && y <= layout.header_y - 70;
    const cocos2d::Vec2 center(kNodeWidth / 2 + pitch * layer, y);
    for (const auto& node : layout.placements) {
      if (node.center.x == center.x && std::abs(node.center.y - y) < 95) {
        valid = false;
      }
    }
    const std::string title = sandbox::LevelTypeName(type);
    if (!release) {
      const auto half = cocos2d::Vec2(kNodeWidth, kNodeHeight) * 0.5f;
      const auto pos = valid ? center : point;
      auto a = content_->convertToNodeSpace(canvas->convertToWorldSpace(pos - half));
      auto b = content_->convertToNodeSpace(canvas->convertToWorldSpace(pos + half));
      auto color = cocos2d::Color4F(valid ? ui::HpGoodColor() : ui::WarningColor());
      ghost->drawRect(a, b, color);
      color.a = 0.3f;
      ghost->drawSolidRect(a, b, color);
      if (hint) hint->setString(valid ? title + " · 第 " + std::to_string(layer) +
          " 层，松开创建" : "请拖到关卡列的空白位置");
      return;
    }
    auto* edited = map();
    if (!valid || !edited) {
      SetStatus("未新增，请拖到关卡列的空白位置", true);
      RequestRebuild();
      return;
    }
    pin_rows(edited);
    SelectNode(edited->AddNode(title, layer));
    edited->FindMutable(selected_)->type = type;
    edited->FindMutable(selected_)->layout_y = y;
    SetStatus("已新增" + title, false);
    SaveMaps();
    RequestRebuild();
  };
  palette->onTouchMoved = [update](cocos2d::Touch* t, cocos2d::Event*) {
    update(t, false);
  };
  palette->onTouchEnded = [update](cocos2d::Touch* t, cocos2d::Event*) {
    update(t, true);
  };
  palette->onTouchCancelled = [this, ghost, hint](cocos2d::Touch*, cocos2d::Event*) {
    palette_index_ = -1;
    ghost->clear();
    if (hint) hint->setString("");
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(palette, ghost);

  // Status and playability.
  if (status_is_warning_) {
    ui::AddLabel(content_, status_, 24.0f, ui::WarningColor(),
                 cocos2d::Vec2(ui::kDesignWidth / 2.0f, kStatusY));
  }
  const std::string problem = current->PlayProblem();
  ui::AddLabel(content_, problem.empty() ? "这张地图可以游玩"
                                         : "暂不可游玩：" + problem,
               20.0f, problem.empty() ? ui::HpGoodColor() : ui::WarningColor(),
               cocos2d::Vec2(ui::kDesignWidth / 2.0f, kProblemY));

}

void MapEditorScene::SelectNode(int id) {
  selected_ = id;
  selected_edge_ = {-1, -1};
}

void MapEditorScene::Disconnect(int from, int to) {
  auto* current = map();
  if (current && current->RemoveEdge(from, to)) {
    SelectNode(-1);
    last_click_id_ = -1;
    SetStatus("", false);
    SaveMaps();
    RequestRebuild();
  }
}

void MapEditorScene::OnStartClicked() {
  SelectNode(-1);
  last_click_id_ = -1;
  SetStatus("起点是固定的入口，只通向第 1 层的关卡，不能设置前驱", false);
  RequestRebuild();
}

void MapEditorScene::OnNodeClicked(int id) {
  sandbox::MapDef* current = map();
  if (current == nullptr) {
    return;
  }
  SelectNode(id);
  const auto now = std::chrono::steady_clock::now();
  if (last_click_id_ == id && now - last_click_ <= std::chrono::milliseconds(400)) {
    last_click_id_ = -1;
    OnViewNode();
    return;
  }
  last_click_ = now;
  last_click_id_ = id;
  SetStatus("已选择 " + Quote(current->Find(id)), false);
  RequestRebuild();
}

void MapEditorScene::Connect(int from, int to) {
  last_click_id_ = -1;
  auto* current = map();
  if (!current) {
    return;
  }
  SelectNode(from);
  const auto* source = current->Find(from);
  const auto* clicked = current->Find(to);
  if (source && clicked && source->layer > clicked->layer) {
    if (current->RemoveEdge(to, from)) {
      SetStatus("已断开 " + Quote(clicked) + " → " + Quote(source), false);
      SaveMaps();
    } else {
      SetStatus("这两个节点之间没有可断开的连接", true);
    }
    RequestRebuild();
    return;
  }
  switch (current->AddEdge(from, to)) {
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
    case sandbox::EdgeResult::kSameLayer:
      SetStatus("不能连接到同一层的关卡", true);
      break;
    case sandbox::EdgeResult::kBackward:
      SetStatus("不能返回：只能连到更靠后的层", true);
      break;
    case sandbox::EdgeResult::kDuplicate:
      SetStatus("这条连接已经存在", true);
      break;
    case sandbox::EdgeResult::kSkippedLayer:
      SetStatus("不能跳层，只能连接到下一层的关卡", true);
      break;
  }
  RequestRebuild();
}

void MapEditorScene::OnRemoveNode(int id) {
  last_click_id_ = -1;
  sandbox::MapDef* current = map();
  if (current == nullptr) {
    return;
  }
  const sandbox::NodeDef* node = current->Find(id);
  if (node == nullptr) {
    SetStatus("请先选择要删除的关卡", true);
  } else {
    const std::string name = Quote(node);
    current->RemoveNode(id);
    SelectNode(-1);
    SetStatus("已删除 " + name + " 和它的连接", false);
    SaveMaps();
  }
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


}  // namespace sts::scenes
