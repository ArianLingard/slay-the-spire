// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/custom_hero_scene.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <new>
#include <string>
#include <utility>

#include "cocos2d.h"
#include "run/hero_roster.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/scene_widgets.h"
#include "ui/scroll_area.h"
#include "ui/text_input.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr int kMinHp = 20;
constexpr int kMaxHp = 200;
constexpr int kHpStep = 10;
constexpr int kMinEnergy = 1;
constexpr int kMaxEnergy = 5;
constexpr int kEnergyStep = 1;

constexpr float kScrollX = 120.0f;
constexpr float kScrollY = 146.0f;
constexpr float kScrollWidth = 1040.0f;
constexpr float kScrollHeight = 200.0f;

constexpr float kRowX = 10.0f;
constexpr float kRowWidth = 1000.0f;
constexpr float kRowHeight = 64.0f;
constexpr float kRowStep = 76.0f;
constexpr float kTopGap = 12.0f;
// Leave room for the delete button of custom decks on the right of a row.
constexpr float kRowTextRight = 850.0f;
constexpr float kDeleteButtonWidth = 120.0f;
constexpr float kDeleteButtonHeight = 34.0f;

std::string Trim(const std::string& text) {
  const std::size_t begin = text.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) {
    return "";
  }
  const std::size_t end = text.find_last_not_of(" \t\r\n");
  return text.substr(begin, end - begin + 1);
}

// "标题  [-]  value  [+]" and returns the value label. `on_step` receives
// -1 or +1; the scene applies its own step size and limits.
cocos2d::Label* AddStepper(cocos2d::Node* parent, float y,
                           const std::string& title, int value,
                           std::function<void(int)> on_step) {
  ui::AddLeftLabel(parent, title, 24.0f, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, y));
  ui::AddSizedButton(parent, "-", cocos2d::Size(48.0f, 44.0f),
                     cocos2d::Vec2(500.0f, y),
                     [on_step]() { on_step(-1); }, 26.0f);
  cocos2d::Label* value_label =
      ui::AddLabel(parent, std::to_string(value), 26.0f, ui::TextColor(),
                   cocos2d::Vec2(640.0f, y));
  ui::AddSizedButton(parent, "+", cocos2d::Size(48.0f, 44.0f),
                     cocos2d::Vec2(780.0f, y),
                     [on_step]() { on_step(1); }, 26.0f);
  return value_label;
}

}  // namespace

