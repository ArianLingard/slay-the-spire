// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifndef STS_UI_TEXT_INPUT_H_
#define STS_UI_TEXT_INPUT_H_

#include <cstddef>
#include <functional>
#include <string>

#include "cocos2d.h"

namespace sts::ui {

// A box the player can click and type into. Clicking inside the box starts
// editing (a bar shows the text cursor position); clicking anywhere else, or
// pressing Enter, ends the edit. `on_commit` then receives the text, whether
// or not it changed. Text longer than `max_chars` characters is refused, and
// line breaks cannot be typed.
//
// A multi-line box wraps long text inside its fixed size; a single-line box
// does not wrap, so keep its limit small enough to fit.
class TextInput : public cocos2d::Node, private cocos2d::TextFieldDelegate {
 public:
  // Returns an autoreleased box, or nullptr on failure. The anchor is the
  // center of the box. `on_commit` may be empty.
  static TextInput* Create(const cocos2d::Size& size, const std::string& text,
                           const std::string& placeholder,
                           std::size_t max_chars, bool multiline,
                           std::function<void(const std::string&)> on_commit);

  TextInput(const TextInput&) = delete;
  TextInput& operator=(const TextInput&) = delete;

  const std::string& text() const;
  bool editing() const { return editing_; }

 private:
  TextInput() = default;

  bool Init(const cocos2d::Size& size, const std::string& text,
            const std::string& placeholder, std::size_t max_chars,
            bool multiline,
            std::function<void(const std::string&)> on_commit);
  void BeginEdit();
  void EndEdit();
  void Redraw();
  bool ContainsWorldPoint(const cocos2d::Vec2& world_point) const;

  // cocos2d::TextFieldDelegate: refuses text beyond the limit and line
  // breaks (Enter ends the edit instead).
  bool onTextFieldInsertText(cocos2d::TextFieldTTF* sender, const char* text,
                             size_t length) override;

  cocos2d::DrawNode* background_ = nullptr;  // Owned by this node's children.
  cocos2d::TextFieldTTF* field_ = nullptr;   // Owned by this node's children.
  std::function<void(const std::string&)> on_commit_;
  std::size_t max_chars_ = 0;
  bool editing_ = false;
};

}  // namespace sts::ui

#endif  // STS_UI_TEXT_INPUT_H_
