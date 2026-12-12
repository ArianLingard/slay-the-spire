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

// Places every node of `map` inside `area`: one column per depth (left to
// right) and, within a column, one row per node in depth-first order, so
// children sit near their parent. Columns are at most `max_column_gap` apart
// and rows at most `max_row_gap`; the whole drawing is centered in `area`.
std::vector<NodePlacement> LayoutMap(const sandbox::MapDef& map,
                                     const cocos2d::Rect& area,
                                     float max_column_gap, float max_row_gap);

}  // namespace sts::scenes

#endif  // STS_SCENES_MAP_LAYOUT_H_
