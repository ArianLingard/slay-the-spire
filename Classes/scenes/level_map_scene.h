// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_LEVEL_MAP_SCENE_H_
#define STS_SCENES_LEVEL_MAP_SCENE_H_

#include <memory>
#include <string>

#include "cocos2d.h"
#include "ui/map_viewport.h"

namespace sts::coop {
class Room;
}

namespace sts::scenes {

// Shows the level map of the current run before and between battles. The
// player picks one of the available levels to enter its battle. Cleared
// levels are marked and levels that are not reachable yet are dimmed.
// CreateCoop() draws the co-op room's map with the same layout and buttons;
// either player may pick the next level and the room keeps polling while the
// map is open.
class LevelMapScene : public cocos2d::Scene {
 public:
  // Returns an autoreleased scene, or nullptr when there is no current run.
  static LevelMapScene* Create();
  // 联机版：读取 ActiveCoopRoom() 的地图，节点点击发送联机指令。
  static LevelMapScene* CreateCoop();
  // 战斗中查看地图（带「返回对局」），同样复用单机地图界面。
  static LevelMapScene* CreateCoopPreview();

  LevelMapScene(const LevelMapScene&) = delete;
  LevelMapScene& operator=(const LevelMapScene&) = delete;

  void update(float dt) override;

 private:
  LevelMapScene() = default;

  bool Init();
  bool InitCoop();
  bool InitCoop(bool preview);
  // 按当前数据（单机 Run 或联机 Game）重建整张地图界面。
  void Build();
  void RequestCoopRebuild();

  bool coop_ = false;
  bool preview_ = false;  // 联机：战斗中查看地图（不是选下一关）
  std::shared_ptr<coop::Room> room_;
  std::string coop_sig_;
  bool rebuild_pending_ = false;
  bool closing_ = false;

  // Zoom and position of the map; kept here because the viewport refers to
  // it for as long as the scene lives.
  ui::MapViewState view_state_;
};

}  // namespace sts::scenes

#endif  // STS_SCENES_LEVEL_MAP_SCENE_H_
