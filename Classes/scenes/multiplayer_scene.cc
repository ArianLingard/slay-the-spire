// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "scenes/multiplayer_scene.h"

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "cocos2d.h"
#include "combat/battle.h"
#include "combat/enemy.h"
#include "coop/coop_game.h"
#include "gallery/card_catalog.h"
#include "lan_room.h"
#include "run/hero_roster.h"
#include "scenes/scene_manager.h"
#include "ui/card_view.h"
#include "ui/hp_bar.h"
#include "ui/scene_widgets.h"
#include "ui/text_input.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

namespace {

using cocos2d::Vec2;
using Game = coop::Game;
using Phase = coop::GamePhase;

// 与单机战斗界面相同的状态文字。
std::string StatusText(const combat::Combatant& unit) {
  const struct {
    const char* name;
    int stacks;
  } marks[] = {
      {"力量", unit.strength()},     {"敏捷", unit.dexterity()},
      {"易伤", unit.vulnerable()},   {"虚弱", unit.weak()},
      {"脆弱", unit.frail()},        {"中毒", unit.poison()},
      {"灼烧", unit.burn()},         {"冰冻", unit.freeze()},
      {"眩晕", unit.stun()},         {"固守", unit.fortify()},
      {"专注", unit.focus()},        {"再生", unit.regeneration()},
      {"荆棘", unit.thorns()},
  };
  std::string text;
  for (const auto& mark : marks) {
    if (mark.stacks <= 0) continue;
    if (!text.empty()) text += "  ";
    text += std::string(mark.name) + " " + std::to_string(mark.stacks);
  }
  const auto* enemy = dynamic_cast<const combat::Enemy*>(&unit);
  if (enemy != nullptr && enemy->flying_layers() > 0) {
    if (!text.empty()) text += "  ";
    text += "飞行 " + std::to_string(enemy->flying_layers());
  }
  if (unit.poison_penalty()) text += "  中毒输出 -2";
  if (unit.flow()) text += "  心流";
  if (unit.invincible()) text += "  无敌";
  if (unit.dodge_next_attack()) text += "  闪避";
  return text;
}

std::string IntentText(const combat::Intent& intent) {
  const std::string name =
      intent.special.empty() ? std::string() : intent.special + " ";
  if (intent.kind == combat::IntentKind::kAttack) {
    return "意图：攻击 " + std::to_string(intent.value) + "（" + name + "）";
  }
  if (intent.kind == combat::IntentKind::kDefend) {
    return "意图：防御 " + std::to_string(intent.value);
  }
  return "意图：未知";
}

}  // namespace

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
  auto room = std::make_shared<coop::Room>();
  struct UiState {
    int tab = 0;          // 0 无，1 遗物，2 记录
    int page = 0;
    int selected = -1;    // 当前选中的手牌
    int pending_reward = -1;
    int hand_sig = -1;
    int enemy_sig = -1;
    int map_sig = -1;
    int reward_sig = -1;
    float delay = 0;
  };
  auto ui = std::make_shared<UiState>();
  ui::AddLeftLabel(this, "双人协作  /  烬河渡口", 34, ui::TitleColor(), {44, 678});
  auto status = ui::AddLabel(this, "", 21, ui::EnergyColor(), {640, 640});
  ui::AddSizedButton(this, "返回主菜单", {150, 42}, {1190, 678},
                     []() { GoTo(SceneId::kMainMenu); }, 20);
  auto relics_tab = ui::AddSizedButton(this, "遗物", {90, 42}, {930, 678},
      [ui]() { ui->tab = ui->tab == 1 ? 0 : 1; ui->page = 0; }, 20);
  auto journal_tab = ui::AddSizedButton(this, "记录", {90, 42}, {1030, 678},
      [ui]() { ui->tab = ui->tab == 2 ? 0 : 2; ui->page = 0; }, 20);
  auto retry = ui::AddSizedButton(this, "重新连接", {160, 42}, {750, 678},
      [room]() { room->Retry(); }, 19);

  // ---- 大厅：连接、选英雄、准备 ----
  auto lobby = cocos2d::Node::create();
  addChild(lobby);
  auto input = ui::TextInput::Create({300, 54}, "127.0.0.1", "房主 IPv4", 15,
                                     false, {});
  if (!input) return false;
  input->setPosition(640, 470);
  lobby->addChild(input);
  auto host = ui::AddSizedButton(lobby, "创建房间", {190, 54}, {355, 470},
      [room]() { room->Open(true, ""); }, 24);
  auto join = ui::AddSizedButton(lobby, "加入房间", {190, 54}, {925, 470},
      [room, input]() { room->Open(false, input->text()); }, 24);
  std::array<ui::MenuButton*, 5> heroes{};
  for (int i = 0; i < 5; ++i) {
    const auto hero = run::HeroForSlot(i);
    const std::string label = hero.name + " · " + std::to_string(hero.max_hp) +
                              "血";
    heroes[i] = ui::AddSizedButton(lobby, label, {200, 58},
        {250.0f + 195.0f * i, 360},
        [room, i]() { room->Act(static_cast<char>('1' + i)); }, 22);
    if (!heroes[i]) return false;
    heroes[i]->setVisible(false);
    heroes[i]->SetEnabled(false);
  }
  auto role_hint = ui::AddLabel(lobby, "", 19, ui::MutedTextColor(), {640, 312});
  auto ready = ui::AddSizedButton(lobby, "准备", {220, 58}, {640, 240},
      [room]() { room->Act('R'); }, 25);
  auto seats = ui::AddLabel(lobby, "", 23, ui::TextColor(), {640, 178});
  if (!status || !relics_tab || !journal_tab || !retry || !host || !join || !ready ||
      !role_hint || !seats) return false;
  ui::AddLabel(lobby, "连接后任选单机的五名英雄之一（可同职业），准备后锁定。"
                      "规则与单机第一章完全相同，双方轮流行动。",
               19, ui::MutedTextColor(), {640, 120});
  ui::AddLabel(lobby, "同机测试用 127.0.0.1  ·  两台电脑请填房主局域网 IPv4",
               18, ui::MutedTextColor(), {640, 80});
  retry->setVisible(false);
  retry->SetEnabled(false);

  // ---- 地图：选择下一关 ----
  auto map = cocos2d::Node::create();
  addChild(map);
  auto map_caption = ui::AddLabel(map, "", 28, ui::TitleColor(), {640, 560});
  auto map_summary = ui::AddLabel(map, "", 20, ui::MutedTextColor(), {640, 480});
  auto map_layer = cocos2d::Node::create();
  map->addChild(map_layer);
  map->setVisible(false);

  // ---- 战斗：双英雄共用单机的 Battle ----
  auto field = cocos2d::Node::create();
  addChild(field);
  std::array<ui::HpBar*, 2> hero_bars{};
  std::array<cocos2d::Label*, 2> hero_names{};
  std::array<cocos2d::Label*, 2> hero_status{};
  for (int i = 0; i < 2; ++i) {
    const float y = i == 0 ? 560.0f : 415.0f;
    hero_names[i] = ui::AddLabel(field, "", 24, ui::TitleColor(), {160, y});
    hero_bars[i] = ui::HpBar::Create({280, 22});
    if (!hero_names[i] || !hero_bars[i]) return false;
    hero_bars[i]->setPosition(160, y - 30);
    field->addChild(hero_bars[i]);
    hero_status[i] = ui::AddLabel(field, "", 17, ui::EnergyColor(),
                                  {160, y - 58});
    if (!hero_status[i]) return false;
    hero_status[i]->setLineBreakWithoutSpace(true);
    hero_status[i]->setMaxLineWidth(290);
  }
  auto enemy_layer = cocos2d::Node::create();
  field->addChild(enemy_layer);
  auto target_layer = cocos2d::Node::create();
  field->addChild(target_layer);
  auto hand_layer = cocos2d::Node::create();
  field->addChild(hand_layer);
  auto note_label = ui::AddLeftLabel(field, "", 18, ui::TextColor(), {30, 330});
  if (!note_label) return false;
  note_label->setAnchorPoint({0, 1});
  note_label->setLineBreakWithoutSpace(true);
  note_label->setMaxLineWidth(330);
  auto message = ui::AddLabel(field, "", 21, ui::TextColor(), {640, 318});
  auto log_label = ui::AddLabel(field, "", 17, ui::MutedTextColor(), {470, 105});
  if (!log_label) return false;
  log_label->setAnchorPoint({0, 1});
  log_label->setLineBreakWithoutSpace(true);
  log_label->setMaxLineWidth(520);
  auto piles = ui::AddLabel(field, "", 18, ui::MutedTextColor(), {640, 46});
  auto end = ui::AddSizedButton(field, "结束行动", {190, 62}, {1110, 120},
      [room]() { room->Act('E'); }, 24);
  if (!message || !piles || !end) return false;
  field->setVisible(false);

  // ---- 战后奖励：每人从 3 张单机奖励牌中选 1 张 ----
  auto reward = cocos2d::Node::create();
  addChild(reward);
  auto reward_title = ui::AddLabel(reward, "", 28, ui::TitleColor(), {640, 590});
  auto reward_gold = ui::AddLabel(reward, "", 21, ui::EnergyColor(), {640, 545});
  auto reward_layer = cocos2d::Node::create();
  reward->addChild(reward_layer);
  auto reward_note = ui::AddLeftLabel(reward, "", 19, ui::TextColor(), {30, 300});
  if (!reward_note) return false;
  reward_note->setAnchorPoint({0, 1});
  reward_note->setLineBreakWithoutSpace(true);
  reward_note->setMaxLineWidth(360);
  auto reward_message = ui::AddLabel(reward, "", 20, ui::TextColor(), {640, 330});
  auto confirm = ui::AddSizedButton(reward, "确认选择", {200, 54}, {760, 120},
      [room, ui]() {
        if (ui->pending_reward >= 0) {
          room->Act(static_cast<char>('X' + ui->pending_reward));
        }
      }, 23);
  auto skip = ui::AddSizedButton(reward, "跳过", {160, 54}, {520, 120},
      [room]() { room->Act('K'); }, 23);
  if (!reward_title || !reward_gold || !reward_message || !confirm || !skip) {
    return false;
  }
  reward->setVisible(false);

  // ---- 结算：通关 / 失败、再战 ----
  auto result = cocos2d::Node::create();
  addChild(result);
  auto result_title = ui::AddLabel(result, "", 44, ui::TitleColor(), {640, 420});
  auto result_text = ui::AddLabel(result, "", 23, ui::TextColor(), {640, 330});
  auto again = ui::AddSizedButton(result, "再来一局", {260, 64}, {640, 230},
      [room]() { room->Act('N'); }, 25);
  if (!result_title || !result_text || !again) return false;
  result->setVisible(false);

  // ---- 记录面板：双方遗物与战斗日志 ----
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
    room->Poll(dt);
    const auto& game = room->match();
    const int me = room->seat();
    const auto& mine = game.member(me);
    const bool online = room->online();
    const bool reading = ui->tab != 0;
    ui->delay -= dt;
    status->setString((me ? "你是队友 · " : "你是房主 · ") +
                      (mine.chosen() ? mine.hero_template.name : "未选英雄") +
                      "    " + room->status());
    retry->setVisible(room->can_retry());
    retry->SetEnabled(room->can_retry());
    retry->SetText(me ? "重新连接" : "恢复房间");
    input->setVisible(room->idle());
    host->setVisible(room->idle());
    join->setVisible(room->idle());
    host->SetEnabled(room->idle());
    join->SetEnabled(room->idle());

    // 记录面板
    journal->setVisible(reading);
    if (reading) {
      for (auto* line : lines) line->setString("");
      if (ui->tab == 1) {
        journal_title->setString("双方遗物   /   与单机相同的遗物规则");
        for (int i = 0; i < 2; ++i) {
          int row = 5 * i;
          const auto& info_list = game.member(i).relics.EquippedInfo();
          for (const auto& info : info_list) {
            if (row >= 5 * (i + 1)) break;
            lines[row++]->setString((i ? "队友 " : "房主 ") +
                info.name + "  (" + std::to_string(info.priority) +
                ")    " + info.description);
          }
        }
      } else {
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
        for (int i = first; i < last; ++i) {
          lines[i - first]->setString(entries[i]);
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
    lobby->setVisible(show_lobby);
    map->setVisible(!reading && phase == Phase::kMap);
    field->setVisible(!reading && phase == Phase::kBattle);
    reward->setVisible(!reading && phase == Phase::kRewards);
    result->setVisible(!reading && (phase == Phase::kVictory ||
                                    phase == Phase::kDefeat));

    // 大厅
    for (int i = 0; i < 5; ++i) {
      heroes[i]->setVisible(show_lobby && online);
      heroes[i]->SetEnabled(show_lobby && online && !mine.ready);
    }
    ready->setVisible(show_lobby && online);
    ready->SetEnabled(show_lobby && online && mine.chosen() && !mine.ready);
    ready->SetText(mine.ready ? "已准备" : "准备");
    const auto& first = game.member(0);
    const auto& second = game.member(1);
    auto seat_text = [](const Game::Member& m) {
      return m.chosen() ? m.hero_template.name + " · " +
                              std::to_string(m.hero->hp()) + "/" +
                              std::to_string(m.hero->max_hp()) +
                              (m.ready ? " 已准备" : " 未准备")
                        : std::string("未选英雄");
    };
    seats->setString(online ? "房主：" + seat_text(first) + "        队友：" +
                                  seat_text(second)
                            : "");
    role_hint->setString(show_lobby && mine.chosen()
        ? std::string("定位：") + mine.hero_template.role +
              "    当前手牌 " + std::to_string(mine.deck->total_cards()) +
              " 张"
        : "");
    if (online && phase == Phase::kLobby) ui->selected = -1;

    // 地图
    if (!reading && phase == Phase::kMap) {
      int sig = static_cast<int>(game.available_levels().size()) * 100 +
                game.current_level() + 7;
      for (int id : game.available_levels()) sig = sig * 31 + id;
      if (sig != ui->map_sig) {
        ui->map_sig = sig;
        map_layer->removeAllChildren();
        for (std::size_t i = 0; i < game.available_levels().size(); ++i) {
          const int id = game.available_levels()[i];
          const auto* node = game.map().Find(id);
          if (node == nullptr) continue;
          const char cmd = i == 0 ? 'L' : 'U';
          std::string type = "普通战斗";
          if (node->type == sandbox::LevelType::kEliteBattle) type = "精英战斗";
          if (node->type == sandbox::LevelType::kBossBattle) type = "Boss 战";
          if (node->type == sandbox::LevelType::kChest) type = "宝箱";
          if (node->type == sandbox::LevelType::kShop) type = "商店";
          if (node->type == sandbox::LevelType::kEvent) type = "事件";
          ui::AddSizedButton(map_layer,
              node->title + "  ·  " + type, {360, 70},
              {640.0f + (static_cast<float>(i) - 0.5f) *
                            (game.available_levels().size() > 1 ? 400.0f : 0.0f),
               380},
              [room, cmd]() { room->Act(cmd); }, 24);
        }
      }
      map_caption->setString("共同选择下一关（任一方点击即可）");
      std::string cleared_text = "已通过：";
      for (int id : game.cleared_levels()) {
        const auto* node = game.map().Find(id);
        if (node != nullptr) cleared_text += node->title + "  ";
      }
      if (game.cleared_levels().empty()) cleared_text = "尚未通过任何关卡";
      map_summary->setString(cleared_text + "    金币 " +
                             std::to_string(game.gold()));
    }

    // 战斗
    if (!reading && phase == Phase::kBattle && game.battle() != nullptr) {
      const combat::Battle& battle = *game.battle();
      const int active = battle.active_seat();
      const int my_turn = active == me ? 1 : 0;
      const combat::Deck& active_deck = battle.deck(active);
      for (int i = 0; i < 2; ++i) {
        const combat::Hero& hero = battle.hero(i);
        hero_bars[i]->SetValue(hero.hp(), hero.max_hp(), hero.block());
        std::string text = "能量 " + std::to_string(hero.energy()) + "/" +
                           std::to_string(hero.base_energy());
        const std::string marks = StatusText(hero);
        if (!marks.empty()) text += "\n" + marks;
        if (battle.attack_locked(i) &&
            battle.phase() == combat::BattlePhase::kPlayerTurn) {
          text += "\n无法使用主动牌";
        }
        hero_status[i]->setString(text);
      }
      hero_names[0]->setString("房主 · " + battle.hero(0).name() +
          (active == 0 && battle.phase() == combat::BattlePhase::kPlayerTurn
               ? "  ← 行动中" : ""));
      hero_names[1]->setString("队友 · " + battle.hero(1).name() +
          (active == 1 && battle.phase() == combat::BattlePhase::kPlayerTurn
               ? "  ← 行动中" : ""));

      const auto& enemies = battle.enemies();
      int enemy_sig = static_cast<int>(enemies.size()) * 17 + battle.turn() * 3 +
                      (battle.IsOver() ? 1 : 0) + ui->selected * 7;
      for (const auto& enemy : enemies) {
        enemy_sig = enemy_sig * 13 + enemy->hp() * 5 + enemy->block() * 3 +
                    enemy->poison() * 7 + enemy->burn() * 11 +
                    enemy->stun() * 17 + enemy->freeze() * 19 +
                    enemy->vulnerable() * 23 + enemy->intent().value +
                    enemy->flying_layers() * 29;
      }
      if (enemy_sig != ui->enemy_sig) {
        ui->enemy_sig = enemy_sig;
        enemy_layer->removeAllChildren();
        const float count = static_cast<float>(enemies.size());
        const float slot = std::min(190.0f, 720.0f / count);
        const float scale = slot / 190.0f;
        for (std::size_t i = 0; i < enemies.size(); ++i) {
          const combat::Enemy& enemy = *enemies[i];
          const float x = 890.0f +
              (static_cast<float>(i) - (count - 1.0f) / 2.0f) * slot;
          auto* cell = cocos2d::Node::create();
          cell->setPosition(x, 540);
          cell->setScale(scale);
          enemy_layer->addChild(cell);
          auto* name = ui::AddLabel(cell, enemy.name(), 25, ui::TitleColor(),
                                    {0, 40});
          auto* bar = ui::HpBar::Create({176, 20});
          if (bar != nullptr) {
            bar->SetValue(enemy.hp(), enemy.max_hp(), enemy.block());
            cell->addChild(bar);
          }
          std::string text = battle.IsOver() ? std::string()
                                              : IntentText(enemy.intent());
          const std::string marks = StatusText(enemy);
          if (!marks.empty()) text += "\n" + marks;
          auto* label = ui::AddLabel(cell, text, 17, ui::WarningColor(),
                                     {0, -50});
          if (label != nullptr) {
            label->setLineBreakWithoutSpace(true);
            label->setMaxLineWidth(180);
          }
          (void)name;
        }
      }

      // 选中的手牌和目标按钮
      const combat::Card* picked = ui->selected >= 0
          ? active_deck.CardAt(static_cast<std::size_t>(ui->selected))
          : nullptr;
      if (picked == nullptr || ui->selected >= active_deck.hand_size()) {
        ui->selected = -1;
      }
      target_layer->removeAllChildren();
      if (my_turn && picked != nullptr && !battle.awaiting_redraw(me) &&
          battle.phase() == combat::BattlePhase::kPlayerTurn) {
        if (picked->target() == combat::TargetSide::kHero) {
          ui::AddSizedButton(target_layer, "对自己使用", {210, 54}, {890, 350},
                             [room, slot = ui->selected]() {
                               room->Act(Game::PlayCommand(slot, 0));
                             }, 22);
        } else {
          for (std::size_t j = 0; j < enemies.size(); ++j) {
            const float x = 890.0f +
                (static_cast<float>(j) - (static_cast<float>(enemies.size()) -
                                          1.0f) / 2.0f) *
                    std::min(190.0f, 720.0f / static_cast<float>(enemies.size()));
            ui::AddSizedButton(target_layer,
                               "攻击 " + enemies[j]->name(), {172, 52}, {x, 350},
                               [room, slot = ui->selected,
                                j]() {
                                 room->Act(Game::PlayCommand(
                                     slot, static_cast<int>(j)));
                               }, 20);
          }
        }
      }

      // 手牌：行动方的手牌；只有自己回合可以点击。
      int hand_sig = battle.turn() * 131 + (active + 1) * 17 + my_turn * 5 +
                     ui->selected * 3 + (battle.awaiting_redraw(me) ? 1 : 0);
      for (std::size_t i = 0; i < active_deck.hand().size(); ++i) {
        const combat::Card& card = *active_deck.hand()[i];
        hand_sig = hand_sig * 7 + static_cast<int>(card.cost()) * 3 +
                   (static_cast<int>(i) == ui->selected ? 2 : 0) +
                   (active_deck.hand()[i] != nullptr ? 1 : 0);
      }
      if (hand_sig != ui->hand_sig) {
        ui->hand_sig = hand_sig;
        hand_layer->removeAllChildren();
        const auto& shown_hand = active_deck.hand();
        const float spacing = std::min(ui::kCardSpacing, 860.0f /
                                       std::max(1, static_cast<int>(shown_hand.size())));
        const float first_x = 640.0f -
            spacing * (static_cast<float>(shown_hand.size()) - 1) / 2.0f;
        for (std::size_t i = 0; i < shown_hand.size(); ++i) {
          const combat::Card& card = *shown_hand[i];
          const bool is_me = active == me;
          const bool selected = is_me && static_cast<int>(i) == ui->selected;
          const bool locked = is_me && battle.attack_locked(me) &&
                              card.kind() == combat::CardKind::kActive;
          const bool redraw = is_me && battle.awaiting_redraw(me);
          const bool usable = is_me &&
              (redraw || (battle.hero(me).CanAfford(card.cost()) && !locked));
          auto* view = ui::CardView::Create(card, usable, selected,
              [room, ui, i, is_me, redraw, active = active]() {
                if (!is_me || room->seat() != active) return;
                if (redraw) {
                  room->Act(Game::RedrawCommand(static_cast<int>(i)));
                  return;
                }
                ui->selected = ui->selected == static_cast<int>(i)
                                   ? -1 : static_cast<int>(i);
              });
          if (view == nullptr) continue;
          view->setScale(spacing / ui::kCardSpacing);
          view->setPosition(first_x + spacing * i,
                            is_me && selected ? 160.0f : 140.0f);
          hand_layer->addChild(view);
        }
        ui->hand_sig = hand_sig;
      }

      std::string message_text;
      bool warning = false;
      if (!online) {
        message_text = "连接已断开：房主先点「恢复房间」，队友再点「重新连接」";
        warning = true;
      } else if (active != me) {
        message_text = "等待对方结束行动";
      } else if (battle.phase() == combat::BattlePhase::kPlayerTurn &&
                 battle.awaiting_redraw(me)) {
        message_text = "请点击一张手牌重抽（弃掉该牌并抽一张）";
      } else if (picked != nullptr) {
        message_text = "已选择「" + picked->name() + "」：请点击" +
            std::string(picked->target() == combat::TargetSide::kEnemy
                            ? "敌人" : "自己") +
            "的目标（再点一次该牌取消）";
      } else if (battle.IsOver()) {
        message_text = battle.last_message();
      } else if (!my_turn) {
        message_text = "等待队友行动";
      } else {
        message_text = battle.last_message();
      }
      message->setTextColor(warning ? ui::WarningColor() : ui::TextColor());
      message->setString(message_text);
      std::string note_text;
      if (picked != nullptr) {
        note_text = picked->name() + "\n" + picked->Description();
        if (!picked->note().empty()) note_text += "\n" + picked->note();
      }
      note_label->setString(note_text);
      piles->setString(
          "抽牌堆 " + std::to_string(active_deck.draw_pile_size()) +
          "    弃牌堆 " + std::to_string(active_deck.discard_pile_size()) +
          "    消耗堆 " + std::to_string(active_deck.exhaust_pile_size()));
      std::string log_text;
      for (const std::string& line : battle.log().Last(3)) {
        log_text += line + "\n";
      }
      log_label->setString(log_text);
      end->setVisible(my_turn == 1 && online);
      end->SetEnabled(my_turn == 1 && online &&
          battle.phase() == combat::BattlePhase::kPlayerTurn &&
          !battle.awaiting_redraw(me));
    } else {
      ui->hand_sig = -1;
      ui->enemy_sig = -1;
    }

    // 奖励选择
    if (!reading && phase == Phase::kRewards) {
      const int chosen = mine.reward_pick;
      int reward_sig = chosen * 100000 + ui->pending_reward * 1000 +
                       static_cast<int>(mine.rewards.size());
      for (const auto& card : mine.rewards) {
        reward_sig = reward_sig * 7 + static_cast<int>(card.card_id.size());
      }
      const auto& rewards = game.relic_rewards();
      std::string relic_text;
      for (int i = 0; i < 2; ++i) {
        if (rewards[i]) {
          relic_text += std::string(i ? "  队友" : "  房主") + "新遗物：" +
                        rewards[i]->name;
        }
      }
      reward_title->setString(chosen != -1 ? "已选择，等待对方"
                                           : "选择一张奖励牌加入牌组");
      reward_gold->setString("本场金币 +" + std::to_string(game.gold_earned()) +
                             "    " + relic_text);
      if (reward_sig != ui->reward_sig) {
        ui->reward_sig = reward_sig;
        reward_layer->removeAllChildren();
        const auto& catalog = gallery::CardCatalog::Default();
        for (std::size_t i = 0; i < mine.rewards.size(); ++i) {
          const auto* entry = catalog.Find(mine.rewards[i].card_id);
          if (entry == nullptr) continue;
          const bool picked = ui->pending_reward == static_cast<int>(i);
          auto* view = ui::CardView::Create(entry->name, entry->cost,
              entry->kind, entry->description, chosen == -1, picked,
              [ui, i, chosen]() {
                if (chosen != -1) return;
                ui->pending_reward = ui->pending_reward == static_cast<int>(i)
                                         ? -1 : static_cast<int>(i);
              });
          if (view == nullptr) continue;
          view->setScale(1.35f);
          view->setPosition(640.0f + (static_cast<float>(i) - 1.0f) * 230.0f,
                            400.0f);
          reward_layer->addChild(view);
        }
      }
      confirm->setVisible(chosen == -1);
      skip->setVisible(chosen == -1);
      confirm->SetEnabled(chosen == -1 && ui->pending_reward >= 0 &&
                          ui->pending_reward <
                              static_cast<int>(mine.rewards.size()));
      skip->SetEnabled(chosen == -1);
      std::string note;
      std::string msg;
      if (chosen != -1) {
        msg = "已锁定本场奖励，等待对方选择后一起进入下一关";
      } else if (ui->pending_reward >= 0 &&
                 ui->pending_reward < static_cast<int>(mine.rewards.size())) {
        const auto& card = mine.rewards[ui->pending_reward];
        const auto* entry =
            gallery::CardCatalog::Default().Find(card.card_id);
        if (entry != nullptr) {
          note = entry->name + "\n" + entry->detail;
          if (!card.reason.empty()) note += "\n职业推荐：" + card.reason;
          if (!card.synergy.empty()) note += "\n遗物配合：" + card.synergy;
        }
        msg = "点击「确认选择」加入牌组，或点另一张牌改选";
      } else {
        msg = "点击一张奖励牌查看说明（来自单机卡牌图鉴），再确认加入";
      }
      reward_note->setString(note);
      reward_message->setString(msg);
    } else {
      ui->reward_sig = -1;
      ui->pending_reward = -1;
    }

    // 结算
    if (!reading && (phase == Phase::kVictory || phase == Phase::kDefeat)) {
      result_title->setString(phase == Phase::kVictory ? "通关！" : "远征失败");
      std::string text = "共享金币 " + std::to_string(game.gold()) + "\n";
      for (int i = 0; i < 2; ++i) {
        const auto& m = game.member(i);
        text += std::string(i ? "队友 " : "房主 ") + m.hero_template.name +
                "  生命 " + std::to_string(m.hero ? m.hero->hp() : 0) + "/" +
                std::to_string(m.hero ? m.hero->max_hp() : 0) +
                (m.rematch ? "  已同意再战" : "") + "\n";
      }
      result_text->setString(text);
      again->setVisible(true);
      again->SetEnabled(online && !mine.rematch);
      again->SetText(mine.rematch ? "等待对方" : "再来一局");
    }
  }, 0.05f, "coop_poll");
  return true;
}

}  // namespace sts::scenes
