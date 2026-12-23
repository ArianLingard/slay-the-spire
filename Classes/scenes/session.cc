// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/session.h"

#include <string>

#include "cocos2d.h"
#include "scenes/lan_room.h"

namespace sts::scenes {

namespace {

constexpr char kMapsFileName[] = "sandbox_maps.txt";
constexpr char kDecksFileName[] = "deck_library.txt";

int g_selected_hero_slot = 0;
int g_editing_deck_id = -1;
EditorTarget g_editing;

// Allocated once and never freed, so no static destructor runs.
run::HeroTemplate& SelectedHeroHolder() {
  static auto* hero = new run::HeroTemplate(run::HeroForSlot(0));
  return *hero;
}

std::string MapsPath() {
  return cocos2d::FileUtils::getInstance()->getWritablePath() + kMapsFileName;
}

std::string DecksPath() {
  return cocos2d::FileUtils::getInstance()->getWritablePath() + kDecksFileName;
}

sandbox::MapLibrary LoadMaps() {
  cocos2d::FileUtils* files = cocos2d::FileUtils::getInstance();
  const std::string path = MapsPath();
  if (files->isFileExist(path)) {
    sandbox::MapLibrary library;
    if (sandbox::MapLibrary::Parse(files->getStringFromFile(path), &library)) {
      return library;
    }
    CCLOG("Could not read %s; starting from the base map.", path.c_str());
  }
  return sandbox::MapLibrary::CreateDefault();
}

std::shared_ptr<coop::Room>& ActiveRoomHolder() {
  static auto* room = new std::shared_ptr<coop::Room>();
  return *room;
}

gallery::DeckLibrary LoadDecks() {
  cocos2d::FileUtils* files = cocos2d::FileUtils::getInstance();
  const std::string path = DecksPath();
  if (files->isFileExist(path)) {
    gallery::DeckLibrary library;
    if (gallery::DeckLibrary::Parse(files->getStringFromFile(path), &library)) {
      return library;
    }
    CCLOG("Could not read %s; starting without custom decks.", path.c_str());
  }
  return gallery::DeckLibrary();
}

}  // namespace

const run::HeroTemplate& SelectedHero() { return SelectedHeroHolder(); }

void SetSelectedHero(const run::HeroTemplate& hero) {
  g_selected_hero_slot = -1;
  SelectedHeroHolder() = hero;
}

int SelectedHeroSlot() { return g_selected_hero_slot; }

void SetSelectedHeroSlot(int slot) {
  g_selected_hero_slot = slot;
  SelectedHeroHolder() = run::HeroForSlot(slot);
}

std::shared_ptr<coop::Room> ActiveCoopRoom() {
  return ActiveRoomHolder();
}

void SetActiveCoopRoom(std::shared_ptr<coop::Room> room) {
  ActiveRoomHolder() = std::move(room);
}

sandbox::MapLibrary& Maps() {
  // Allocated once and never freed, so no static destructor runs.
  static sandbox::MapLibrary* library =
      new sandbox::MapLibrary(LoadMaps());
  return *library;
}

void SaveMaps() {
  const std::string path = MapsPath();
  if (!cocos2d::FileUtils::getInstance()->writeStringToFile(
          Maps().Serialize(), path)) {
    CCLOG("Could not write %s.", path.c_str());
  }
}

gallery::DeckLibrary& Decks() {
  // Allocated once and never freed, so no static destructor runs.
  static gallery::DeckLibrary* library = new gallery::DeckLibrary(LoadDecks());
  return *library;
}

void SaveDecks() {
  const std::string path = DecksPath();
  if (!cocos2d::FileUtils::getInstance()->writeStringToFile(
          Decks().Serialize(), path)) {
    CCLOG("Could not write %s.", path.c_str());
  }
}

int EditingDeckId() { return g_editing_deck_id; }

void SetEditingDeckId(int id) { g_editing_deck_id = id; }

EditorTarget& Editing() { return g_editing; }

}  // namespace sts::scenes
