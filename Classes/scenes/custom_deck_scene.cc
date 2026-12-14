// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/custom_deck_scene.h"

#include <cstddef>
#include <new>
#include <string>
#include <utility>
#include <vector>

#include "cocos2d.h"
#include "gallery/card_catalog.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/card_view.h"
#include "ui/scene_widgets.h"
#include "ui/text_input.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr int kMaxCards = 20;

constexpr std::size_t kColumns = 9;
constexpr float kFirstColumnX = 120.0f;
constexpr float kColumnStep = 130.0f;
constexpr float kFirstRowY = 460.0f;
constexpr float kRowStep = 180.0f;

std::string Trim(const std::string& text) {
  const std::size_t begin = text.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) {
    return "";
  }
  const std::size_t end = text.find_last_not_of(" \t\r\n");
  return text.substr(begin, end - begin + 1);
}

}  // namespace

CustomDeckScene* CustomDeckScene::Create() {
  auto* scene = new (std::nothrow) CustomDeckScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool CustomDeckScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  const auto& entries = gallery::CardCatalog::Default().entries();
  counts_.assign(entries.size(), 0);

  // The deck page asks for an edit by setting the session id; consume it so
  // that a later visit without a request starts from an empty deck.
  editing_id_ = EditingDeckId();
  SetEditingDeckId(-1);
  if (editing_id_ >= 0) {
    const gallery::DeckEntry* deck = nullptr;
    for (const gallery::DeckEntry& candidate : Decks().custom_decks()) {
      if (candidate.id == editing_id_) {
        deck = &candidate;
        break;
      }
    }
    if (deck == nullptr) {
      editing_id_ = -1;
      error_ = "这个卡组已不存在";
    } else {
      name_ = deck->name;
      int loaded = 0;
      int skipped = 0;
      for (const std::string& card_id : deck->card_ids) {
        if (loaded >= kMaxCards) {
          ++skipped;
          continue;
        }
        bool found = false;
        for (std::size_t i = 0; i < entries.size(); ++i) {
          if (entries[i].id == card_id) {
            ++counts_[i];
            ++loaded;
            found = true;
            break;
          }
        }
        if (!found) {
          ++skipped;
        }
      }
      if (skipped > 0) {
        error_ = "有 " + std::to_string(skipped) +
                 " 张牌无法载入，保存后会移除";
      }
    }
  }

  ui::AddBackground(this);
  ui::AddHeading(this, editing_id_ >= 0 ? "编辑自定义卡组" : "新建自定义卡组");
  ui::AddSizedButton(this, "取消", cocos2d::Size(180.0f, 52.0f),
                     cocos2d::Vec2(120.0f, 670.0f),
                     []() { GoTo(SceneId::kDecks); }, 24.0f);
  ui::AddSizedButton(this, "保存", cocos2d::Size(180.0f, 52.0f),
                     cocos2d::Vec2(1160.0f, 670.0f),
                     [this]() { Save(); }, 24.0f);
  Rebuild();
  return true;
}

