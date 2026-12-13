// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/node_editor_scene.h"

#include <cstddef>
#include <new>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "sandbox/enemy_catalog.h"
#include "sandbox/enemy_deck.h"
#include "scenes/scene_manager.h"
#include "scenes/session.h"
#include "ui/scene_widgets.h"
#include "ui/text_input.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

constexpr std::size_t kMaxEnemies = 4;
constexpr float kLabelX = 70.0f;
constexpr float kTemplateY = 520.0f;
constexpr float kPanelTop = 440.0f;
constexpr float kEnemyRowStepY = 58.0f;

// The display line of one catalog enemy, e.g. "史莱姆  生命 15".
std::string EnemyLine(const std::string& enemy_id) {
  const sandbox::EnemyEntry* entry =
      sandbox::EnemyCatalog::Default().Find(enemy_id);
  if (entry == nullptr) {
    return "（图册里没有：" + enemy_id + "）";
  }
  return entry->spec.name + "  生命 " + std::to_string(entry->spec.max_hp);
}

}  // namespace

NodeEditorScene* NodeEditorScene::Create() {
  auto* scene = new (std::nothrow) NodeEditorScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

sandbox::NodeDef* NodeEditorScene::node() {
  sandbox::MapDef* map = Maps().FindMutable(map_id_);
  return map == nullptr ? nullptr : map->FindMutable(node_id_);
}

bool NodeEditorScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  map_id_ = Editing().map_id;
  node_id_ = Editing().node_id;
  sandbox::NodeDef* current = node();
  if (current == nullptr) {
    return false;
  }

  ui::AddBackground(this);
  ui::AddLabel(this, "关卡节点设置", 40.0f, ui::TitleColor(),
               cocos2d::Vec2(300.0f, 670.0f));
  ui::AddSizedButton(this, "返回地图", cocos2d::Size(200.0f, 48.0f),
                     cocos2d::Vec2(1150.0f, 670.0f),
                     []() { GoTo(SceneId::kMapEditor); }, 24.0f);

  ui::AddLeftLabel(this, "关卡名称", 26.0f, ui::TitleColor(),
                   cocos2d::Vec2(kLabelX, 595.0f));
  auto* name_input = ui::TextInput::Create(
      cocos2d::Size(520.0f, 48.0f), current->title, "关卡名称", 16, false,
      [this](const std::string& value) {
        sandbox::NodeDef* edited = node();
        if (edited != nullptr) {
          edited->title = value.empty() ? "未命名关卡" : value;
          SaveMaps();
        }
      });
  if (name_input != nullptr) {
    name_input->setPosition(440.0f, 595.0f);
    addChild(name_input, 2);
  }
  ui::AddLabel(this, "所在层：第 " + std::to_string(current->layer) + " 层",
               ui::kBodyFontSize, ui::MutedTextColor(),
               cocos2d::Vec2(1010.0f, 595.0f));
  ui::AddLeftLabel(this, std::string("关卡类型：") +
                            sandbox::LevelTypeName(current->type),
                   26.0f, ui::TitleColor(), cocos2d::Vec2(kLabelX, kTemplateY));
  Rebuild();
  return true;
}

void NodeEditorScene::Rebuild() {
  if (picker_ != nullptr) {
    picker_->removeFromParent();
    picker_ = nullptr;
  }
  if (content_ != nullptr) {
    content_->removeFromParent();
  }
  content_ = cocos2d::Node::create();
  addChild(content_);

  sandbox::NodeDef* current = node();
  if (current == nullptr) {
    GoTo(SceneId::kMapEditor);
    return;
  }

  if (sandbox::IsBattleType(current->type)) {
    BuildBattlePanel(current);
  } else if (current->type == sandbox::LevelType::kChest) {
    BuildChestPanel(current);
  } else if (current->type == sandbox::LevelType::kShop) {
    ui::AddLabel(content_, "商店：无需进一步设置", ui::kBodyFontSize,
                 ui::MutedTextColor(), cocos2d::Vec2(640.0f, 380.0f));
  } else {
    BuildEventPanel(current);
  }
  if (!sandbox::IsBattleType(current->type)) {
    ui::AddLabel(content_, "提示：这种关卡暂未实现，游戏中会直接通过",
                 ui::kSmallFontSize, ui::MutedTextColor(),
                 cocos2d::Vec2(640.0f, 90.0f));
  }
}

