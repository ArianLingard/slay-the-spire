// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "sandbox/map_def.h"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "sandbox/enemy_catalog.h"

namespace sts::sandbox {

namespace {

constexpr LevelType kLevelTypes[kLevelTypeCount] = {
    LevelType::kNormalBattle, LevelType::kEliteBattle, LevelType::kBossBattle,
    LevelType::kShop,         LevelType::kChest,       LevelType::kEvent};

constexpr ChestTemplate kChestTemplates[kChestTemplateCount] = {
    ChestTemplate::kWooden, ChestTemplate::kIron, ChestTemplate::kGolden};

}  // namespace

LevelType LevelTypeAt(int index) {
  if (index < 0 || index >= kLevelTypeCount) {
    return LevelType::kNormalBattle;
  }
  return kLevelTypes[index];
}

const char* LevelTypeName(LevelType type) {
  switch (type) {
    case LevelType::kNormalBattle:
      return "普通战斗";
    case LevelType::kEliteBattle:
      return "精英战斗";
    case LevelType::kBossBattle:
      return "Boss 战";
    case LevelType::kShop:
      return "商店";
    case LevelType::kChest:
      return "宝箱";
    case LevelType::kEvent:
      return "特殊事件";
  }
  return "";
}

bool IsBattleType(LevelType type) {
  return type == LevelType::kNormalBattle || type == LevelType::kEliteBattle ||
         type == LevelType::kBossBattle;
}

ChestTemplate ChestTemplateAt(int index) {
  if (index < 0 || index >= kChestTemplateCount) {
    return ChestTemplate::kWooden;
  }
  return kChestTemplates[index];
}

const char* ChestTemplateName(ChestTemplate chest) {
  switch (chest) {
    case ChestTemplate::kWooden:
      return "木宝箱";
    case ChestTemplate::kIron:
      return "铁宝箱";
    case ChestTemplate::kGolden:
      return "金宝箱";
  }
  return "";
}

const char* LevelTypeToken(LevelType type) {
  switch (type) {
    case LevelType::kNormalBattle:
      return "normal";
    case LevelType::kEliteBattle:
      return "elite";
    case LevelType::kBossBattle:
      return "boss";
    case LevelType::kShop:
      return "shop";
    case LevelType::kChest:
      return "chest";
    case LevelType::kEvent:
      return "event";
  }
  return "normal";
}

bool ParseLevelType(const std::string& token, LevelType* type) {
  // Old map files call the shop "rest".
  if (token == "rest") {
    *type = LevelType::kShop;
    return true;
  }
  for (LevelType candidate : kLevelTypes) {
    if (token == LevelTypeToken(candidate)) {
      *type = candidate;
      return true;
    }
  }
  return false;
}

const char* ChestTemplateToken(ChestTemplate chest) {
  switch (chest) {
    case ChestTemplate::kWooden:
      return "wooden";
    case ChestTemplate::kIron:
      return "iron";
    case ChestTemplate::kGolden:
      return "golden";
  }
  return "wooden";
}

bool ParseChestTemplate(const std::string& token, ChestTemplate* chest) {
  for (ChestTemplate candidate : kChestTemplates) {
    if (token == ChestTemplateToken(candidate)) {
      *chest = candidate;
      return true;
    }
  }
  return false;
}

MapDef::MapDef(int id, std::string name) : id_(id), name_(std::move(name)) {}

const NodeDef* MapDef::Find(int id) const {
  for (const NodeDef& node : nodes_) {
    if (node.id == id) {
      return &node;
    }
  }
  return nullptr;
}

NodeDef* MapDef::FindMutable(int id) {
  return const_cast<NodeDef*>(static_cast<const MapDef*>(this)->Find(id));
}

int MapDef::AddNode(std::string title, int layer) {
  const int id = next_node_id_;
  const int last_allowed = std::min(LayerCount() + 1, kMaxLayers);
  AddNodeWithId(id, std::move(title), std::clamp(layer, 1, last_allowed));
  return id;
}

bool MapDef::AddNodeWithId(int id, std::string title, int layer) {
  if (id < 0 || Find(id) != nullptr || layer < 1 || layer > kMaxLayers) {
    return false;
  }
  NodeDef node;
  node.id = id;
  node.title = std::move(title);
  node.layer = layer;
  nodes_.push_back(std::move(node));
  next_node_id_ = std::max(next_node_id_, id + 1);
  return true;
}

bool MapDef::SwapRows(int a, int b) {
  auto* first = FindMutable(a);
  auto* second = FindMutable(b);
  if (!first || !second || first == second || first->layer != second->layer ||
      first->layout_y < 0 || second->layout_y < 0) {
    return false;
  }
  std::swap(first->layout_y, second->layout_y);
  return true;
}

bool MapDef::ReduceCrossings(int column_pitch, int node_width) {
  if (column_pitch <= node_width || node_width <= 0) return false;
  using Rows = std::vector<int>;
  Rows rows;
  std::vector<Rows> layers(kMaxLayers + 1);
  struct Segment {
    int from, to, left, right;
  };
  std::vector<Segment> edges;
  for (int i = 0; i < static_cast<int>(nodes_.size()); ++i) {
    const auto& node = nodes_[i];
    if (node.layout_y < 0 || node.layer < 1 || node.layer > kMaxLayers) return false;
    rows.push_back(node.layout_y);
    layers[node.layer].push_back(i);
    for (int id : node.next) {
      const auto* target = Find(id);
      if (!target) return false;
      edges.push_back({i, static_cast<int>(target - nodes_.data()),
                       node.layer * column_pitch + node_width,
                       target->layer * column_pitch});
    }
  }
  if (edges.size() < 2) return false;
  // Compare heights at both ends of the shared x interval. This includes
  // skip-layer edges and excludes edges touching at a shared endpoint.
  auto height = [&](const Segment& e, int x) {
    return rows[e.from] + double(rows[e.to] - rows[e.from]) *
                              (x - e.left) / (e.right - e.left);
  };
  auto score = [&](size_t limit) {
    size_t count = 0;
    for (size_t i = 0; i < edges.size(); ++i) {
      const auto& a = edges[i];
      for (size_t j = 0; j < i; ++j) {
        const auto& b = edges[j];
        const int l = std::max(a.left, b.left);
        const int r = std::min(a.right, b.right);
        if (l < r && (height(a,l) - height(b,l)) * (height(a,r) - height(b,r)) < 0) {
          if (++count >= limit) return count;
        }
      }
    }
    return count;
  };
  // Bound work on the UI thread. Try pair swaps first, then combinations
  // across layers to resolve cases where one swap alone cannot improve.
  const size_t pairs = edges.size() * (edges.size() - 1) / 2;
  size_t budget = std::min<size_t>(10000, 4000000 / pairs);
  size_t best = score(pairs);
  if (!best) return false;
  const auto original = best;
  Rows result = rows;
  std::vector<int> active;
  for (int layer = 2; layer <= kMaxLayers; ++layer) {
    const auto& group = layers[layer];
    if (group.size() < 2) continue;
    active.push_back(layer);
    for (size_t i = 0; i < group.size() && best && budget; ++i) {
      for (size_t j = 0; j < i && best && budget; ++j) {
        --budget;
        std::swap(rows[group[i]], rows[group[j]]);
        const auto count = score(best);
        if (count < best) {
          best = count;
          result = rows;
        } else {
          std::swap(rows[group[i]], rows[group[j]]);
        }
      }
    }
  }
  auto search = [&](auto& self, size_t depth) -> void {
    if (!budget || !best) return;
    if (depth == active.size()) {
      --budget;
      const auto count = score(best);
      if (count < best) {
        best = count;
        result = rows;
      }
      return;
    }
    const auto& group = layers[active[depth]];
    auto order = group;
    do {
      for (size_t i = 0; i < group.size(); ++i) {
        rows[group[i]] = nodes_[order[i]].layout_y;
      }
      self(self, depth + 1);
    } while (budget && best && std::next_permutation(order.begin(), order.end()));
  };
  search(search, 0);
  if (best == original) return false;
  for (size_t i = 0; i < nodes_.size(); ++i) nodes_[i].layout_y = result[i];
  return true;
}

bool MapDef::RemoveNode(int id) {
  const auto it = std::find_if(
      nodes_.begin(), nodes_.end(),
      [id](const NodeDef& node) { return node.id == id; });
  if (it == nodes_.end()) {
    return false;
  }
  nodes_.erase(it);
  for (NodeDef& node : nodes_) {
    node.next.erase(std::remove(node.next.begin(), node.next.end(), id),
                    node.next.end());
  }
  CompactLayers();
  return true;
}

int MapDef::LayerCount() const {
  int last = 0;
  for (const NodeDef& node : nodes_) {
    last = std::max(last, node.layer);
  }
  return last;
}

void MapDef::CompactLayers() {
  std::vector<int> used;
  for (const NodeDef& node : nodes_) {
    if (std::find(used.begin(), used.end(), node.layer) == used.end()) {
      used.push_back(node.layer);
    }
  }
  std::sort(used.begin(), used.end());
  for (NodeDef& node : nodes_) {
    node.layer = static_cast<int>(
        std::find(used.begin(), used.end(), node.layer) - used.begin()) + 1;
  }
}

std::vector<int> MapDef::ParentsOf(int id) const {
  std::vector<int> parents;
  for (const NodeDef& node : nodes_) {
    if (std::find(node.next.begin(), node.next.end(), id) != node.next.end()) {
      parents.push_back(node.id);
    }
  }
  return parents;
}

EdgeResult MapDef::AddEdge(int from, int to) {
  NodeDef* source = FindMutable(from);
  const NodeDef* target = Find(to);
  if (source == nullptr || target == nullptr) {
    return EdgeResult::kMissingNode;
  }
  if (from == to) {
    return EdgeResult::kSameNode;
  }
  if (source->layer == target->layer) {
    return EdgeResult::kSameLayer;
  }
  if (source->layer > target->layer) {
    return EdgeResult::kBackward;
  }
  if (target->layer != source->layer + 1) {
    return EdgeResult::kSkippedLayer;
  }
  if (std::find(source->next.begin(), source->next.end(), to) !=
      source->next.end()) {
    return EdgeResult::kDuplicate;
  }
  source->next.push_back(to);
  return EdgeResult::kOk;
}

bool MapDef::RemoveEdge(int from, int to) {
  NodeDef* source = FindMutable(from);
  if (source == nullptr) {
    return false;
  }
  const auto it = std::find(source->next.begin(), source->next.end(), to);
  if (it == source->next.end()) {
    return false;
  }
  source->next.erase(it);
  return true;
}

std::vector<int> MapDef::FirstLayer() const {
  std::vector<int> ids;
  for (const NodeDef& node : nodes_) {
    if (node.layer == 1) {
      ids.push_back(node.id);
    }
  }
  return ids;
}

std::string MapDef::PlayProblem() const {
  if (nodes_.empty()) {
    return "地图里还没有关卡";
  }
  if (FirstLayer().empty()) {
    return "第一层还没有关卡，起点无处可去";
  }
  const EnemyCatalog& catalog = EnemyCatalog::Default();
  for (const NodeDef& node : nodes_) {
    for (int id : node.next) {
      const auto* next = Find(id);
      if (!next || next->layer != node.layer + 1) {
        return "「" + node.title + "」存在跳层连线，请反向拖动断开";
      }
    }
    if (node.layer > 1 && ParentsOf(node.id).empty()) {
      return "「" + node.title + "」没有前驱，走不到这一关";
    }
  }
  for (const NodeDef& node : nodes_) {
    if (!IsBattleType(node.type)) {
      continue;
    }
    if (node.enemy_ids.empty()) {
      return "「" + node.title + "」还没有设置敌人";
    }
    for (const std::string& enemy_id : node.enemy_ids) {
      if (catalog.Find(enemy_id) == nullptr) {
        return "「" + node.title + "」含有图册里没有的敌人";
      }
    }
  }
  return "";
}

}  // namespace sts::sandbox