CustomHeroScene* CustomHeroScene::Create() {
  auto* scene = new (std::nothrow) CustomHeroScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool CustomHeroScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  ui::AddHeading(this, "自定义英雄");
  ui::AddSizedButton(this, "返回", cocos2d::Size(180.0f, 52.0f),
                     cocos2d::Vec2(120.0f, 665.0f),
                     []() { GoTo(SceneId::kCharacterSelect); }, 24.0f);
  ui::AddLabel(this, "名称、属性与卡组会带入整局游戏", 22.0f,
               ui::MutedTextColor(), cocos2d::Vec2(640.0f, 622.0f));

  ui::AddLeftLabel(this, "英雄名称", 24.0f, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, 590.0f));
  name_input_ = ui::TextInput::Create(
      cocos2d::Size(520.0f, 44.0f), "", "输入英雄名称", 8, false,
      [](const std::string&) {});
  if (name_input_ != nullptr) {
    name_input_->setPosition(640.0f, 590.0f);
    addChild(name_input_);
  }

  ui::AddLeftLabel(this, "定位 / 能力", 24.0f, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, 532.0f));
  role_input_ = ui::TextInput::Create(
      cocos2d::Size(520.0f, 44.0f), "", "例如：高生命 / 反击", 24, false,
      [](const std::string&) {});
  if (role_input_ != nullptr) {
    role_input_->setPosition(640.0f, 532.0f);
    addChild(role_input_);
  }

  hp_value_ = AddStepper(this, 474.0f, "最大生命", hp_, [this](int direction) {
    ChangeHp(direction * kHpStep);
  });
  energy_value_ =
      AddStepper(this, 416.0f, "初始能量", energy_, [this](int direction) {
        ChangeEnergy(direction * kEnergyStep);
      });

  ui::AddLeftLabel(this, "初始卡组（预设或自定义）", 24.0f,
                   ui::MutedTextColor(), cocos2d::Vec2(120.0f, 366.0f));
  cocos2d::Label* deck_hint =
      ui::AddLabel(this, "自定义卡组来自「卡组图册」", 18.0f,
                   ui::MutedTextColor(), cocos2d::Vec2(1160.0f, 366.0f));
  if (deck_hint != nullptr) {
    deck_hint->setAnchorPoint(cocos2d::Vec2(1.0f, 0.5f));
  }

  selected_deck_ = 0;
  pending_delete_row_ = -1;
  deck_area_ =
      ui::ScrollArea::Create(cocos2d::Size(kScrollWidth, kScrollHeight));
  if (deck_area_ != nullptr) {
    deck_area_->setPosition(kScrollX, kScrollY);
    addChild(deck_area_);
  }
  RebuildDeckRows();

  summary_ = ui::AddLeftLabel(this, " ", 22.0f, ui::TextColor(),
                              cocos2d::Vec2(120.0f, 128.0f));
  error_ = ui::AddLeftLabel(this, " ", 20.0f, ui::WarningColor(),
                            cocos2d::Vec2(120.0f, 100.0f));
  ui::AddSizedButton(this, "下一步：选择地图", cocos2d::Size(300.0f, 56.0f),
                     cocos2d::Vec2(1000.0f, 56.0f), [this]() { Confirm(); },
                     24.0f);

  RefreshDeckRows();
  UpdateSummary();
  return true;
}

void CustomHeroScene::RebuildDeckRows() {
  decks_.clear();
  deck_is_custom_.clear();
  for (const gallery::DeckEntry& deck : gallery::PresetDecks()) {
    decks_.push_back(deck);
    deck_is_custom_.push_back(false);
  }
  for (const gallery::DeckEntry& deck : Decks().custom_decks()) {
    decks_.push_back(deck);
    deck_is_custom_.push_back(true);
  }
  if (selected_deck_ < 0 ||
      selected_deck_ >= static_cast<int>(decks_.size())) {
    selected_deck_ = 0;
  }

  deck_backgrounds_.clear();
  deck_marks_.clear();
  delete_buttons_.clear();
  if (deck_area_ == nullptr) {
    return;
  }
  deck_area_->content()->removeAllChildren();

  const float content_height =
      kTopGap * 2.0f + kRowHeight +
      (decks_.empty() ? 0.0f
                      : (static_cast<float>(decks_.size()) - 1.0f) * kRowStep);
  deck_area_->SetContentHeight(content_height);
  for (std::size_t i = 0; i < decks_.size(); ++i) {
    const float y = content_height - kTopGap - kRowHeight / 2.0f -
                    static_cast<float>(i) * kRowStep;
    AddDeckRow(deck_area_->content(), i, y);
  }
  RefreshDeckRows();
}

