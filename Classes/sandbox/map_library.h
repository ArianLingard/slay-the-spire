// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SANDBOX_MAP_LIBRARY_H_
#define STS_SANDBOX_MAP_LIBRARY_H_

#include <string>
#include <vector>

#include "sandbox/map_def.h"

namespace sts::sandbox {

// All maps of the sandbox. The library can be written to and read from a
// plain-text form, so the maps survive restarts; the text format is a list
// of `key=value` lines (see Serialize()).
class MapLibrary {
 public:
  // An empty library.
  MapLibrary() = default;

  // The library a fresh install starts with: the base map, whose first layer
  // offers two branches that meet again in layer 2.
  static MapLibrary CreateDefault();

  // 独立于用户沙盒，旧地图和空地图库都可以开始本章
  static MapDef CreateChapter();

  const std::vector<MapDef>& maps() const { return maps_; }

  // Returns the map with `id`, or nullptr.
  const MapDef* Find(int id) const;
  MapDef* FindMutable(int id);

  // Adds a map that holds a single layer-1 level (a normal battle against one
  // slime), so it can be played right away. Returns the new map's id.
  int AddMap(std::string name);
  // Returns false when there is no such map.
  bool RemoveMap(int id);

  std::string Serialize() const;
  static std::string SerializeMap(const MapDef& map);
  // Replaces `*out` with the maps in `text`. Returns false, leaving `*out`
  // untouched, when the text is not a valid library. Text saved by the first
  // format version (no layers; the start was a level of a tree) is accepted:
  // each level gets the layer of its depth in the tree, so the old start
  // level becomes the single level of layer 1.
  static bool Parse(const std::string& text, MapLibrary* out);

 private:
  std::vector<MapDef> maps_;
  int next_map_id_ = 1;
};

}  // namespace sts::sandbox

#endif  // STS_SANDBOX_MAP_LIBRARY_H_
