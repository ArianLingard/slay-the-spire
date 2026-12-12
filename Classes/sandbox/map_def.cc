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
    LevelType::kRest,         LevelType::kChest,       LevelType::kEvent};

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
    case LevelType::kRest:
      return "休息点";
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
    case LevelType::kRest:
      return "rest";
    case LevelType::kChest:
      return "chest";
    case LevelType::kEvent:
      return "event";
  }
  return "normal";
}

bool ParseLevelType(const std::string& token, LevelType* type) {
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