void CustomHeroScene::AddDeckRow(cocos2d::Node* content, std::size_t index,
                                 float y) {
  const gallery::DeckEntry& deck = decks_[index];
  auto* row = cocos2d::Node::create();
  if (row == nullptr) {
    return;
  }
  row->setContentSize(cocos2d::Size(kRowWidth, kRowHeight));
  row->setAnchorPoint(cocos2d::Vec2::ZERO);
  row->setPosition(kRowX, y);
  content->addChild(row);

  auto* background = cocos2d::DrawNode::create();
  if (background != nullptr) {
    row->addChild(background);
  }
  deck_backgrounds_.push_back(background);

  ui::AddLeftLabel(row, ui::Shorten(deck.name, 18), 24.0f, ui::TitleColor(),
                   cocos2d::Vec2(18.0f, 42.0f));
  cocos2d::Label* count =
      ui::AddLabel(row,
                   "共 " + std::to_string(deck.card_ids.size()) + " 张", 20.0f,
                   ui::MutedTextColor(),
                   cocos2d::Vec2(kRowTextRight, 42.0f));
  if (count != nullptr) {
    count->setAnchorPoint(cocos2d::Vec2(1.0f, 0.5f));
  }
  ui::AddLeftLabel(row, ui::Shorten(deck.description, 30), 18.0f,
                   ui::MutedTextColor(), cocos2d::Vec2(18.0f, 18.0f));
  cocos2d::Label* mark =
      ui::AddLabel(row, "已选择", 18.0f, ui::EnergyColor(),
                   cocos2d::Vec2(kRowTextRight, 18.0f));
  if (mark != nullptr) {
    mark->setAnchorPoint(cocos2d::Vec2(1.0f, 0.5f));
    mark->setVisible(false);
  }
  deck_marks_.push_back(mark);

  const bool custom =
      index < deck_is_custom_.size() && deck_is_custom_[index];
  if (custom) {
    const std::string deck_name = deck.name;
    ui::MenuButton* remove = ui::AddSizedButton(
        row,
        pending_delete_row_ == static_cast<int>(index) ? "确认删除？" : "删除",
        cocos2d::Size(kDeleteButtonWidth, kDeleteButtonHeight),
        cocos2d::Vec2(kRowWidth - 18.0f - kDeleteButtonWidth / 2.0f, 32.0f),
        [this, index, deck_name]() {
          if (pending_delete_row_ == static_cast<int>(index)) {
            DeleteDeck(static_cast<int>(index));
          } else {
            pending_delete_row_ = static_cast<int>(index);
            RefreshDeleteButtons();
            SetMessage("再次点击「确认删除？」按钮删除卡组「" + deck_name + "」",
                       true);
          }
        },
        18.0f);
    delete_buttons_.push_back(remove);
  } else {
    delete_buttons_.push_back(nullptr);
  }

  auto contains = [row, custom](const cocos2d::Vec2& world_point) {
    const cocos2d::Vec2 local = row->convertToNodeSpace(world_point);
    const cocos2d::Rect bounds(0.0f, 0.0f, kRowWidth, kRowHeight);
    if (!row->isVisible() || !bounds.containsPoint(local) ||
        ui::ScrollArea::IsClippedOut(row, world_point)) {
      return false;
    }
    if (custom) {
      const cocos2d::Rect remove_bounds(
          kRowWidth - 18.0f - kDeleteButtonWidth,
          (kRowHeight - kDeleteButtonHeight) / 2.0f, kDeleteButtonWidth,
          kDeleteButtonHeight);
      if (remove_bounds.containsPoint(local)) {
        return false;
      }
    }
    return true;
  };
  auto* touch = cocos2d::EventListenerTouchOneByOne::create();
  touch->setSwallowTouches(true);
  touch->onTouchBegan = [contains](cocos2d::Touch* t, cocos2d::Event*) {
    return contains(t->getLocation());
  };
  touch->onTouchEnded = [this, index, contains](cocos2d::Touch* t,
                                              cocos2d::Event*) {
    if (contains(t->getLocation())) {
      pending_delete_row_ = -1;
      RefreshDeleteButtons();
      selected_deck_ = static_cast<int>(index);
      RefreshDeckRows();
      UpdateSummary();
      SetMessage("", false);
    }
  };
  cocos2d::Director::getInstance()
      ->getEventDispatcher()
      ->addEventListenerWithSceneGraphPriority(touch, row);
}

void CustomHeroScene::DeleteDeck(int index) {
  if (index < 0 || index >= static_cast<int>(decks_.size()) ||
      index >= static_cast<int>(deck_is_custom_.size()) ||
      !deck_is_custom_[index]) {
    return;
  }
  const std::string name = decks_[index].name;
  const int id = decks_[index].id;
  if (!Decks().RemoveDeck(id)) {
    pending_delete_row_ = -1;
    RefreshDeleteButtons();
    SetMessage("删除失败：这个卡组已经不存在", true);
    return;
  }
  SaveDecks();

  if (selected_deck_ == index) {
    selected_deck_ = 0;
  } else if (selected_deck_ > index) {
    --selected_deck_;
  }
  pending_delete_row_ = -1;
  RebuildDeckRows();
  UpdateSummary();
  SetMessage("已删除卡组「" + name + "」", false);
}

