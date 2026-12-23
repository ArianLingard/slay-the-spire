// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_SESSION_H_
#define STS_SCENES_SESSION_H_

#include <memory>

#include "gallery/deck_library.h"
#include "run/hero_roster.h"
#include "sandbox/map_library.h"

namespace sts::coop {
class Room;
}

namespace sts::scenes {

// State that outlives a single scene and is not part of a run: the hero
// chosen on the character screen, the sandbox's maps, the gallery's custom
// decks, and what the map and level editors are currently editing.

// The hero picked on the character select screen. A preset hero is stored as
// its template; a custom hero keeps its own name, stats and cards.
const run::HeroTemplate& SelectedHero();
void SetSelectedHero(const run::HeroTemplate& hero);

// The preset slot picked on the character select screen (0-based, -1 for a
// custom hero). Kept alongside SelectedHero() for code that only needs the
// slot.
int SelectedHeroSlot();
void SetSelectedHeroSlot(int slot);

// The sandbox maps. They are read from disk on first use (a fresh install
// gets the base map) and written back by SaveMaps().
sandbox::MapLibrary& Maps();
// Writes the maps to disk. A failure is logged and otherwise ignored; the
// maps stay usable for this session.
void SaveMaps();

// The custom decks of the card gallery. They are read from disk on first use
// and written back by SaveDecks().
gallery::DeckLibrary& Decks();
// Writes the custom decks to disk. A failure is logged and otherwise
// ignored; the decks stay usable for this session.
void SaveDecks();

// The custom deck that the deck editor should change, or -1 to create a new
// deck. The editor takes the value when it opens and resets it to -1, so a
// later visit to the editor creates a deck unless it is set again.
int EditingDeckId();
void SetEditingDeckId(int id);

struct EditorTarget {
  int map_id = -1;
  int node_id = -1;
};

// What the map editor and the level editor show. Plain data; the scenes
// check that the ids still exist.
EditorTarget& Editing();

// 正在进行的联机房间。MultiplayerScene 设置它；联机的地图选择与关卡地图
// 场景（单机 MapSelectScene / LevelMapScene 的联机入口）通过它读写对局并
// 继续轮询网络。
std::shared_ptr<coop::Room> ActiveCoopRoom();
void SetActiveCoopRoom(std::shared_ptr<coop::Room> room);

}  // namespace sts::scenes

#endif  // STS_SCENES_SESSION_H_
