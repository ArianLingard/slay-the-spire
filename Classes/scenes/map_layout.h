// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_MAP_LAYOUT_H_
#define STS_SCENES_MAP_LAYOUT_H_

#include <vector>

#include "cocos2d.h"
#include "sandbox/map_def.h"

namespace sts::scenes {

struct NodePlacement {
  int id = 0;
  cocos2d::Vec2 center;
};

// A map drawn at its natural size, with the origin at the bottom left. The
// caller puts everything into one node at these coordinates and scales that
// node to fit the screen (see FitScale), so a map with many levels shrinks as
// a whole instead of overflowing.
struct MapLayout {
  cocos2d::Size size;                    // Natural size of the drawing.
  cocos2d::Vec2 start_center;            // The start (sentinel) marker.
  std::vector<NodePlacement> placements;
  struct Column {
    int layer = 0;
    float x = 0.0f;
  };
  std::vector<Column> columns;           // One per layer in use.
  float header_y = 0.0f;                 // Where the layer captions go.
};

// Lays the levels of `map` out in columns, one per layer in use, to the right
// of a column for the start. Rows inside a column are ordered by the average
// height of each level's predecessors, so connections cross as little as
// possible. Nodes are `node_size` big, `column_gap` and `row_gap` apart.
MapLayout LayoutMap(const sandbox::MapDef& map, const cocos2d::Size& node_size,
                    float column_gap, float row_gap);

// The scale (at most 1, at least `min_scale`) that makes a drawing of `size`
// fit into `area`.
float FitScale(const cocos2d::Size& size, const cocos2d::Rect& area,
               float min_scale);

}  // namespace sts::scenes

#endif  // STS_SCENES_MAP_LAYOUT_H_
