// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "sandbox/map_library.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace sts::sandbox {

namespace {

constexpr char kHeader[] = "STS-MAPS 2";
constexpr char kOldHeader[] = "STS-MAPS 1";

// Values are kept on one line: backslash, newline and carriage return are
// written as \\, \n and \r.
std::string Escape(const std::string& text) {
  std::string out;
  for (char c : text) {
    switch (c) {
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      default:
        out += c;
    }
  }
  return out;
}

std::string Unescape(const std::string& text) {
  std::string out;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '\\' && i + 1 < text.size()) {
      ++i;
      out += text[i] == 'n' ? '\n' : text[i] == 'r' ? '\r' : text[i];
    } else {
      out += text[i];
    }
  }
  return out;
}

bool ParseInt(const std::string& text, int* value) {
  if (text.empty()) {
    return false;
  }
  char* end = nullptr;
  const long parsed = std::strtol(text.c_str(), &end, 10);
  if (end == nullptr || *end != '\0') {
    return false;
  }
  *value = static_cast<int>(parsed);
  return true;
}

std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  std::string line;
  for (char c : text) {
    if (c == '\n') {
      lines.push_back(line);
      line.clear();
    } else if (c != '\r') {
      line += c;
    }
  }
  if (!line.empty()) {
    lines.push_back(line);
  }
  return lines;
}

// For the first file format: gives every level of `map` the layer of its
// depth, counting a level without predecessor as layer 1. Fails when the
// edges contain a cycle or need more than kMaxLayers layers.
bool AssignLayersFromEdges(MapDef* map,
                           const std::vector<std::pair<int, int>>& edges) {
  const std::size_t count = map->nodes().size();
  std::vector<int> ids;
  for (const NodeDef& node : map->nodes()) {
    ids.push_back(node.id);
  }
  std::vector<int> layers(count, 1);
  auto index_of = [&ids](int id) {
    return std::find(ids.begin(), ids.end(), id) - ids.begin();
  };
  for (std::size_t round = 0; round <= count; ++round) {
    bool changed = false;
    for (const auto& edge : edges) {
      const std::ptrdiff_t from = index_of(edge.first);
      const std::ptrdiff_t to = index_of(edge.second);
      if (from >= static_cast<std::ptrdiff_t>(count) ||
          to >= static_cast<std::ptrdiff_t>(count)) {
        return false;  // An edge to a missing level.
      }
      if (layers[to] < layers[from] + 1) {
        layers[to] = layers[from] + 1;
        changed = true;
      }
    }
    if (!changed) {
      for (std::size_t i = 0; i < count; ++i) {
        if (layers[i] > kMaxLayers) {
          return false;
        }
        map->FindMutable(ids[i])->layer = layers[i];
      }
      return true;
    }
  }
  return false;  // Still changing after `count` rounds: a cycle.
}

void AddLine(std::string* out, const char* key, const std::string& value) {
  *out += key;
  *out += '=';
  *out += Escape(value);
  *out += '\n';
}

}  // namespace

MapLibrary MapLibrary::CreateDefault() {
  MapLibrary library;
  const int id = library.AddMap("基础地图");
  MapDef* map = library.FindMutable(id);
  // AddMap made one layer-1 level; use it as the first branch.
  NodeDef* forest = map->FindMutable(0);
  forest->title = "林间小径";
  forest->enemy_ids = {"small_slime", "small_slime"};
  const int cave = map->AddNode("岩石洞窟", 1);
  map->FindMutable(cave)->enemy_ids = {"shellback", "small_slime"};
  const int gate = map->AddNode("峡谷出口", 2);
  map->FindMutable(gate)->enemy_ids = {"slime"};
  map->AddEdge(0, gate);
  map->AddEdge(cave, gate);
  return library;
}

MapDef MapLibrary::CreateChapter() {
  MapDef map(1, "烬河渡口");
  const int ford = map.AddNode("浅滩哨卡", 1);
  map.FindMutable(ford)->enemy_ids = {"shellback", "slime"};

  const int cache = map.AddNode("旧船仓", 2);
  map.FindMutable(cache)->type = LevelType::kChest;
  map.FindMutable(cache)->chest = ChestTemplate::kIron;

  const int grove = map.AddNode("孢子林", 2);
  map.FindMutable(grove)->type = LevelType::kEliteBattle;
  map.FindMutable(grove)->enemy_ids = {"stone_guard", "sporeling"};

  const int peak = map.AddNode("龙火渡口", 3);
  map.FindMutable(peak)->type = LevelType::kBossBattle;
  map.FindMutable(peak)->enemy_ids = {"fire_dragon"};

  map.AddEdge(ford, cache);
  map.AddEdge(ford, grove);
  map.AddEdge(cache, peak);
  map.AddEdge(grove, peak);
  return map;
}

const MapDef* MapLibrary::Find(int id) const {
  for (const MapDef& map : maps_) {
    if (map.id() == id) {
      return &map;
    }
  }
  return nullptr;
}

MapDef* MapLibrary::FindMutable(int id) {
  return const_cast<MapDef*>(static_cast<const MapLibrary*>(this)->Find(id));
}

int MapLibrary::AddMap(std::string name) {
  const int id = next_map_id_++;
  MapDef map(id, std::move(name));
  const int start = map.AddNode("第一关", 1);
  map.FindMutable(start)->enemy_ids = {"slime"};
  maps_.push_back(std::move(map));
  return id;
}

