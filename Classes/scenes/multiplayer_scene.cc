// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/multiplayer_scene.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "combat/battle.h"
#include "combat/enemy.h"
#include "coop/coop_game.h"
#include "gallery/card_catalog.h"
#include "lan_room.h"
#include "scenes/level_map_scene.h"
#include "scenes/map_select_scene.h"
#include "scenes/session.h"
#include "run/hero_roster.h"
#include "scenes/scene_manager.h"
#include "ui/battle_layout.h"
#include "ui/card_view.h"
#include "ui/hero_card.h"
#include "ui/horizontal_scroll_area.h"
#include "ui/hp_bar.h"
#include "ui/relic_view.h"
#include "ui/result_view.h"
#include "ui/reward_view.h"
#include "ui/scene_widgets.h"
#include "ui/text_input.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

using cocos2d::Vec2;
using Game = coop::Game;
using Phase = coop::GamePhase;

// 敌人意图、状态文字与面板布局都来自 ui/battle_layout，与单机 GameScene 共用。
using ui::IntentText;
using ui::StatusText;

constexpr std::size_t kVisibleLogLines = 4;

// 两个英雄在左侧上下排布，整体以单机英雄面板的纵坐标为中心。
constexpr float kHeroBarY[2] = {488.0f, 328.0f};

// 把双方的遗物整理成与单机相同的图鉴条目：单机遗物池顺序，未获得的也列出。
std::vector<ui::RelicEntry> CoopRelicEntries(const coop::Game& game) {
  std::vector<combat::RelicInfo> pool = combat::StarterPool();
  for (const auto& info : combat::DropPool()) pool.push_back(info);
  std::vector<ui::RelicEntry> entries;
  entries.reserve(pool.size());
  for (const auto& info : pool) {
    bool owners[2] = {false, false};
    for (int i = 0; i < 2; ++i) {
      for (const auto& owned : game.member(i).relics.EquippedInfo()) {
        if (owned.id == info.id) owners[i] = true;
      }
    }
    ui::RelicEntry entry;
    entry.info = info;
    entry.equipped = owners[0] || owners[1];
    std::string who;
    if (owners[0]) who = "房主";
    if (owners[1]) who += who.empty() ? "队友" : "、队友";
    entry.status = std::string(ui::RelicRank(info)) + " · " +
                   (who.empty() ? std::string("未获得") : who + "已装备");
    if (entry.equipped && game.battle() != nullptr) {
      entry.summary =
          ui::RelicBattleSummary(game.battle()->log(), info.name);
    }
    entries.push_back(entry);
  }
  return entries;
}

}  // namespace

MultiplayerScene::~MultiplayerScene() {
  if (ActiveCoopRoom() == room_) {
    SetActiveCoopRoom(nullptr);
  }
}

MultiplayerScene* MultiplayerScene::Create() {
  auto* scene = new (std::nothrow) MultiplayerScene();
  if (scene != nullptr && scene->Init()) {
    scene->autorelease();
    return scene;
  }
  delete scene;
  return nullptr;
}

