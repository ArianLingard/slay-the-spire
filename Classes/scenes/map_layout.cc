// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/map_layout.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <utility>
#include <vector>

namespace sts::scenes {

namespace {

constexpr float kHeaderHeight = 40.0f;

}  // namespace

MapLayout LayoutMap(const sandbox::MapDef& map, const cocos2d::Size& node_size,
                    float column_gap, float row_gap) {
  // Level ids per layer, in node order.
  std::map<int, std::vector<int>> layers;
  for (const sandbox::NodeDef& node : map.nodes()) {
    layers[node.layer].push_back(node.id);
  }

  const float column_pitch = node_size.width + column_gap;
  const float row_pitch = node_size.height + row_gap;
  std::size_t tallest = 1;
  for (const auto& entry : layers) {
    tallest = std::max(tallest, entry.second.size());
  }
  const float body_height = row_pitch * static_cast<float>(tallest);
  const float middle_y = body_height / 2.0f;

  MapLayout layout;
  const std::size_t column_count = layers.size() + 1;  // The start's column.
  layout.size = cocos2d::Size(
      node_size.width + column_pitch * static_cast<float>(column_count - 1),
      body_height + kHeaderHeight);
  layout.header_y = body_height + kHeaderHeight / 2.0f;
  layout.start_center = cocos2d::Vec2(node_size.width / 2.0f, middle_y);

  std::map<int, float> height_of;  // Placed level id -> y of its center.
  std::size_t column = 1;
  for (const auto& [layer, ids] : layers) {
    const float x = node_size.width / 2.0f +
                    column_pitch * static_cast<float>(column);
    layout.columns.push_back(MapLayout::Column{layer, x});

    // Order by the average height of the predecessors already placed; a
    // level without placed predecessors keeps its place among its layer.
    std::vector<std::pair<float, int>> keyed;
    for (std::size_t i = 0; i < ids.size(); ++i) {
      float sum = 0.0f;
      int count = 0;
      for (int parent : map.ParentsOf(ids[i])) {
        const auto it = height_of.find(parent);
        if (it != height_of.end()) {
          sum += it->second;
          ++count;
        }
      }
      // Higher on the screen first; unattached levels go to the bottom.
      keyed.emplace_back(count > 0 ? sum / static_cast<float>(count) : -1.0f,
                         ids[i]);
    }
    std::stable_sort(keyed.begin(), keyed.end(),
                     [](const std::pair<float, int>& a,
                        const std::pair<float, int>& b) {
                       return a.first > b.first;
                     });

    const float count = static_cast<float>(keyed.size());
    for (std::size_t i = 0; i < keyed.size(); ++i) {
      const float y = middle_y + row_pitch * (count - 1.0f) / 2.0f -
                      row_pitch * static_cast<float>(i);
      layout.placements.push_back(
          NodePlacement{keyed[i].second, cocos2d::Vec2(x, y)});
      height_of[keyed[i].second] = y;
    }
    ++column;
  }
  // Apply saved positions after the legacy ordering pass. Both scenes use
  // the same row units even though their node sizes differ.
  for (auto& placement : layout.placements) {
    const auto* node = map.Find(placement.id);
    if (node && node->layout_y >= 0) {
      placement.center.y = row_pitch * node->layout_y / 100.0f;
      layout.header_y = std::max(layout.header_y, placement.center.y +
                                 (row_pitch + kHeaderHeight) / 2);
    }
  }
  layout.size.height = layout.header_y + kHeaderHeight / 2;
  layout.start_center.y = (layout.header_y - kHeaderHeight / 2) / 2;
  return layout;
}

}  // namespace sts::scenes