bool MapLibrary::RemoveMap(int id) {
  const auto it = std::find_if(
      maps_.begin(), maps_.end(),
      [id](const MapDef& map) { return map.id() == id; });
  if (it == maps_.end()) {
    return false;
  }
  maps_.erase(it);
  return true;
}

std::string MapLibrary::SerializeMap(const MapDef& map) {
  MapLibrary snapshot;
  snapshot.maps_.push_back(map);
  return snapshot.Serialize();
}

std::string MapLibrary::Serialize() const {
  std::string out = std::string(kHeader) + "\n";
  for (const MapDef& map : maps_) {
    AddLine(&out, "map", std::to_string(map.id()));
    AddLine(&out, "name", map.name());
    for (const NodeDef& node : map.nodes()) {
      AddLine(&out, "node", std::to_string(node.id));
      AddLine(&out, "title", node.title);
      AddLine(&out, "layer", std::to_string(node.layer));
      if (node.layout_y >= 0) {
        AddLine(&out, "layout_y", std::to_string(node.layout_y));
      }
      AddLine(&out, "type", LevelTypeToken(node.type));
      if (node.type == LevelType::kShop) {
        AddLine(&out, "shop_stock", node.shop_stock.to_string());
      }
      AddLine(&out, "chest", ChestTemplateToken(node.chest));
      AddLine(&out, "text", node.text);
      for (const std::string& enemy_id : node.enemy_ids) {
        AddLine(&out, "enemy", enemy_id);
      }
      for (int next : node.next) {
        AddLine(&out, "next", std::to_string(next));
      }
    }
  }
  return out;
}

bool MapLibrary::Parse(const std::string& text, MapLibrary* out) {
  const std::vector<std::string> lines = SplitLines(text);
  if (lines.empty() ||
      (lines.front() != kHeader && lines.front() != kOldHeader)) {
    return false;
  }
  const bool old_format = lines.front() == kOldHeader;

  MapLibrary result;
  bool have_map = false;
  MapDef current(0, "");
  int node_id = -1;
  std::vector<std::pair<int, int>> edges;
  int max_map_id = 0;

  // Closes the map being read: connects its nodes and stores it.
  auto finish_map = [&]() {
    if (!have_map) {
      return true;
    }
    if (old_format && !AssignLayersFromEdges(&current, edges)) {
      return false;
    }
    current.CompactLayers();  // Normalize gaps before checking adjacency.
    for (const auto& edge : edges) {
      const auto result = current.AddEdge(edge.first, edge.second);
      if (result == EdgeResult::kSkippedLayer) {
        // Keep old shortcuts editable without allowing the map to start.
        auto& next = current.FindMutable(edge.first)->next;
        if (std::find(next.begin(), next.end(), edge.second) != next.end()) {
          return false;
        }
        next.push_back(edge.second);
      } else if (result != EdgeResult::kOk) {
        return false;
      }
    }
    edges.clear();
    max_map_id = std::max(max_map_id, current.id());
    result.maps_.push_back(std::move(current));
    have_map = false;
    node_id = -1;
    return true;
  };

  for (std::size_t i = 1; i < lines.size(); ++i) {
    const std::size_t eq = lines[i].find('=');
    if (eq == std::string::npos) {
      return false;
    }
    const std::string key = lines[i].substr(0, eq);
    const std::string value = Unescape(lines[i].substr(eq + 1));
    int number = 0;

    if (key == "map") {
      if (!finish_map() || !ParseInt(value, &number) || number < 0) {
        return false;
      }
      current = MapDef(number, "");
      have_map = true;
      continue;
    }
    if (!have_map) {
      return false;
    }
    if (key == "name") {
      current.set_name(value);
    } else if (key == "node") {
      if (!ParseInt(value, &number) || !current.AddNodeWithId(number, "", 1)) {
        return false;
      }
      node_id = number;
    } else {
      NodeDef* node = current.FindMutable(node_id);
      if (node == nullptr) {
        return false;
      }
      if (key == "title") {
        node->title = value;
      } else if (key == "layer") {
        if (!ParseInt(value, &number) || number < 1 || number > kMaxLayers) {
          return false;
        }
        node->layer = number;
      } else if (key == "layout_y") {
        if (!ParseInt(value, &number) || number < 50 || number > 100000) {
          return false;
        }
        node->layout_y = number;
      } else if (key == "type") {
        if (!ParseLevelType(value, &node->type)) {
          return false;
        }
      } else if (key == "shop_stock") {
        // 旧文件只有 6 位，缺少的新商品按已上架补齐。
        if (value.empty() || value.size() > node->shop_stock.size() ||
            value.find_first_not_of("01") != std::string::npos) {
          return false;
        }
        node->shop_stock = ShopStock(value + std::string(
            node->shop_stock.size() - value.size(), '1'));
      } else if (key == "chest") {
        if (!ParseChestTemplate(value, &node->chest)) {
          return false;
        }
      } else if (key == "text") {
        node->text = value;
      } else if (key == "enemy") {
        node->enemy_ids.push_back(value);
      } else if (key == "next") {
        if (!ParseInt(value, &number)) {
          return false;
        }
        edges.emplace_back(node_id, number);
      }
      // Unknown keys are ignored so newer files still load.
    }
  }
  if (!finish_map()) {
    return false;
  }
  result.next_map_id_ = max_map_id + 1;
  *out = std::move(result);
  return true;
}

}  // namespace sts::sandbox