bool MultiplayerScene::Init() {
  if (!cocos2d::Scene::init()) {
    return false;
  }
  ui::AddBackground(this);
  room_ = std::make_shared<coop::Room>();
  SetActiveCoopRoom(room_);
  auto room = room_;
  struct UiState {
    int tab = 0;          // 0 无，2 记录（遗物直接打开单机图鉴页）
    int page = 0;
    int selected = -1;    // 当前选中的手牌
    int pending_reward = -1;
    std::string hand_sig;
    std::string enemy_sig;
    std::string hero_sig;
    int reward_sig = -1;
    bool join_open = false;      // 点击「加入房间」后才显示房间号输入
    std::string lobby_sig;
    int last_phase = 0;          // 上一次见到的阶段，用于自动打开地图场景
    bool opening_scene = false;
    std::string local_warning;  // 本机点击未生效时的提示
    bool play_failed = false;   // 本机出牌被拒（用警示色显示）
    uint32_t displayed_revision = 0;
    float refresh_delay = 0;
    int displayed_selection = -1;
    std::string displayed_status;
    ui::ResultView result;  // 结算页（唯一一份，进入结算时构建）
  };
  auto ui = std::make_shared<UiState>();
  auto title =
      ui::AddLeftLabel(this, "双人协作  /  烬河渡口", 34, ui::TitleColor(), {44, 678});
  auto status = ui::AddLabel(this, "", 19, ui::EnergyColor(), {640, 635});
  if (!status) return false;
  status->setDimensions(1000, 32);
  status->setOverflow(cocos2d::Label::Overflow::SHRINK);
  status->setAlignment(cocos2d::TextHAlignment::CENTER,
                       cocos2d::TextVAlignment::CENTER);
  ui::AddSizedButton(this, "返回主菜单", {150, 42}, {1190, 678},
                     []() { GoTo(SceneId::kMainMenu); }, 20);
  auto relics_tab = ui::AddSizedButton(this, "遗物", {90, 42}, {930, 678},
      [room]() {
        ui::ShowRelicScreen(CoopRelicEntries(room->match()), std::nullopt);
      }, 20);
  auto journal_tab = ui::AddSizedButton(this, "记录", {90, 42}, {1030, 678},
      [ui]() { ui->tab = ui->tab == 2 ? 0 : 2; ui->page = 0; }, 20);
  auto retry = ui::AddSizedButton(this, "重新连接", {160, 42}, {750, 678},
      [room]() { room->Retry(); }, 19);

  // ---- 入口：居中只显示「创建房间」「加入房间」，点击加入后才显示房间号输入 ----
  auto entry = cocos2d::Node::create();
  addChild(entry);
  auto create_room = ui::AddSizedButton(entry, "创建房间", {300, 64},
      {640, 410}, [room]() { room->Open(true, ""); }, 28);
  auto join_room = ui::AddSizedButton(entry, "加入房间", {300, 64},
      {640, 320}, [ui]() { ui->join_open = true; }, 28);
  auto input = ui::TextInput::Create({300, 54}, "127.0.0.1",
                                     "房主 IPv4（房间号）", 15, false, {});
  if (!input) return false;
  input->setPosition(640, 250);
  entry->addChild(input);
  auto join_confirm = ui::AddSizedButton(entry, "加入", {200, 54},
      {640, 170}, [room, input]() {
        if (room->can_edit_address()) {
          room->Retry(input->text());
        } else {
          room->Open(false, input->text());
        }
      }, 24);
  auto entry_hint = ui::AddLabel(entry,
      "同机测试用 127.0.0.1  ·  两台电脑填房主局域网 IPv4",
      19, ui::MutedTextColor(), {640, 100});
  if (!status || !relics_tab || !journal_tab || !retry || !create_room ||
      !join_room || !join_confirm || !entry_hint) return false;

  // ---- 大厅：与单机 CharacterSelectScene 相同的英雄选择界面 ----
  auto hero_area = ui::HorizontalScrollArea::Create(
      cocos2d::Size(ui::kHeroWindowWidth, ui::kHeroWindowHeight));
  if (hero_area == nullptr) return false;
  hero_area->setPosition(ui::kHeroWindowX, ui::kHeroWindowY);
  addChild(hero_area);
  hero_area->SetContentWidth(ui::HeroContentWidth(run::kHeroSlotCount));
  cocos2d::Node* hero_content = hero_area->content();
  auto lobby_prompt = ui::AddLabel(this, "", ui::kBodyFontSize,
                                   ui::TitleColor(), {640, 598});
  auto ready = ui::AddSizedButton(this, "准备", {240, 54}, {640, 58},
      [room]() { room->Act('R'); }, 26);
  if (!hero_content || !lobby_prompt || !ready) return false;
  retry->setVisible(false);
  retry->SetEnabled(false);

  // ---- 地图：复用单机的 MapSelectScene（沙盒选图）与 LevelMapScene（关卡地图） ----
  auto map_select = cocos2d::Node::create();
  addChild(map_select);
  auto map_select_prompt = ui::AddLabel(map_select, "", ui::kBodyFontSize,
                                        ui::TitleColor(), {640, 380});
  auto map_select_button = ui::AddSizedButton(map_select, "选择地图",
      {320, 60}, {640, 290}, [this, ui]() {
        ui->opening_scene = true;
        cocos2d::Scene* scene = MapSelectScene::CreateCoop();
        if (scene != nullptr) {
          cocos2d::Director::getInstance()->pushScene(scene);
        }
        ui->opening_scene = false;
      }, 26);
  auto map_prompt = ui::AddLabel(this, "", ui::kBodyFontSize, ui::TitleColor(),
                                 {640, 380});
  auto map_button = ui::AddSizedButton(this, "打开地图", {240, 56}, {640, 300},
      [this, ui]() {
        ui->opening_scene = true;
        cocos2d::Scene* scene = LevelMapScene::CreateCoop();
        if (scene != nullptr) {
          cocos2d::Director::getInstance()->pushScene(scene);
        }
        ui->opening_scene = false;
      }, 24);
  if (!map_select_prompt || !map_select_button || !map_prompt || !map_button) {
    return false;
  }
  map_select->setVisible(false);
  map_prompt->setVisible(false);
  map_button->setVisible(false);

  // ---- 战斗：双英雄共用单机的 Battle，布局同单机 GameScene ----
  auto field = cocos2d::Node::create();
  addChild(field);
  // 点击敌人或英雄面板直接出牌（替代目标按钮）。
  auto click_target = [room, ui](bool on_hero, int target_index) {
    const combat::Battle* battle = room->match().battle();
    if (battle == nullptr) return;
    const int me = room->seat();
    if (!room->can_act() || room->revision() != ui->displayed_revision ||
        battle->phase() != combat::BattlePhase::kPlayerTurn ||
        battle->active_seat() != me) {
      return;
    }
    ui->play_failed = false;
    ui->local_warning.clear();
    if (battle->awaiting_redraw(me)) {
      ui->local_warning = "请先点击一张手牌重抽";
      return;
    }
    const combat::Card* card =
        ui->selected >= 0
            ? battle->deck(me).CardAt(static_cast<std::size_t>(ui->selected))
            : nullptr;
    if (card == nullptr) {
      ui->local_warning = "请先选择一张手牌，再点击目标";
      return;
    }
    // 与单机 TryPlayCard 的提示一致，点错目标不会出牌。
    if (on_hero && card->target() != combat::TargetSide::kHero) {
      ui->play_failed = true;
      ui->local_warning = "「" + card->name() + "」只能对敌人使用";
      return;
    }
    if (!on_hero && card->target() != combat::TargetSide::kEnemy) {
      ui->play_failed = true;
      ui->local_warning =
          "「" + card->name() + "」只能对" +
          std::string(card->ally_target() ? "自己或队友" : "自己") + "使用";
      return;
    }
    if (on_hero && target_index != me && !card->ally_target()) {
      ui->play_failed = true;
      ui->local_warning = "「" + card->name() + "」只能对自己使用";
      return;
    }
    const bool sent = room->Act(Game::PlayCommand(ui->selected, target_index));
    if (sent) {
      ui->selected = -1;
      return;
    }
    const combat::Battle* after = room->match().battle();
    const std::string reason =
        after != nullptr ? after->last_message() : std::string();
    ui->play_failed = true;
    ui->local_warning = reason.empty() ? room->status() : reason;
  };
  auto hero_layer = cocos2d::Node::create();
  field->addChild(hero_layer);
  auto enemy_layer = cocos2d::Node::create();
  field->addChild(enemy_layer);
  auto hand_layer = cocos2d::Node::create();
  field->addChild(hand_layer);
  // 日志、中央提示、牌堆、结束回合与地图按钮都和单机 GameScene 共用
  // ui/battle_layout 的同一套部件与位置。
  auto message = ui::AddBattleMessageLabel(field);
  auto log_label = ui::AddBattleLogLabel(field);
  auto piles = ui::AddBattlePileLabel(field);
  auto end = ui::AddEndTurnButton(field, [room, ui]() {
    if (!room->can_act() || room->revision() != ui->displayed_revision ||
        !room->Act('E')) return;
    ui->selected = -1;
    ui->local_warning.clear();
    ui->play_failed = false;
  });
  auto map_open = ui::AddMapButton(field, [ui]() {
    ui->opening_scene = true;
    cocos2d::Scene* scene = LevelMapScene::CreateCoopPreview();
    if (scene != nullptr) {
      cocos2d::Director::getInstance()->pushScene(scene);
    }
    ui->opening_scene = false;
  });
  if (!message || !log_label || !piles || !end || !map_open) return false;
  field->setVisible(false);

  // ---- 战后奖励：复用单机 GameScene 的奖励选牌组件 ----
  auto reward = cocos2d::Node::create();
  addChild(reward);
  auto reward_gold = ui::AddLabel(reward, "", 21, ui::EnergyColor(), {640, 545});
  auto reward_layer = cocos2d::Node::create();
  reward->addChild(reward_layer);
  if (!reward_gold) return false;
  reward->setVisible(false);

  // ---- 记录面板：联机特有的双方操作记录翻页 ----
  auto journal = cocos2d::Node::create();
  addChild(journal);
  auto panel = cocos2d::DrawNode::create();
  journal->addChild(panel);
  panel->drawSolidRect({56, 48}, {1224, 610}, {.08f, .10f, .18f, 1});
  panel->drawRect({56, 48}, {1224, 610}, {1.0f, .77f, .39f, 1});
  auto journal_title = ui::AddLabel(journal, "", 24, ui::TitleColor(), {640, 578});
  std::array<cocos2d::Label*, 10> lines{};
  for (int i = 0; i < 10; ++i) {
    lines[i] = ui::AddLeftLabel(journal, "", 18, ui::TextColor(),
                                {100, 530.f - i * 40});
    if (!lines[i]) return false;
    lines[i]->setDimensions(1080, 36);
    lines[i]->setOverflow(cocos2d::Label::Overflow::SHRINK);
    lines[i]->setAlignment(cocos2d::TextHAlignment::LEFT,
                           cocos2d::TextVAlignment::CENTER);
  }
  auto older = ui::AddSizedButton(journal, "更早", {150, 44}, {360, 86},
      [ui]() { ++ui->page; }, 20);
  auto newer = ui::AddSizedButton(journal, "更新", {150, 44}, {920, 86},
      [ui]() { if (ui->page > 0) --ui->page; }, 20);
  auto back = ui::AddSizedButton(journal, "返回对局", {180, 44}, {640, 86},
      [ui]() { ui->tab = 0; }, 20);
  if (!journal_title || !older || !newer || !back) return false;
  journal->setVisible(false);

  older->setVisible(false);
  newer->setVisible(false);
  back->setVisible(false);

  schedule([=](float dt) mutable {
    // 收到进度、确认或选牌时立即刷新。空闲帧不用反复拼接所有面板文字。
    ui->refresh_delay -= dt;
    if (ui->refresh_delay > 0 && ui->displayed_revision == room->revision() &&
        ui->displayed_selection == ui->selected &&
        ui->displayed_status == room->status()) return;
    ui->refresh_delay = 0.05f;
    ui->displayed_status = room->status();
    ui->displayed_selection = ui->selected;
    // 收到新进度后旧的手牌下标不再可靠。
    if (ui->displayed_revision != room->revision() || !room->online()) {
      ui->displayed_revision = room->revision();
      ui->selected = -1;
      ui->local_warning.clear();
      ui->play_failed = false;
    }
    const auto& game = room->match();
    const int me = room->seat();
    const auto& mine = game.member(me);
    const bool online = room->online();
    const bool reading = ui->tab != 0;
    status->setString((me ? "你是队友 · " : "你是房主 · ") +
                      (mine.chosen() ? mine.hero_template.name : "未选英雄") +
                      "    " + room->status());
    retry->setVisible(room->can_retry() && !room->can_edit_address());
    retry->SetEnabled(room->can_retry());
    retry->SetText(me ? "重新连接" : "恢复房间");

    // 记录面板
    journal->setVisible(reading);
    if (reading) {
      {
        const auto& entries = game.history();
        const int count = static_cast<int>(entries.size());
        const int pages = std::max(1, (count + 9) / 10);
        ui->page = std::min(ui->page, pages - 1);
        older->setVisible(true);
        newer->setVisible(true);
        older->SetEnabled(ui->page < pages - 1);
        newer->SetEnabled(ui->page > 0);
        journal_title->setString("战斗记录   /   第 " +
            std::to_string(pages - ui->page) + " 页，共 " +
            std::to_string(pages) + " 页");
        const int last = count - 10 * ui->page;
        const int first = std::max(0, last - 10);
        for (int i = 0; i < 10; ++i) {
          lines[i]->setString(first + i < last ? entries[first + i] : "");
        }
      }
    } else {
      older->setVisible(false);
      newer->setVisible(false);
    }
    back->setVisible(reading);
    back->SetEnabled(reading);

    const Phase phase = game.phase();
    const bool show_lobby = !reading && phase == Phase::kLobby;
    const bool show_battle = !reading && phase == Phase::kBattle;
    field->setVisible(show_battle);
    reward->setVisible(!reading && phase == Phase::kRewards);

    // 入口与大厅
    const bool show_entry = show_lobby && (room->idle() || room->can_edit_address());
    if (room->can_edit_address()) ui->join_open = true;
    const bool show_select = show_lobby && online;
    entry->setVisible(show_entry);
    create_room->setVisible(show_entry && !ui->join_open);
    join_room->setVisible(show_entry && !ui->join_open);
    input->setVisible(show_entry && ui->join_open);
    join_confirm->setVisible(show_entry && ui->join_open);
    entry_hint->setVisible(show_entry);
    if (!show_entry) ui->join_open = false;
    hero_area->setVisible(show_select);
    lobby_prompt->setVisible(show_select);
    ready->setVisible(show_select);
    ready->SetEnabled(show_select && room->can_act() && !mine.ready);
    ready->SetText(mine.ready ? "已准备" : "准备");
    if (show_select) {
      const std::string sig =
          std::to_string(mine.hero_slot) + (mine.ready ? "r" : "n") +
          (mine.chosen() ? mine.hero_template.name : "-");
      if (sig != ui->lobby_sig) {
        ui->lobby_sig = sig;
        hero_content->removeAllChildren();
        for (int slot = 0; slot < run::kHeroSlotCount; ++slot) {
          ui::AddHeroModule(
              hero_content, run::HeroForSlot(slot), slot, slot,
              mine.chosen() && mine.hero_slot == slot, [room, ui, slot]() {
                if (!room->online() ||
                    room->match().phase() != Phase::kLobby) {
                  return;
                }
                const int seat = room->seat();
                if (room->match().member(seat).ready) return;
                if (room->Act(static_cast<char>('1' + slot))) {
                  ui->lobby_sig.clear();
                }
              });
        }
      }
      const auto& other = game.member(1 - me);
      if (!mine.chosen()) {
        lobby_prompt->setString("请选择英雄");
      } else if (!mine.ready) {
        lobby_prompt->setString("已选择「" + mine.hero_template.name +
                                "」，请点击准备");
      } else if (other.ready) {
        lobby_prompt->setString("双方已准备，开始远征");
      } else {
        lobby_prompt->setString("已准备，等待队友准备");
      }
    } else {
      ui->lobby_sig.clear();
    }
    if (online && phase == Phase::kLobby) ui->selected = -1;

    // 地图：沙盒选图与关卡地图都复用单机场景（MapSelectScene / LevelMapScene）。
    const bool show_map_select = !reading && phase == Phase::kMapSelect;
    const bool show_map_wait = !reading && phase == Phase::kMap;
    map_select->setVisible(show_map_select);
    map_select_prompt->setString(
        me == 0 ? "双方已准备，请选择主线或自定义地图"
                : "等待房主选择地图");
    map_select_button->setVisible(show_map_select && me == 0 && online);
    map_prompt->setVisible(show_map_wait);
    map_button->setVisible(show_map_wait);
    if (show_map_wait) {
      map_prompt->setString("请在地图上选择下一关");
    }
    if (online && !reading && !ui->opening_scene &&
        static_cast<int>(phase) != ui->last_phase) {
      ui->last_phase = static_cast<int>(phase);
      if ((phase == Phase::kMapSelect && me == 0) ||
          phase == Phase::kMap) {
        ui->opening_scene = true;
        const bool select_map = phase == Phase::kMapSelect;
        scheduleOnce(
            [this, ui, select_map](float) {
              cocos2d::Scene* scene =
                  select_map
                      ? static_cast<cocos2d::Scene*>(
                            MapSelectScene::CreateCoop())
                      : static_cast<cocos2d::Scene*>(
                            LevelMapScene::CreateCoop());
              if (scene != nullptr) {
                cocos2d::Director::getInstance()->pushScene(scene);
              }
              ui->opening_scene = false;
            },
            0.0f, "coop_open_scene");
      }
    }

    // 战斗
    if (title) title->setVisible(!show_battle);
    status->setPosition(show_battle ? Vec2(875, 635) : Vec2(640, 635));
    status->setDimensions(show_battle ? 440 : 1000, 32);
    if (show_battle && game.battle() != nullptr) {
      const combat::Battle& battle = *game.battle();
      const int active = battle.active_seat();
      const bool my_turn = active == me && battle.phase() ==
                                              combat::BattlePhase::kPlayerTurn;
      const combat::Deck& my_deck = battle.deck(me);
      const bool redraw = battle.awaiting_redraw(me);
      const combat::Card* picked =
          ui->selected >= 0 &&
                  my_deck.CardAt(static_cast<std::size_t>(ui->selected)) !=
                      nullptr
              ? my_deck.CardAt(static_cast<std::size_t>(ui->selected))
              : nullptr;
      if (picked == nullptr) ui->selected = -1;

      // ---- 左侧：两个英雄面板，可点击作为目标 ----
      std::string hero_sig;
      for (int i = 0; i < 2; ++i) {
        const combat::Hero& hero = battle.hero(i);
        std::string text = "能量 " + std::to_string(hero.energy()) + "/" +
                           std::to_string(hero.base_energy());
        const std::string marks = StatusText(hero);
        if (!marks.empty()) text += "\n" + marks;
        if (battle.attack_locked(i) &&
            battle.phase() == combat::BattlePhase::kPlayerTurn) {
          text += "\n无法使用主动牌";
        }
        hero_sig += std::string(i ? "队友 · " : "房主 · ") + hero.name() +
                    (active == i && battle.phase() ==
                                        combat::BattlePhase::kPlayerTurn
                        ? "  ← 行动中"
                        : "") +
                    "|" + std::to_string(hero.hp()) + "/" +
                    std::to_string(hero.max_hp()) + "/" +
                    std::to_string(hero.block()) + "|" + text + "\n";
      }
      hero_sig += std::string("s") + std::to_string(ui->selected) +
                  (my_turn ? "t" : "f") + (redraw ? "r" : "n") +
                  (online ? "o" : "x") +
                  std::to_string(static_cast<int>(battle.phase()));
      const auto hero_mode = [&](int index) {
        if (!my_turn || picked == nullptr || redraw) {
          return ui::TargetZone::Mode::kIdle;
        }
        if (picked->target() != combat::TargetSide::kHero ||
            !battle.hero(index).IsAlive()) {
          return ui::TargetZone::Mode::kInvalidTarget;
        }
        // 自己总是合法；队友只有可施加给队友的牌（防御、急救、重整旗鼓）合法。
        return index == active || picked->ally_target()
                   ? ui::TargetZone::Mode::kValidTarget
                   : ui::TargetZone::Mode::kInvalidTarget;
      };
      if (hero_sig != ui->hero_sig) {
        ui->hero_sig = hero_sig;
        hero_layer->removeAllChildren();
        for (int i = 0; i < 2; ++i) {
          const combat::Hero& hero = battle.hero(i);
          std::string text = "能量 " + std::to_string(hero.energy()) + "/" +
                             std::to_string(hero.base_energy());
          const std::string marks = StatusText(hero);
          if (!marks.empty()) text += "\n" + marks;
          if (battle.attack_locked(i) &&
              battle.phase() == combat::BattlePhase::kPlayerTurn) {
            text += "\n无法使用主动牌";
          }
          const std::string name =
              std::string(i ? "队友 · " : "房主 · ") + hero.name() +
              (active == i && battle.phase() == combat::BattlePhase::kPlayerTurn
                   ? "  ← 行动中"
                   : "");
          auto* panel = ui::CreateUnitPanel(
              hero_layer, hero, name, text, ui::kHeroBarWidth,
              ui::kHeroZoneWidth, 34.0f, ui::kBodyFontSize, ui::EnergyColor(),
              hero_mode(i), [click_target, i]() {
                click_target(true, i);
              });
          if (panel == nullptr) continue;
          panel->setPosition(ui::kHeroPanelX, kHeroBarY[i]);
        }
      }

      // ---- 右上：敌人面板，直接点击敌人出牌 ----
      const auto& enemies = battle.enemies();
      std::string enemy_sig = battle.IsOver() ? "o" : "-";
      enemy_sig += std::string("s") + std::to_string(ui->selected) +
                   (my_turn ? "t" : "f") + (redraw ? "r" : "n");
      for (const auto& enemy : enemies) {
        enemy_sig += "|" + enemy->name() + ":" +
                     std::to_string(enemy->hp()) + "/" +
                     std::to_string(enemy->max_hp()) + "/" +
                     std::to_string(enemy->block()) + "/" +
                     std::to_string(enemy->intent().value) +
                     std::to_string(static_cast<int>(enemy->intent().kind)) +
                     enemy->intent().special + ":" + StatusText(*enemy);
      }
      if (enemy_sig != ui->enemy_sig) {
        ui->enemy_sig = enemy_sig;
        std::optional<combat::TargetSide> side;
        if (my_turn && picked != nullptr && !redraw) {
          side = picked->target();
        }
        ui::BuildEnemyRow(enemy_layer, battle, side,
                          [click_target](int index) {
                            click_target(false, index);
                          });
      }

      // ---- 下方：自己的手牌，只有轮到自己时可以点击 ----
      std::string hand_sig = std::string(my_turn ? "t" : "f") +
                             (redraw ? "r" : "n") +
                             std::to_string(ui->selected) +
                             std::to_string(static_cast<int>(battle.phase()));
      for (std::size_t i = 0; i < my_deck.hand().size(); ++i) {
        const combat::Card* card = my_deck.hand()[i].get();
        if (card == nullptr) continue;
        const bool locked = battle.attack_locked(me) &&
                            card->kind() == combat::CardKind::kActive;
        hand_sig += "|" + card->name() + ":" + std::to_string(card->cost()) +
                    (my_deck.hand()[i] != nullptr ? "1" : "0") +
                    (battle.hero(me).CanAfford(card->cost()) && !locked ? "u"
                                                                        : "d");
      }
      if (hand_sig != ui->hand_sig) {
        ui->hand_sig = hand_sig;
        hand_layer->removeAllChildren();
        const auto& shown_hand = my_deck.hand();
        const float spacing =
            std::min(ui::kCardSpacing,
                     860.0f / std::max(1, static_cast<int>(shown_hand.size())));
        const float first_x =
            640.0f - spacing * (static_cast<float>(shown_hand.size()) - 1) /
                         2.0f;
        for (std::size_t i = 0; i < shown_hand.size(); ++i) {
          const combat::Card& card = *shown_hand[i];
          const bool selected = my_turn &&
                                static_cast<int>(i) == ui->selected;
          const bool locked = battle.attack_locked(me) &&
                              card.kind() == combat::CardKind::kActive;
          const bool usable = my_turn &&
              (redraw || (battle.hero(me).CanAfford(card.cost()) && !locked));
          auto* view = ui::CardView::Create(card, usable, selected,
              [room, ui, i]() {
                const int seat = room->seat();
                const combat::Battle* b = room->match().battle();
                if (!room->can_act() || b == nullptr ||
                    room->revision() != ui->displayed_revision) return;
                if (b->phase() != combat::BattlePhase::kPlayerTurn ||
                    b->active_seat() != seat) {
                  return;
                }
                ui->play_failed = false;
                ui->local_warning.clear();
                if (b->awaiting_redraw(seat)) {
                  if (!room->Act(Game::RedrawCommand(static_cast<int>(i)))) {
                    const combat::Battle* after = room->match().battle();
                    ui->play_failed = true;
                    ui->local_warning =
                        after != nullptr ? after->last_message()
                                         : std::string();
                  }
                  return;
                }
                const auto* choice = b->deck(seat).CardAt(i);
                if (!choice) return;
                if (ui->selected == static_cast<int>(i)) {
                  ui->selected = -1;
                  return;
                }
                ui->selected = -1;
                if (b->attack_locked(seat) &&
                    choice->kind() == combat::CardKind::kActive) {
                  ui->local_warning = "本回合无法使用主动牌";
                  return;
                }
                if (!b->hero(seat).CanAfford(choice->cost())) {
                  ui->local_warning = "能量不足，需要 " +
                      std::to_string(choice->cost()) + " 点";
                  return;
                }
                if (choice->requires_spare_energy() &&
                    b->hero(seat).energy() <= choice->cost()) {
                  ui->local_warning = "打出这张牌后至少要剩 1 点能量";
                  return;
                }
                ui->selected = static_cast<int>(i);
              });
          if (view == nullptr) continue;
          view->setScale(spacing / ui::kCardSpacing);
          view->setPosition(first_x + spacing * i,
                            ui::kHandY + (selected ? ui::kSelectedCardLift
                                                   : 0.0f));
          hand_layer->addChild(view);
        }
        ui::AddHandNote(hand_layer, picked, first_x);
      }

      // ---- 左上角日志、中央提示、牌堆 ----
      std::string log_text;
      for (const std::string& line : battle.log().Last(kVisibleLogLines)) {
        log_text += line + "\n";
      }
      log_label->setString(log_text);

      std::string message_text;
      bool warning = false;
      if (!online) {
        message_text = "正在自动恢复，请保留本窗口";
        warning = true;
      } else if (!room->can_act()) {
        message_text = room->status();
        warning = true;
      } else if (!ui->local_warning.empty()) {
        message_text = ui->local_warning;
        warning = true;
      } else if (battle.IsOver()) {
        message_text = battle.last_message();
      } else if (!my_turn) {
        message_text = std::string(me ? "房主" : "队友") +
                       "行动中，等对方结束后再出牌";
      } else if (redraw) {
        message_text = "请点击一张手牌重抽（弃掉该牌并抽一张）";
      } else if (picked != nullptr && !ui->play_failed) {
        message_text = "已选择「" + picked->name() + "」：请点击" +
                       (picked->target() == combat::TargetSide::kEnemy
                            ? std::string("一个敌人")
                            : std::string(picked->ally_target() ? "自己或队友"
                                                                : "自己")) +
                       "作为目标（再点一次该牌取消）";
      } else {
        message_text = battle.last_message();
      }
      ui::SetBattleMessage(message, message_text, warning);
      piles->setString(ui::PileText(my_deck));
      end->setVisible(my_turn && online);
      end->SetEnabled(my_turn && room->can_act() && !redraw);
      map_open->setVisible(online && !battle.IsOver());
      map_open->SetEnabled(online && !battle.IsOver());
    } else {
      ui->hand_sig.clear();
      ui->enemy_sig.clear();
      ui->hero_sig.clear();
      ui->selected = -1;
    }

    // 奖励选择：使用单机 GameScene 同一套奖励组件（三张牌、推荐理由、确认加入）。
    if (!reading && phase == Phase::kRewards) {
      const int chosen = mine.reward_pick;
      const bool locked = chosen != -1;
      int reward_sig = chosen * 100000 + ui->pending_reward * 1000 +
                       static_cast<int>(mine.rewards.size());
      for (const auto& card : mine.rewards) {
        reward_sig = reward_sig * 7 + static_cast<int>(card.card_id.size());
      }
      const auto& relic_rewards = game.relic_rewards();
      std::string relic_text;
      for (int i = 0; i < 2; ++i) {
        if (relic_rewards[i]) {
          relic_text += std::string(i ? "  队友" : "  房主") + "新遗物：" +
                        relic_rewards[i]->name;
        }
      }
      reward_gold->setString("本场金币 +" + std::to_string(game.gold_earned()) +
                             "    " + relic_text);
      if (reward_sig != ui->reward_sig) {
        ui->reward_sig = reward_sig;
        std::vector<run::RewardCard> shown = mine.rewards;
        if (chosen >= 0 && chosen < static_cast<int>(shown.size())) {
          shown[chosen].taken = true;
        }
        std::string hint;
        if (chosen > -1) {
          hint = "已选择，等待对方选择后一起进入下一关";
        } else {
          hint = "点击预选，再确认加入牌组";
        }
        ui::BuildRewardCards(
            reward_layer, shown, ui->pending_reward, locked, hint,
            [ui](int index) {
              ui->pending_reward =
                  ui->pending_reward == index ? -1 : index;
            },
            [room, ui](int index) {
              if (ui->pending_reward == index) {
                room->Act(static_cast<char>('X' + index));
              }
            });
      }
    } else {
      ui->reward_sig = -1;
      ui->pending_reward = -1;
    }

    // 结算：复用单机 GameScene 的结算页组件。
    const bool show_result = !reading &&
                             (phase == Phase::kVictory ||
                              phase == Phase::kDefeat);
    if (show_result && ui->result.overlay == nullptr) {
      const bool won = phase == Phase::kVictory;
      std::string text = "共享金币 " + std::to_string(game.gold()) + "\n";
      for (int i = 0; i < 2; ++i) {
        const auto& m = game.member(i);
        text += std::string(i ? "队友 " : "房主 ") + m.hero_template.name +
                "  生命 " + std::to_string(m.hero ? m.hero->hp() : 0) + "/" +
                std::to_string(m.hero ? m.hero->max_hp() : 0) + "\n";
      }
      ui->result = ui::CreateResultView(
          this, won ? "胜利" : "失败", won, text, std::string(), std::nullopt,
          false, nullptr,
          {{"再来一局", [room]() { room->Act('N'); }},
           {"返回主菜单", []() { GoTo(SceneId::kMainMenu); }}});
      if (ui->result.title) ui->result.title->setPositionY(590);
      if (ui->result.stats) ui->result.stats->setPositionY(425);
      if (ui->result.buttons.size() == 2 && ui->result.buttons[0] &&
          ui->result.buttons[1]) {
        ui->result.buttons[0]->setPosition(640, 220);
        ui->result.buttons[1]->setPosition(640, 120);
      }
      if (ui->result.overlay != nullptr) {
        // 结算页只在阶段切换时构建一次，其余阶段隐藏。
        ui->result.overlay->setVisible(show_result);
      }
    }
    if (ui->result.overlay != nullptr) {
      ui->result.overlay->setVisible(show_result);
      if (show_result && ui->result.overlay->isVisible()) {
        ui::MenuButton* again = ui->result.buttons.empty()
                                ? nullptr
                                : ui->result.buttons.front();
        if (again != nullptr) {
          again->SetEnabled(online && !mine.rematch);
          again->SetText(mine.rematch ? "等待对方" : "再来一局");
        }
      } else if (!show_result &&
                 ui->result.overlay->getParent() != nullptr) {
        ui->result.overlay->removeFromParent();
        ui->result = ui::ResultView();
      }
    }
  }, 0.0f, "coop_view");
  return true;
}

}  // namespace sts::scenes