void CustomDeckScene::Rebuild() {
  input_ = nullptr;
  if (content_ != nullptr) {
    content_->removeFromParent();
  }
  content_ = cocos2d::Node::create();
  addChild(content_);

  const auto& entries = gallery::CardCatalog::Default().entries();
  if (counts_.size() != entries.size()) {
    counts_.resize(entries.size(), 0);
  }

  ui::AddLeftLabel(content_, "卡组名称", 24.0f, ui::MutedTextColor(),
                   cocos2d::Vec2(120.0f, 610.0f));
  input_ = ui::TextInput::Create(
      cocos2d::Size(520.0f, 44.0f), name_, "输入卡组名称", 20, false,
      [this](const std::string& text) { name_ = text; });
  if (input_ != nullptr) {
    input_->setPosition(640.0f, 610.0f);
    content_->addChild(input_);
  } else {
    error_ = "无法创建名称输入框";
  }

  auto* total = ui::AddLabel(
      content_,
      "已选 " + std::to_string(TotalCards()) + "/" +
          std::to_string(kMaxCards) + " 张",
      22.0f, ui::TextColor(), cocos2d::Vec2(1160.0f, 610.0f));
  if (total != nullptr) {
    total->setAnchorPoint(cocos2d::Vec2(1.0f, 0.5f));
  }

  if (!error_.empty()) {
    ui::AddLabel(content_, error_, 22.0f, ui::WarningColor(),
                 cocos2d::Vec2(640.0f, 570.0f));
  } else {
    ui::AddLeftLabel(
        content_,
        editing_id_ >= 0 ? "点卡牌添加，点「−」移除；保存后更新原卡组"
                         : "点卡牌添加，点「−」移除",
        18.0f, ui::MutedTextColor(), cocos2d::Vec2(120.0f, 570.0f));
  }

  for (std::size_t i = 0; i < entries.size(); ++i) {
    const gallery::CardEntry& entry = entries[i];
    const float x =
        kFirstColumnX + kColumnStep * static_cast<float>(i % kColumns);
    const float y =
        kFirstRowY - kRowStep * static_cast<float>(i / kColumns);
    const bool picked = counts_[i] > 0;
    auto* view = ui::CardView::Create(
        entry.name, entry.cost, entry.kind, entry.description, true, picked,
        [this, i]() {
          CaptureName();
          if (TotalCards() >= kMaxCards) {
            error_ = "最多只能选择 " + std::to_string(kMaxCards) + " 张牌";
          } else {
            ++counts_[i];
            error_.clear();
          }
          RequestRebuild();
        });
    if (view == nullptr) {
      continue;
    }
    view->setPosition(x, y);
    content_->addChild(view);

    if (picked) {
      auto* badge = cocos2d::Label::createWithTTF(
          "×" + std::to_string(counts_[i]), ui::kFontPath, 22.0f);
      if (badge != nullptr) {
        badge->setTextColor(ui::EnergyColor());
        badge->setPosition(ui::kCardWidth - 57.0f,
                           ui::kCardHeight - 18.0f);
        view->addChild(badge, 2);
      }
      ui::AddSizedButton(view, "−", cocos2d::Size(24.0f, 24.0f),
                         cocos2d::Vec2(ui::kCardWidth - 15.0f,
                                       ui::kCardHeight - 18.0f),
                         [this, i]() {
                           CaptureName();
                           if (counts_[i] > 0) {
                             --counts_[i];
                           }
                           error_.clear();
                           RequestRebuild();
                         },
                         18.0f);
    }
  }
}

void CustomDeckScene::CaptureName() {
  if (input_ != nullptr) {
    name_ = input_->text();
  }
}

int CustomDeckScene::TotalCards() const {
  int total = 0;
  for (int count : counts_) {
    total += count;
  }
  return total;
}

void CustomDeckScene::Save() {
  CaptureName();
  const std::string name = Trim(name_);
  if (name.empty()) {
    error_ = "请先填写卡组名称";
    RequestRebuild();
    return;
  }

  std::vector<std::string> card_ids;
  const auto& entries = gallery::CardCatalog::Default().entries();
  for (std::size_t i = 0; i < entries.size() && i < counts_.size(); ++i) {
    for (int copy = 0; copy < counts_[i]; ++copy) {
      card_ids.push_back(entries[i].id);
    }
  }
  if (card_ids.empty()) {
    error_ = "至少选择 1 张牌";
    RequestRebuild();
    return;
  }

  const bool saved =
      editing_id_ >= 0
          ? Decks().UpdateDeck(editing_id_, name, std::move(card_ids))
          : Decks().AddDeck(name, std::move(card_ids));
  if (!saved) {
    error_ = editing_id_ >= 0 ? "无法更新这个卡组" : "无法保存这个卡组";
    RequestRebuild();
    return;
  }
  SaveDecks();
  GoTo(SceneId::kDecks);
}

}  // namespace sts::scenes
