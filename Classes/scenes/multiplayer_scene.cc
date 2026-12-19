// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifdef _WIN32
#include "lan_room.h"
#endif
#include "scenes/multiplayer_scene.h"
#include "ui/text_input.h"
#include <memory>

#include <new>

#include "cocos2d.h"
#include "scenes/scene_manager.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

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
  ui::AddSizedButton(this, "返回主菜单", {185, 46}, {1150, 661},
                     []() { GoTo(SceneId::kMainMenu); }, 22);
#ifndef _WIN32
  ui::AddHeading(this, "局域网初版暂支持 Windows");
#else
  auto room = std::make_shared<coop::Room>();
  ui::AddLeftLabel(this, "双人协作  /  守门人", 36, ui::TitleColor(), {64, 660});
  auto status = ui::AddLabel(this, "", 22, ui::EnergyColor(), {640, 594});
  auto lobby = cocos2d::Node::create();
  addChild(lobby);
  auto input = ui::TextInput::Create({330, 56}, "127.0.0.1", "房主 IPv4", 15, false, {});
  if (!input || !status) return false;
  input->setPosition(640, 454);
  lobby->addChild(input);
  auto host = ui::AddSizedButton(lobby, "创建房间", {204, 56}, {330, 454},
                                 [room]() { room->Open(true, ""); }, 25);
  auto join = ui::AddSizedButton(lobby, "加入房间", {204, 56}, {950, 454},
                                 [room, input]() { room->Open(false, input->text()); }, 25);
  auto ready = ui::AddButton(lobby, "准备", {640, 320}, [room]() { room->Act('R'); });
  auto seats = ui::AddLabel(lobby, "", 24, ui::TextColor(), {640, 235});
  ui::AddLabel(lobby, "房主为战士，队友为护卫。双方依次行动，任意一人倒下则失败。",
               23, ui::MutedTextColor(), {640, 140});
  ui::AddLabel(lobby, "同机测试用 127.0.0.1  ·  两台电脑请填房主局域网 IPv4",
               20, ui::MutedTextColor(), {640, 89});
  auto field = cocos2d::Node::create();
  addChild(field);
  field->setVisible(false);
  auto enemy = ui::AddLabel(field, "", 32, ui::TitleColor(), {640, 508});
  auto left = ui::AddLabel(field, "", 25, ui::TextColor(), {325, 402});
  auto right = ui::AddLabel(field, "", 25, ui::TextColor(), {955, 402});
  auto event = ui::AddLabel(field, "", 23, ui::MutedTextColor(), {640, 325});
  auto phase = ui::AddLabel(field, "", 29, ui::EnergyColor(), {640, 252});
  std::array<ui::MenuButton*, 3> cards{};
  for (int i = 0; i < 3; ++i) {
    cards[i] = ui::AddSizedButton(field, "手牌", {316, 80}, {186.0f + 332 * i, 149},
        [room, i]() { room->Act(static_cast<char>('0' + i)); }, 23);
    if (!cards[i]) return false;
  }
  auto end = ui::AddSizedButton(field, "结束行动", {196, 80}, {1140, 149},
                                [room]() { room->Act('E'); }, 24);
  auto piles = ui::AddLabel(field, "", 21, ui::MutedTextColor(), {640, 55});
  if (!host || !join || !ready || !seats || !enemy || !left ||
      !piles || !right || !event || !phase || !end) return false;
  ready->SetEnabled(false);
  for (auto* card : cards) card->SetEnabled(false);
  end->SetEnabled(false);

  // 主线程非阻塞收发；场景移除后回调和房间一起释放
  schedule([=](float dt) {
    room->Poll(dt);
    const auto& game = room->match();
    const int me = room->seat();
    const auto& mine = game.player(me);
    const bool active = room->online() && !game.over() && game.turn() == me;
    status->setString((room->idle() ? std::string() : "你是" + mine.hero.name() + "  ·  ") +
                      room->status());
    input->setVisible(!game.round());
    lobby->setVisible(!game.round());
    field->setVisible(game.round() != 0);
    if (!game.round()) {
      host->SetEnabled(room->idle());
      join->SetEnabled(room->idle());
      ready->SetEnabled(room->online() && !mine.ready);
      ready->SetText(mine.ready ? "已准备" : "准备");
      seats->setString(std::string("战士 · ") + (game.player(0).ready ? "已准备" : "未准备") +
                       "         护卫 · " + (game.player(1).ready ? "已准备" : "未准备"));
      return;
    }
    ready->SetEnabled(false);
    using std::to_string;
    enemy->setString("守门人    " + to_string(game.hp()) + " / 86" +
        (game.over() ? "" : "       意图 · 对双方各造成 " + to_string(game.intent()) + " 伤害"));
    for (int i = 0; i < 2; ++i) {
      const auto& h = game.player(i).hero;
      (i ? right : left)->setString(h.name() + (i == me ? "（你）" : "（队友）") +
          "  生命 " + to_string(h.hp()) + "  盾 " + to_string(h.block()) +
          "  能量 " + to_string(h.energy()));
    }
    piles->setString("我的抽牌堆 " + to_string(mine.draw.size()) +
                     "    弃牌堆 " + to_string(mine.discard.size()) +
                     "      ·      护卫结束后敌人攻击，下轮清盾并补满能量");
    event->setString(game.event());
    if (game.over()) {
      phase->setString(game.hp() == 0 ? "协作胜利 · 守门人已倒下" : "战斗失败 · 有队员倒下");
    } else if (!room->online()) {
      phase->setString("连接中断，战斗已停止");
    } else {
      phase->setString("第 " + to_string(game.round()) + " 回合  ·  " +
                       (active ? "轮到你出牌" : "等待队友行动"));
    }
    for (int i = 0; i < 3; ++i) {
      const int id = mine.hand[i];
      cards[i]->SetText(coop::Match::Card(id));
      cards[i]->SetEnabled(active && id && mine.hero.CanAfford(coop::Match::Cost(id)));
    }
    end->SetEnabled(active);
  }, 0.05f, "coop_poll");
#endif
  return true;
}

}  // namespace sts::scenes
