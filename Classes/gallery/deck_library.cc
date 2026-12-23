// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "gallery/deck_library.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace sts::gallery {

namespace {

constexpr char kHeader[] = "STS-DECKS 1";
constexpr char kCustomDescription[] = "玩家自建的卡组。";

// Values are kept on one line: backslash, newline and carriage return are
// written as \\, \n and \r.
std::string Escape(const std::string& text) {
  std::string out;
  for (char c : text) {
    switch (c) {
      case '\\':
        out += "\\\\";
        break;
      case '\n':
        out += "\\n";
        break;
      case '\r':
        out += "\\r";
        break;
      default:
        out += c;
    }
  }
  return out;
}

std::string Unescape(const std::string& text) {
  std::string out;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '\\' && i + 1 < text.size()) {
      ++i;
      out += text[i] == 'n' ? '\n' : text[i] == 'r' ? '\r' : text[i];
    } else {
      out += text[i];
    }
  }
  return out;
}

bool ParseInt(const std::string& text, int* value) {
  if (text.empty()) {
    return false;
  }
  char* end = nullptr;
  const long parsed = std::strtol(text.c_str(), &end, 10);
  if (end == nullptr || *end != '\0') {
    return false;
  }
  *value = static_cast<int>(parsed);
  return true;
}

std::vector<std::string> SplitLines(const std::string& text) {
  std::vector<std::string> lines;
  std::string line;
  for (char c : text) {
    if (c == '\n') {
      lines.push_back(line);
      line.clear();
    } else if (c != '\r') {
      line += c;
    }
  }
  if (!line.empty()) {
    lines.push_back(line);
  }
  return lines;
}

void AddLine(std::string* out, const char* key, const std::string& value) {
  *out += key;
  *out += '=';
  *out += Escape(value);
  *out += '\n';
}

}  // namespace

const std::vector<DeckEntry>& PresetDecks() {
  // Allocated once and never freed, so no static destructor runs.
  static const auto* decks = new std::vector<DeckEntry>({
      {1, "战士", "均衡的近战英雄，用劈砍和重击压制敌人。",
       {"strike", "strike", "strike", "strike", "defend", "defend",
        "defend", "defend", "cleave", "heavy_blade"}},
      {2, "护卫", "以格挡、盾击和急救稳住战线。",
       {"strike", "strike", "strike", "strike", "defend", "defend",
        "defend", "defend", "shield_bash", "first_aid"}},
      {3, "武者", "以七伤拳和自在极意正面迎敌，靠气沉丹田蓄力。",
       {"strike", "strike", "strike", "strike", "strike", "defend",
        "defend", "defend", "seven_wounds", "ultra_instinct"}},
      {4, "法师", "以冰冻、灼烧和雷击控制全场。",
       {"strike", "strike", "strike", "defend", "defend", "defend",
        "defend", "frost", "spark", "lightning"}},
      {5, "猎人", "用巫毒消耗敌人，靠茹毛饮血边打边回。",
       {"strike", "strike", "strike", "strike", "defend", "defend",
        "defend", "defend", "poisoned_blade", "blood_feast"}},
  });
  return *decks;
}

bool DeckLibrary::AddDeck(std::string name, std::vector<std::string> card_ids) {
  if (name.empty() || card_ids.empty()) {
    return false;
  }
  DeckEntry deck;
  deck.id = next_id_++;
  deck.name = std::move(name);
  deck.description = kCustomDescription;
  deck.card_ids = std::move(card_ids);
  custom_decks_.push_back(std::move(deck));
  return true;
}

bool DeckLibrary::UpdateDeck(int id, std::string name,
                             std::vector<std::string> card_ids) {
  if (name.empty() || card_ids.empty()) {
    return false;
  }
  const auto it = std::find_if(
      custom_decks_.begin(), custom_decks_.end(),
      [id](const DeckEntry& deck) { return deck.id == id; });
  if (it == custom_decks_.end()) {
    return false;
  }
  it->name = std::move(name);
  it->card_ids = std::move(card_ids);
  return true;
}

bool DeckLibrary::RemoveDeck(int id) {
  const auto it = std::find_if(
      custom_decks_.begin(), custom_decks_.end(),
      [id](const DeckEntry& deck) { return deck.id == id; });
  if (it == custom_decks_.end()) {
    return false;
  }
  custom_decks_.erase(it);
  return true;
}

std::string DeckLibrary::Serialize() const {
  std::string out = std::string(kHeader) + "\n";
  for (const DeckEntry& deck : custom_decks_) {
    AddLine(&out, "deck", std::to_string(deck.id));
    AddLine(&out, "name", deck.name);
    for (const std::string& card_id : deck.card_ids) {
      AddLine(&out, "card", card_id);
    }
  }
  return out;
}

bool DeckLibrary::Parse(const std::string& text, DeckLibrary* out) {
  const std::vector<std::string> lines = SplitLines(text);
  if (lines.empty() || lines.front() != kHeader) {
    return false;
  }

  DeckLibrary result;
  bool have_deck = false;
  DeckEntry current;
  int max_id = 0;

  auto finish_deck = [&]() {
    if (!have_deck) {
      return true;
    }
    if (current.name.empty() || current.card_ids.empty()) {
      return false;
    }
    current.description = kCustomDescription;
    max_id = std::max(max_id, current.id);
    result.custom_decks_.push_back(std::move(current));
    have_deck = false;
    return true;
  };

  for (std::size_t i = 1; i < lines.size(); ++i) {
    const std::size_t eq = lines[i].find('=');
    if (eq == std::string::npos) {
      return false;
    }
    const std::string key = lines[i].substr(0, eq);
    const std::string value = Unescape(lines[i].substr(eq + 1));

    if (key == "deck") {
      int number = 0;
      if (!finish_deck() || !ParseInt(value, &number) || number <= 0) {
        return false;
      }
      current = DeckEntry();
      current.id = number;
      have_deck = true;
    } else if (!have_deck) {
      return false;
    } else if (key == "name") {
      current.name = value;
    } else if (key == "card") {
      if (value.empty()) {
        return false;
      }
      current.card_ids.push_back(value);
    }
    // Unknown keys are ignored so newer files still load.
  }
  if (!finish_deck()) {
    return false;
  }
  result.next_id_ = max_id + 1;
  *out = std::move(result);
  return true;
}

}  // namespace sts::gallery
