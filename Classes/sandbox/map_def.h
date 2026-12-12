// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SANDBOX_MAP_DEF_H_
#define STS_SANDBOX_MAP_DEF_H_

#include <string>
#include <vector>

namespace sts::sandbox {

// The kinds of level a node can be. Only the battle kinds can be played for
// now; the others are placeholders that a run passes straight through.
enum class LevelType {
  kNormalBattle,
  kEliteBattle,
  kBossBattle,
  kRest,
  kChest,
  kEvent,
};

inline constexpr int kLevelTypeCount = 6;

// Returns the type at position `index` (0..kLevelTypeCount-1) in the order
// the editor lists them.
LevelType LevelTypeAt(int index);
// The display name, e.g. "普通战斗".
const char* LevelTypeName(LevelType type);
// True for the three battle kinds, whose enemies can be edited.
bool IsBattleType(LevelType type);

enum class ChestTemplate { kWooden, kIron, kGolden };

inline constexpr int kChestTemplateCount = 3;

ChestTemplate ChestTemplateAt(int index);
const char* ChestTemplateName(ChestTemplate chest);

// One level (node) of a map.
struct NodeDef {
  int id = 0;
  std::string title;
  LevelType type = LevelType::kNormalBattle;
  std::vector<std::string> enemy_ids;  // Battle kinds: EnemyCatalog ids.
  ChestTemplate chest = ChestTemplate::kWooden;  // Chest kind only.
  std::string text;                    // Event kind only.
  std::vector<int> next;               // Ids of the levels that follow.
};

enum class EdgeResult {
  kOk,
  kMissingNode,
  kSameNode,
  kDuplicate,
  kSecondParent,  // `to` already has a different parent.
  kWouldCycle,    // `to` is an ancestor of `from`.
};

// A level map: a forest of directed levels in which every level has at most
// one predecessor and there are no cycles. A map can be played when it is a
// single tree (exactly one level has no predecessor) whose battle levels all
// have at least one known enemy.
class MapDef {
 public:
  MapDef(int id, std::string name);

  int id() const { return id_; }
  const std::string& name() const { return name_; }
  void set_name(std::string name) { name_ = std::move(name); }
  const std::vector<NodeDef>& nodes() const { return nodes_; }

  // Returns the node with `id`, or nullptr.
  const NodeDef* Find(int id) const;
  NodeDef* FindMutable(int id);

  // Adds a normal-battle node without enemies or connections and returns its
  // id. Ids are never reused within one map.
  int AddNode(std::string title);
  // Adds a node with a chosen id (used when loading). Returns false when the
  // id is negative or taken.
  bool AddNodeWithId(int id, std::string title);
  // Removes the node and every connection to or from it. Its children become
  // roots. Returns false when there is no such node.
  bool RemoveNode(int id);

  EdgeResult AddEdge(int from, int to);
  // Returns false when there is no connection from `from` to `to`.
  bool RemoveEdge(int from, int to);

  // The predecessor of `id`, or -1.
  int ParentOf(int id) const;
  // Number of predecessors on the way up to a root (a root has depth 0).
  int DepthOf(int id) const;
  // Ids of the nodes without a predecessor, in node order.
  std::vector<int> Roots() const;
  // The only root, or -1 when there is none or more than one.
  int StartId() const;

  // An empty string when the map can be played, otherwise the first problem,
  // worded for the player.
  std::string PlayProblem() const;

 private:
  int id_;
  std::string name_;
  std::vector<NodeDef> nodes_;
  int next_node_id_ = 0;
};

// Text tokens for saving; ParseLevelType/ParseChestTemplate return false for
// an unknown token.
const char* LevelTypeToken(LevelType type);
bool ParseLevelType(const std::string& token, LevelType* type);
const char* ChestTemplateToken(ChestTemplate chest);
bool ParseChestTemplate(const std::string& token, ChestTemplate* chest);

}  // namespace sts::sandbox

#endif  // STS_SANDBOX_MAP_DEF_H_