void NodeEditorScene::BuildBattlePanel(sandbox::NodeDef* level) {
  ui::AddLeftLabel(content_, "敌人（来自敌人图册，最多 4 个）", 26.0f,
                   ui::TitleColor(), cocos2d::Vec2(kLabelX, kPanelTop));
  ui::AddSizedButton(content_, "套用敌人卡组", cocos2d::Size(240.0f, 44.0f),
                     cocos2d::Vec2(1040.0f, kPanelTop),
                     [this]() { ShowDeckPicker(); }, 22.0f);
  for (std::size_t i = 0; i < level->enemy_ids.size(); ++i) {
    const float y = kPanelTop - 60.0f - kEnemyRowStepY * static_cast<float>(i);
    const int index = static_cast<int>(i);
    ui::AddLeftLabel(
        content_, std::to_string(i + 1) + ". " + EnemyLine(level->enemy_ids[i]),
        ui::kBodyFontSize, ui::TextColor(),
        cocos2d::Vec2(kLabelX + 20.0f, y));
    ui::AddSizedButton(content_, "修改", cocos2d::Size(130.0f, 44.0f),
                       cocos2d::Vec2(640.0f, y),
                       [this, index]() { ShowEnemyPicker(index); }, 22.0f);
    ui::AddSizedButton(content_, "删除", cocos2d::Size(130.0f, 44.0f),
                       cocos2d::Vec2(790.0f, y),
                       [this, index]() {
                         sandbox::NodeDef* edited = node();
                         if (edited != nullptr && index >= 0 &&
                             static_cast<std::size_t>(index) <
                                 edited->enemy_ids.size()) {
                           edited->enemy_ids.erase(edited->enemy_ids.begin() +
                                                   index);
                           SaveMaps();
                         }
                         RequestRebuild();
                       },
                       22.0f);
  }
  const float add_y =
      kPanelTop - 60.0f -
      kEnemyRowStepY * static_cast<float>(level->enemy_ids.size());
  if (level->enemy_ids.size() < kMaxEnemies) {
    ui::AddSizedButton(content_, "新增敌人", cocos2d::Size(200.0f, 44.0f),
                       cocos2d::Vec2(kLabelX + 120.0f, add_y),
                       [this]() { ShowEnemyPicker(-1); }, 22.0f);
  } else {
    ui::AddLeftLabel(content_, "已经有 4 个敌人，先删除一个才能新增",
                     ui::kSmallFontSize, ui::MutedTextColor(),
                     cocos2d::Vec2(kLabelX + 20.0f, add_y));
  }
  if (level->enemy_ids.empty()) {
    ui::AddLeftLabel(content_, "还没有敌人：游戏里这一关需要至少 1 个敌人",
                     ui::kSmallFontSize, ui::WarningColor(),
                     cocos2d::Vec2(kLabelX + 20.0f, kPanelTop - 30.0f));
  }
}

void NodeEditorScene::BuildChestPanel(sandbox::NodeDef* level) {
  ui::AddLeftLabel(content_, "宝箱模板", 26.0f, ui::TitleColor(),
                   cocos2d::Vec2(kLabelX, kPanelTop));
  for (int i = 0; i < sandbox::kChestTemplateCount; ++i) {
    const sandbox::ChestTemplate chest = sandbox::ChestTemplateAt(i);
    const std::string name = sandbox::ChestTemplateName(chest);
    ui::AddSizedButton(
        content_, chest == level->chest ? "【" + name + "】" : name,
        cocos2d::Size(200.0f, 56.0f),
        cocos2d::Vec2(300.0f + 230.0f * static_cast<float>(i),
                      kPanelTop - 70.0f),
        [this, chest]() {
          sandbox::NodeDef* edited = node();
          if (edited != nullptr) {
            edited->chest = chest;
            SaveMaps();
          }
          RequestRebuild();
        },
        26.0f);
  }
}

void NodeEditorScene::BuildEventPanel(sandbox::NodeDef* level) {
  ui::AddLeftLabel(content_, "事件描述（最多 80 字，点击输入框后输入）", 26.0f,
                   ui::TitleColor(), cocos2d::Vec2(kLabelX, kPanelTop));
  auto* input = ui::TextInput::Create(
      cocos2d::Size(1000.0f, 130.0f), level->text, "写下这个事件的描述", 80,
      true, [this](const std::string& value) {
        sandbox::NodeDef* edited = node();
        if (edited != nullptr) {
          edited->text = value;
          SaveMaps();
        }
      });
  if (input != nullptr) {
    input->setPosition(640.0f, kPanelTop - 110.0f);
    content_->addChild(input);
  }
}

