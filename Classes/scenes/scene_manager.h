// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_SCENES_SCENE_MANAGER_H_
#define STS_SCENES_SCENE_MANAGER_H_

#include <memory>

#include "cocos2d.h"
#include "run/hero_roster.h"

namespace sts::run {
class Run;
}  // namespace sts::run

namespace sts::sandbox {
class MapDef;
}  // namespace sts::sandbox

namespace sts::scenes {

// Every top-level screen of the game.
enum class SceneId {
  kMainMenu,
  kSinglePlayer,
  kCharacterSelect,  // Pick the hero.
  kCustomHero,       // Build a custom hero and choose its deck.
  kMapSelect,        // Pick the sandbox map to play.
  kLevelMap,         // The map of the running run.
  kGame,             // A battle.
  kShop,             // The shop of a rest point.
  kSandbox,          // The list of sandbox maps.
  kMapEditor,        // One map's levels and connections.
  kNodeEditor,       // One level's settings.
  kEnemyGallery,
  kCardGallery,      // Every card, read-only.
  kRelicGallery,     // Every relic, read-only.
  kDecks,            // The preset and custom decks.
  kCustomDeck,       // Build or edit a custom deck from the gallery.
  kSettings,
  kMultiplayer,
};

// Returns a new autoreleased scene for `id`. Never returns nullptr for a
// valid `id`.
cocos2d::Scene* CreateScene(SceneId id);

// Replaces the running scene with the scene for `id`, using a short fade.
void GoTo(SceneId id);

// The playthrough shared by the level map and battle scenes; empty before the
// first run starts. It is reference counted because a scene can still be on
// screen (fading out, or running a button callback) when StartNewRun() replaces
// the run: a scene that keeps the returned pointer keeps its own run alive.
std::shared_ptr<run::Run> CurrentRun();
void SaveProgress(int pending = -1);

// Starts a fresh run on a copy of `map` with the hero in `hero_slot` and a
// random seed. Scenes that still hold the previous run keep it alive until
// they are destroyed.
void StartNewRun(int hero_slot, const sandbox::MapDef& map);

// Same, with a fully described hero (used for custom heroes).
void StartNewRun(const run::HeroTemplate& hero, const sandbox::MapDef& map);

// Ends the director loop, which closes the window.
void QuitGame();

}  // namespace sts::scenes

#endif  // STS_SCENES_SCENE_MANAGER_H_
