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

int MapDef::AddNode(std::string title) {
  const int id = next_node_id_;
  AddNodeWithId(id, std::move(title));
  return id;
}

bool MapDef::AddNodeWithId(int id, std::string title) {
  if (id < 0 || Find(id) != nullptr) {
    return false;
  }
  NodeDef node;
  node.id = id;
  node.title = std::move(title);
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
  return true;
}

int MapDef::ParentOf(int id) const {
  for (const NodeDef& node : nodes_) {
    if (std::find(node.next.begin(), node.next.end(), id) != node.next.end()) {
      return node.id;
    }
  }
  return -1;
}

EdgeResult MapDef::AddEdge(int from, int to) {
  NodeDef* source = FindMutable(from);
  if (source == nullptr || Find(to) == nullptr) {
    return EdgeResult::kMissingNode;
  }
  if (from == to) {
    return EdgeResult::kSameNode;
  }
  if (std::find(source->next.begin(), source->next.end(), to) !=
      source->next.end()) {
    return EdgeResult::kDuplicate;
  }
  if (ParentOf(to) != -1) {
    return EdgeResult::kSecondParent;
  }
  // `to` has no parent, so it is a root. The edge closes a cycle exactly
  // when `to` is an ancestor of `from`, i.e. when walking up from `from`
  // reaches `to`.
  std::size_t steps = 0;
  for (int cur = from; cur != -1 && steps <= nodes_.size();
       cur = ParentOf(cur), ++steps) {
    if (cur == to) {
      return EdgeResult::kWouldCycle;
    }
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

int MapDef::DepthOf(int id) const {
  int depth = 0;
  std::size_t steps = 0;
  for (int cur = ParentOf(id); cur != -1 && steps <= nodes_.size();
       cur = ParentOf(cur), ++steps) {
    ++depth;
  }
  return depth;
}

std::vector<int> MapDef::Roots() const {
  std::vector<int> roots;
  for (const NodeDef& node : nodes_) {
    if (ParentOf(node.id) == -1) {
      roots.push_back(node.id);
    }
  }
  return roots;
}

int MapDef::StartId() const {
  const std::vector<int> roots = Roots();
  return roots.size() == 1 ? roots.front() : -1;
}

std::string MapDef::PlayProblem() const {
  if (nodes_.empty()) {
    return "地图里还没有关卡";
  }
  const std::vector<int> roots = Roots();
  if (roots.size() != 1) {
    return "需要恰好一个起点，现在有 " + std::to_string(roots.size()) +
           " 个没有前驱的关卡";
  }
  const EnemyCatalog& catalog = EnemyCatalog::Default();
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