void NodeEditorScene::ShowEnemyPicker(int replace_index) {
  if (picker_ != nullptr) {
    return;
  }
  auto* overlay = cocos2d::LayerColor::create(cocos2d::Color4B(0, 0, 0, 215));
  // Swallow every touch the buttons below the overlay would otherwise get.
  auto* swallow = cocos2d::EventListenerTouchOneByOne::create();
  swallow->setSwallowTouches(true);
  swallow->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
    return true;
  };
  overlay->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
      swallow, overlay);

  ui::AddLabel(overlay, replace_index < 0 ? "新增敌人：从图册里选一个"
                                          : "修改敌人：从图册里选一个",
               36.0f, ui::TitleColor(), cocos2d::Vec2(640.0f, 600.0f));
  // Only the enemies this kind of level accepts are listed. When replacing
  // an enemy, the replaced one does not count against the rules.
  const sandbox::NodeDef* held = node();
  std::vector<std::string> others;
  sandbox::LevelType level_type = sandbox::LevelType::kNormalBattle;
  if (held != nullptr) {
    level_type = held->type;
    for (std::size_t i = 0; i < held->enemy_ids.size(); ++i) {
      if (static_cast<int>(i) != replace_index) {
        others.push_back(held->enemy_ids[i]);
      }
    }
  }
  std::vector<const sandbox::EnemyEntry*> entries;
  for (const sandbox::EnemyEntry& entry :
       sandbox::EnemyCatalog::Default().entries()) {
    if (sandbox::EnemyPlacementProblem(level_type, others, entry).empty()) {
      entries.push_back(&entry);
    }
  }
  ui::AddLabel(overlay, sandbox::AllowedEnemyHint(level_type), 22.0f,
               ui::MutedTextColor(), cocos2d::Vec2(640.0f, 560.0f));
  // Up to four entries per column, so the list never reaches the cancel
  // button as the catalog grows.
  const bool split = entries.size() > 4;
  const std::size_t rows = split ? 4 : entries.size();
  for (std::size_t i = 0; i < entries.size(); ++i) {
    const std::string id = entries[i]->id;
    const std::size_t column = i / rows;
    const std::size_t row = i % rows;
    const float x = split ? (column == 0 ? 430.0f : 860.0f) : 640.0f;
    ui::AddSizedButton(
        overlay, EnemyLine(id), cocos2d::Size(380.0f, 60.0f),
        cocos2d::Vec2(x, 500.0f - 70.0f * static_cast<float>(row)),
        [this, id, replace_index]() {
          sandbox::NodeDef* edited = node();
          if (edited != nullptr) {
            if (replace_index < 0) {
              if (edited->enemy_ids.size() < kMaxEnemies) {
                edited->enemy_ids.push_back(id);
              }
            } else if (static_cast<std::size_t>(replace_index) <
                       edited->enemy_ids.size()) {
              edited->enemy_ids[static_cast<std::size_t>(replace_index)] = id;
            }
            SaveMaps();
          }
          RequestRebuild();  // Rebuilding also closes the picker.
        },
        26.0f);
  }
  ui::AddSizedButton(overlay, "取消", cocos2d::Size(200.0f, 52.0f),
                     cocos2d::Vec2(640.0f, 120.0f),
                     [this]() { RequestRebuild(); }, 24.0f);
  addChild(overlay, 20);
  picker_ = overlay;
}

void NodeEditorScene::ShowDeckPicker() {
  if (picker_ != nullptr) {
    return;
  }
  auto* overlay = cocos2d::LayerColor::create(cocos2d::Color4B(0, 0, 0, 215));
  // Swallow every touch the buttons below the overlay would otherwise get.
  auto* swallow = cocos2d::EventListenerTouchOneByOne::create();
  swallow->setSwallowTouches(true);
  swallow->onTouchBegan = [](cocos2d::Touch*, cocos2d::Event*) {
    return true;
  };
  overlay->getEventDispatcher()->addEventListenerWithSceneGraphPriority(
      swallow, overlay);

  ui::AddLabel(overlay, "套用敌人卡组：整组替换当前敌人", 36.0f,
               ui::TitleColor(), cocos2d::Vec2(640.0f, 600.0f));
  const auto& decks = sandbox::EnemyDeckCatalog::Default().entries();
  // Keep the list clear of the cancel button once the presets outgrow one
  // column.
  const bool split = decks.size() > 5;
  const std::size_t rows = split ? 4 : decks.size();
  for (std::size_t i = 0; i < decks.size(); ++i) {
    const std::vector<std::string> ids = decks[i].enemy_ids;
    const std::size_t column = i / rows;
    const std::size_t row = i % rows;
    const float x = split ? (column == 0 ? 320.0f : 960.0f) : 640.0f;
    ui::AddSizedButton(
        overlay,
        decks[i].name + "  " + sandbox::DescribeEnemyDeck(decks[i]),
        cocos2d::Size(split ? 600.0f : 760.0f, 62.0f),
        cocos2d::Vec2(x, 500.0f - 70.0f * static_cast<float>(row)),
        [this, ids]() {
          sandbox::NodeDef* edited = node();
          if (edited != nullptr) {
            edited->enemy_ids = ids;
            if (edited->enemy_ids.size() > kMaxEnemies) {
              edited->enemy_ids.resize(kMaxEnemies);
            }
            SaveMaps();
          }
          RequestRebuild();  // Rebuilding also closes the picker.
        },
        24.0f);
  }
  ui::AddSizedButton(overlay, "取消", cocos2d::Size(200.0f, 52.0f),
                     cocos2d::Vec2(640.0f, 120.0f),
                     [this]() { RequestRebuild(); }, 24.0f);
  addChild(overlay, 20);
  picker_ = overlay;
}

}  // namespace sts::scenes
