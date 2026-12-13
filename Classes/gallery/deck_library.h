// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_GALLERY_DECK_LIBRARY_H_
#define STS_GALLERY_DECK_LIBRARY_H_

#include <string>
#include <vector>

namespace sts::gallery {

// One deck of the gallery. Card ids point into CardCatalog; a deck lists one
// id per copy, so five strikes are five "strike" entries. Preset decks are
// built in, custom decks are loaded from disk by DeckLibrary.
struct DeckEntry {
  int id = 0;
  std::string name;
  std::string description;
  std::vector<std::string> card_ids;
};

// The four built-in decks, one per hero. Read-only.
const std::vector<DeckEntry>& PresetDecks();

// The custom decks made in the deck editor. They are read from disk on first
// use and written back by the session; the text format is a list of
// `key=value` lines (see Serialize()).
class DeckLibrary {
 public:
  // An empty library.
  DeckLibrary() = default;

  const std::vector<DeckEntry>& custom_decks() const { return custom_decks_; }

  // Adds a deck with a fresh id. Returns false, changing nothing, when the
  // name is empty or the deck has no cards.
  bool AddDeck(std::string name, std::vector<std::string> card_ids);

  // Replaces the name and cards of the custom deck with `id`, keeping its id
  // and description. Returns false, changing nothing, when no such deck
  // exists, the name is empty or the deck has no cards.
  bool UpdateDeck(int id, std::string name, std::vector<std::string> card_ids);

  // Removes the custom deck with `id`. Returns false when no such deck
  // exists. Ids are not reused, so other decks keep their ids.
  bool RemoveDeck(int id);

  std::string Serialize() const;
  // Replaces `*out` with the decks in `text`. Returns false, leaving `*out`
  // untouched, when the text is not a valid library.
  static bool Parse(const std::string& text, DeckLibrary* out);

 private:
  std::vector<DeckEntry> custom_decks_;
  int next_id_ = 1;
};

}  // namespace sts::gallery

#endif  // STS_GALLERY_DECK_LIBRARY_H_