void CustomHeroScene::RefreshDeleteButtons() {
  for (std::size_t i = 0; i < delete_buttons_.size(); ++i) {
    if (delete_buttons_[i] != nullptr) {
      delete_buttons_[i]->SetText(
          pending_delete_row_ == static_cast<int>(i) ? "确认删除？" : "删除");
    }
  }
}

void CustomHeroScene::RefreshDeckRows() {
  for (std::size_t i = 0; i < deck_backgrounds_.size(); ++i) {
    cocos2d::DrawNode* background = deck_backgrounds_[i];
    if (background == nullptr) {
      continue;
    }
    const bool selected = static_cast<int>(i) == selected_deck_;
    background->clear();
    background->drawSolidRect(
        cocos2d::Vec2::ZERO, cocos2d::Vec2(kRowWidth, kRowHeight),
        cocos2d::Color4F(selected ? ui::ButtonHoverColor()
                                  : ui::ButtonColor()));
    background->drawRect(
        cocos2d::Vec2::ZERO, cocos2d::Vec2(kRowWidth, kRowHeight),
        cocos2d::Color4F(selected ? ui::TitleColor()
                                  : ui::ButtonBorderColor()));
    if (i < deck_marks_.size() && deck_marks_[i] != nullptr) {
      deck_marks_[i]->setVisible(selected);
    }
  }
}

void CustomHeroScene::UpdateSummary() {
  if (summary_ == nullptr) {
    return;
  }
  if (selected_deck_ < 0 ||
      selected_deck_ >= static_cast<int>(decks_.size())) {
    summary_->setString("未选择卡组");
    return;
  }
  const gallery::DeckEntry& deck = decks_[selected_deck_];
  summary_->setString("已选卡组：" + deck.name + "（" +
                      std::to_string(deck.card_ids.size()) + " 张）");
}

void CustomHeroScene::SetMessage(const std::string& text, bool warning) {
  if (error_ == nullptr) {
    return;
  }
  error_->setTextColor(warning ? ui::WarningColor() : ui::MutedTextColor());
  error_->setString(text);
}

void CustomHeroScene::ChangeHp(int delta) {
  hp_ = std::clamp(hp_ + delta, kMinHp, kMaxHp);
  if (hp_value_ != nullptr) {
    hp_value_->setString(std::to_string(hp_));
  }
}

void CustomHeroScene::ChangeEnergy(int delta) {
  energy_ = std::clamp(energy_ + delta, kMinEnergy, kMaxEnergy);
  if (energy_value_ != nullptr) {
    energy_value_->setString(std::to_string(energy_));
  }
}

void CustomHeroScene::Confirm() {
  if (pending_delete_row_ >= 0) {
    pending_delete_row_ = -1;
    RefreshDeleteButtons();
  }
  const std::string name =
      name_input_ != nullptr ? Trim(name_input_->text()) : "";
  if (name.empty()) {
    SetMessage("请先填写英雄名称", true);
    return;
  }
  if (selected_deck_ < 0 ||
      selected_deck_ >= static_cast<int>(decks_.size())) {
    SetMessage("请选择一个初始卡组", true);
    return;
  }

  const gallery::DeckEntry& deck = decks_[selected_deck_];
  run::HeroTemplate hero;
  hero.name = name;
  const std::string role =
      role_input_ != nullptr ? Trim(role_input_->text()) : "";
  hero.role = role.empty() ? "自定义英雄" : role;
  hero.max_hp = hp_;
  hero.base_energy = energy_;
  hero.deck_id = deck.id;
  hero.card_ids = deck.card_ids;
  SetSelectedHero(hero);
  GoTo(SceneId::kMapSelect);
}

}  // namespace sts::scenes
