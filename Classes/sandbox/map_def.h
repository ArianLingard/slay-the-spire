// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SANDBOX_MAP_DEF_H_
#define STS_SANDBOX_MAP_DEF_H_

#include <bitset>
#include <string>
#include <vector>

namespace sts::sandbox {

// Stable bit positions in the shop_stock field. Never reorder existing items.
enum class ShopItem {
  kHealPotion = 0, kStrengthPotion = 1, kMagicPotion = 2,
  kRattanArmor = 3, kAdrenaline = 4, kGoldenBell = 5, kHuntingNet = 6,
  kBloodPact = 7,
};
using ShopStock = std::bitset<8>;

enum class LevelType {
  kNormalBattle,
  kEliteBattle,
  kBossBattle,
  kShop,
  kChest,
  kEvent,
};

inline constexpr int kLevelTypeCount = 5;

// Returns the type at position `index` (0..kLevelTypeCount-1) in the order
// the editor lists them.
LevelType LevelTypeAt(int index);
// The display name, e.g. "普通战斗".
const char* LevelTypeName(LevelType type);
// True for the three battle kinds, whose enemies can be edited.
bool IsBattleType(LevelType type);

enum class ChestTemplate { kWooden, kIron, kGolden };

inline constexpr int kChestTemplateCount = 3;

// Levels sit in numbered layers, 1 to kMaxLayers, drawn as columns from left
// to right.
inline constexpr int kMaxLayers = 10;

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
  int layer = 1;                       // 1..kMaxLayers.
  std::vector<int> next;               // Ids of the levels that follow.
  int layout_y = -1;  // Hundredths of a row from the bottom, -1 = automatic.
  ShopStock shop_stock = ~ShopStock{};  // Old maps sell every item.
};

enum class EdgeResult {
  kOk,
  kMissingNode,
  kSameNode,
  kSameLayer,  // Both levels are in the same layer.
  kBackward,   // `to` is in an earlier layer than `from`.
  kDuplicate,
  kSkippedLayer,
};

// A level map: a directed acyclic graph of levels, like an activity-on-vertex
// network. The layers in use are always numbered 1, 2, 3, ... without gaps:
// deleting the last level of a layer renumbers the later layers, and a new
// level can start at most one new layer after the last one. The map has one
// source, the start, which is not a level but a sentinel in front of layer 1:
// every layer-1 level follows it, and it can have no predecessor. A level can
// have several predecessors and successors, but a connection always leads to
// the next layer. Legacy shortcuts must be removed before playing.
//
// A map can be played when layer 1 is not empty, every level of a later
// layer has a predecessor (so it can be reached) and every battle level has
// at least one known enemy.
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

  // Adds a normal-battle node in `layer` without enemies or connections and
  // returns its id. The layer is clamped to 1..LayerCount()+1 (and at most
  // kMaxLayers), so a layer is never skipped. Ids are never reused within one
  // map.
  int AddNode(std::string title, int layer);
  // Adds a node with a chosen id (used when loading). Returns false when the
  // id is negative or taken, or the layer is out of range. Layers may have
  // gaps until CompactLayers() is called.
  bool AddNodeWithId(int id, std::string title, int layer);
  // Removes the node and every connection to or from it, then closes the gap
  // if its layer became empty. Returns false when there is no such node.
  bool RemoveNode(int id);
  // Both nodes must have explicit positions in the same layer.
  bool SwapRows(int a, int b);
  // Reorder explicit heights in layers 2+ only if fewer segments cross.
  bool ReduceCrossings(int column_pitch, int node_width);

  // The number of layers in use, which is also the number of the last one.
  int LayerCount() const;
  // Renumbers the layers in use to 1, 2, 3, ... keeping their order, so a
  // connection stays a connection to a later layer.
  void CompactLayers();

  // Connects `from` to `to`. Only a connection to the next layer is allowed,
  // which also rules out cycles; the map is unchanged on any other result.
  EdgeResult AddEdge(int from, int to);
  // Returns false when there is no connection from `from` to `to`.
  bool RemoveEdge(int from, int to);

  // The levels that lead to `id`, in node order. The start is not included.
  std::vector<int> ParentsOf(int id) const;
  // The levels of layer 1, which follow the start, in node order.
  std::vector<int> FirstLayer() const;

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
