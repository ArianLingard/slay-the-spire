// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/map_layout.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <vector>

namespace sts::scenes {

namespace {

// Appends the ids of the tree under `id` in depth-first order.
void Visit(const sandbox::MapDef& map, int id, std::vector<int>* order) {
  if (std::find(order->begin(), order->end(), id) != order->end()) {
    return;  // Guards against a malformed map.
  }
  order->push_back(id);
  const sandbox::NodeDef* node = map.Find(id);
  if (node == nullptr) {
    return;
  }
  for (int child : node->next) {
    Visit(map, child, order);
  }
}

}  // namespace

std::vector<NodePlacement> LayoutMap(const sandbox::MapDef& map,
                                     const cocos2d::Rect& area,
                                     float max_column_gap, float max_row_gap) {
  std::vector<int> order;
  for (int root : map.Roots()) {
    Visit(map, root, &order);
  }

  std::map<int, std::vector<int>> columns;  // depth -> ids, top to bottom
  int max_depth = 0;
  for (int id : order) {
    const int depth = map.DepthOf(id);
    columns[depth].push_back(id);
    max_depth = std::max(max_depth, depth);
  }

  const float column_gap =
      max_depth == 0 ? 0.0f
                     : std::min(max_column_gap,
                                area.size.width /
                                    static_cast<float>(max_depth + 1));
  const float first_x = area.getMidX() - column_gap * max_depth / 2.0f;

  std::vector<NodePlacement> placements;
  for (const auto& [depth, ids] : columns) {
    const float count = static_cast<float>(ids.size());
    const float row_gap =
        std::min(max_row_gap, area.size.height / std::max(1.0f, count));
    for (std::size_t i = 0; i < ids.size(); ++i) {
      NodePlacement placement;
      placement.id = ids[i];
      placement.center = cocos2d::Vec2(
          first_x + column_gap * static_cast<float>(depth),
          area.getMidY() + row_gap * (count - 1.0f) / 2.0f -
              row_gap * static_cast<float>(i));
      placements.push_back(placement);
    }
  }
  return placements;
}

}  // namespace sts::scenes
