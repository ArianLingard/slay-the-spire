// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "ui/text_input.h"

#include <new>
#include <string>
#include <utility>

#include "cocos2d.h"
#include "ui/ui_theme.h"

namespace sts::ui {

namespace {

constexpr float kPadding = 10.0f;
constexpr float kFontSize = 24.0f;

}  // namespace

TextInput* TextInput::Create(
    const cocos2d::Size& size, const std::string& text,
    const std::string& placeholder, std::size_t max_chars, bool multiline,
    std::function<void(const std::string&)> on_commit) {
  auto* input = new (std::nothrow) TextInput();
  if (input != nullptr &&
      input->Init(size, text, placeholder, max_chars, multiline,
                  std::move(on_commit))) {
    input->autorelease();
    return input;
  }
  delete input;
  return nullptr;
}

bool TextInput::Init(const cocos2d::Size& size, const std::string& text,
                     const std::string& placeholder, std::size_t max_chars,
                     bool multiline,
                     std::function<void(const std::string&)> on_commit) {
  if (!cocos2d::Node::init()) {
    return false;
  }
  on_commit_ = std::move(on_commit);
  max_chars_ = max_chars;
  setContentSize(size);
  setAnchorPoint(cocos2d::Vec2(0.5f, 0.5f));

  background_ = cocos2d::DrawNode::create();
  addChild(background_);

  if (multiline) {
    field_ = cocos2d::TextFieldTTF::textFieldWithPlaceHolder(
        placeholder,
        cocos2d::Size(size.width - 2 * kPadding, size.height - 2 * kPadding),
        cocos2d::TextHAlignment::LEFT, kFontPath, kFontSize);
  } else {
    field_ = cocos2d::TextFieldTTF::textFieldWithPlaceHolder(
        placeholder, kFontPath, kFontSize);
  }
  if (field_ == nullptr) {
    return false;
  }
  field_->setDelegate(this);
  field_->setTextColor(TextColor());
  field_->setColorSpaceHolder(MutedTextColor());
  if (multiline) {
    field_->setAnchorPoint(cocos2d::Vec2(0.0f, 1.0f));
    field_->setPosition(kPadding, size.height - kPadding);
    field_->setVerticalAlignment(cocos2d::TextVAlignment::TOP);
  } else {
    field_->setAnchorPoint(cocos2d::Vec2(0.0f, 0.5f));
    field_->setPosition(kPadding, size.height / 2.0f);
  }
  field_->setString(text);
  addChild(field_, 1);
  Redraw();

  auto* touch = cocos2d::EventListenerTouchOneByOne::create();
  touch->setSwallowTouches(false);
  touch->onTouchBegan = [this](cocos2d::Touch* t, cocos2d::Event*) {
    if (!isVisible()) {
      return false;
    }
    if (ContainsWorldPoint(t->getLocation())) {
      BeginEdit();
    } else if (editing_) {
      EndEdit();
    }
    return false;  // Never claim the touch; buttons below still get it.
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(touch, this);

  auto* keyboard = cocos2d::EventListenerKeyboard::create();
  keyboard->onKeyPressed = [this](cocos2d::EventKeyboard::KeyCode key,
                                  cocos2d::Event*) {
    if (editing_ && (key == cocos2d::EventKeyboard::KeyCode::KEY_ENTER ||
                     key == cocos2d::EventKeyboard::KeyCode::KEY_KP_ENTER ||
                     key == cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE)) {
      EndEdit();
    }
  };
  _eventDispatcher->addEventListenerWithSceneGraphPriority(keyboard, this);
  return true;
}

const std::string& TextInput::text() const { return field_->getString(); }

void TextInput::BeginEdit() {
  if (editing_) {
    return;
  }
  editing_ = true;
  field_->setCursorEnabled(true);
  field_->attachWithIME();
  Redraw();
}

void TextInput::EndEdit() {
  if (!editing_) {
    return;
  }
  editing_ = false;
  field_->detachWithIME();
  field_->setCursorEnabled(false);
  Redraw();
  if (on_commit_) {
    // Copy first: the callback may rebuild the scene and destroy this box.
    const std::string value = field_->getString();
    const auto callback = on_commit_;
    callback(value);
  }
}

void TextInput::Redraw() {
  const cocos2d::Size size = getContentSize();
  background_->clear();
  background_->drawSolidRect(cocos2d::Vec2::ZERO,
                             cocos2d::Vec2(size.width, size.height),
                             cocos2d::Color4F(editing_
                                                  ? ButtonHoverColor()
                                                  : ButtonDisabledColor()));
  background_->drawRect(cocos2d::Vec2::ZERO,
                        cocos2d::Vec2(size.width, size.height),
                        cocos2d::Color4F(editing_ ? TitleColor()
                                                  : MutedTextColor()));
}

bool TextInput::ContainsWorldPoint(const cocos2d::Vec2& world_point) const {
  const cocos2d::Vec2 local = convertToNodeSpace(world_point);
  const cocos2d::Size size = getContentSize();
  return cocos2d::Rect(0.0f, 0.0f, size.width, size.height)
      .containsPoint(local);
}

bool TextInput::onTextFieldInsertText(cocos2d::TextFieldTTF* sender,
                                      const char* text, size_t length) {
  for (size_t i = 0; i < length; ++i) {
    if (text[i] == '\n' || text[i] == '\r') {
      EndEdit();
      return true;  // Refuse the line break.
    }
  }
  return sender->getCharCount() >= max_chars_;  // True refuses the text.
}

}  // namespace sts::ui
