// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#ifdef _WIN32
#include "lan_room.h"
#endif
#include "scenes/multiplayer_scene.h"
#include "ui/card_view.h"
#include "ui/hp_bar.h"
#include "ui/text_input.h"
#include <memory>

#include <new>

#include "cocos2d.h"
#include "scenes/scene_manager.h"
#include "ui/scene_widgets.h"
#include "ui/ui_theme.h"

namespace sts::scenes {

#ifdef _WIN32
namespace {

using cocos2d::Color4F;
using cocos2d::DrawNode;
using cocos2d::Vec2;
using coop::Match;

const Color4F kGold{1.0f, .77f, .39f, 1};
const Color4F kInk{.08f, .10f, .18f, 1};
const Color4F kMint{.31f, .88f, .76f, 1};

// 图形只负责显示，数值始终来自 Match。
void PaintValley(DrawNode* pen, int stage) {
  pen->clear();
  const float heat = .04f * stage;
  pen->drawSolidRect({36, 354}, {1244, 563}, {.12f + heat, .17f, .27f, 1});
  pen->drawSolidCircle({815, 494}, 48, 0, 56, {.98f, .68f - heat, .38f, 1});
  for (int i = 0; i < 9; ++i) {
    const float x = 36 + 134.0f * i;
    const float y = 472.0f + (i * 41 + 23 * stage) % 77;
    pen->drawTriangle({x, 369}, {x + 67, y}, {x + 135, 369},
                           {.14f + heat, .21f, .31f, 1});
  }
  for (int i = 0; i < 7; ++i) {
    const float x = 36 + 172.0f * i;
    pen->drawTriangle({x, 355}, {x + 84, 434.0f + i % 3 * 19},
                           {x + 174, 355}, kInk);
  }
  pen->drawSolidRect({36, 354}, {1244, 412}, kInk);
  pen->drawSegment({36, 412}, {1244, 412}, 1, kGold);
}

void PaintHero(DrawNode* pen, char role) {
  pen->clear();
  const Color4F coat = role == 'W' ? Color4F(.86f, .32f, .22f, 1) :
                       role == 'G' ? Color4F(.30f, .61f, .92f, 1) : kMint;
  pen->drawTriangle({-44, 1}, {-8, 71}, {17, 8}, coat);
  for (float x : {-10.f, 10.f}) pen->drawSegment({0, 33}, {x, 6}, 5, kInk);
  pen->drawSolidRect({-15, 24}, {15, 56}, coat);
  pen->drawSolidCircle({0, 64}, 19, 0, 24, coat);
  pen->drawSolidRect({-8, 57}, {19, 68}, kInk);
  pen->drawSegment({6, 63}, {14, 63}, 1.6f, kGold);
  if (role == 'G') {
    pen->drawSolidCircle({24, 35}, 22, 0, 24, kGold);
    pen->drawSolidCircle({24, 35}, 18, 0, 24, kInk);
    pen->drawSolidCircle({24, 35}, 8, 0, 12, coat);
  } else {
    pen->drawSegment({11, 31}, {27, 47}, 4, kGold);
    pen->drawTriangle({19, 47}, {29, 39}, {role == 'A' ? 48.f : 66.f, 83},
                           role == 'A' ? kMint : Color4F::WHITE);
    if (role == 'A') pen->drawTriangle({-24, 64}, {-12, 94}, {17, 69}, coat);
  }
}

void PaintMonster(DrawNode* pen, int stage) {
  pen->clear();
  const Color4F hide{.64f + .07f * stage, .24f, .28f + .05f * stage, 1};
  const float r = 30.f + stage * 4;
  if (stage == 4) {
    for (float side : {-1.f, 1.f}) {
      pen->drawTriangle({0, 22}, {side * 109, 101}, {side * 80, 22}, hide);
      pen->drawSegment({0, 22}, {side * 109, 101}, 2, kGold);
    }
  }
  for (int i = 0; i < (stage == 1 ? 3 : 1); ++i) {
    const float x = stage == 1 ? (i - 1) * 62.f : 0.f;
    pen->drawSolidCircle({x, r}, r, 0, stage == 2 ? 8 : 24, hide);
    for (float s : {-1.f, 1.f}) {
      pen->drawTriangle({x + s * r, r}, {x + s * r, 2*r + 13},
                             {x, r * 1.5f}, stage >= 3 ? kGold : hide);
      pen->drawSegment({x + s * 7, r}, {x + s * 18, r + 5}, 3, kInk);
    }
    pen->drawTriangle({x-8, r-10}, {x+8, r-10}, {x, r-19}, kGold);
  }
}

}  // namespace
#endif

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
  ui::AddLeftLabel(this, "双人协作  /  烬河远征", 36, ui::TitleColor(), {64, 660});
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
  std::array<ui::MenuButton*, 3> roles{};
  const char* names[] = {"战士 · 首攻加2盾", "护卫 · 开战加5盾", "刺客 · 首次毒刃多1毒"};
  for (int i = 0; i < 3; ++i) {
    roles[i] = ui::AddSizedButton(lobby, names[i], {325, 60}, {285.0f + 355 * i, 454},
        [room, i]() { room->Act("WGA"[i]); }, 23);
    if (!roles[i]) return false;
    roles[i]->setVisible(false);
    roles[i]->SetEnabled(false);
  }
  auto ready = ui::AddButton(lobby, "准备", {640, 320}, [room]() { room->Act('R'); });
  auto seats = ui::AddLabel(lobby, "", 24, ui::TextColor(), {640, 235});
  ui::AddLabel(lobby, "连接后选角，可重复。准备后锁定角色，房主先行动。任意一人倒下则失败。",
               23, ui::MutedTextColor(), {640, 140});
  ui::AddLabel(lobby, "同机测试用 127.0.0.1  ·  两台电脑请填房主局域网 IPv4",
               20, ui::MutedTextColor(), {640, 89});
  auto field = cocos2d::Node::create();
  addChild(field);
  field->setVisible(false);
  auto valley = DrawNode::create();
  field->addChild(valley);
  std::array<DrawNode*, 3> actors{};
  std::array<ui::HpBar*, 3> bars{};
  std::array<cocos2d::Label*, 3> labels{};
  for (int i = 0; i < 3; ++i) {
    const float x = i == 2 ? 1020.f : 215.f + i * 350;
    actors[i] = DrawNode::create();
    actors[i]->setPosition(x, 414);
    field->addChild(actors[i]);
    bars[i] = ui::HpBar::Create({252, 24});
    if (!bars[i]) return false;
    bars[i]->setPosition(x, 376);
    field->addChild(bars[i]);
    labels[i] = ui::AddLabel(field, "", 19, ui::TextColor(), {x, 542});
    if (!labels[i]) return false;
  }
  auto event = ui::AddLabel(field, "", 18, ui::MutedTextColor(), {640, 321});
  auto phase = ui::AddLabel(field, "", 24, ui::EnergyColor(), {640, 269});
  auto hand = cocos2d::Node::create();
  field->addChild(hand);
  auto end = ui::AddSizedButton(field, "结束行动", {196, 68}, {1040, 149},
                                [room]() { room->Act('E'); }, 24);
  auto again = ui::AddSizedButton(field, "再来一局", {340, 76}, {640, 149},
                                  [room]() { room->Act('N'); }, 24);
  auto piles = ui::AddLabel(field, "", 19, ui::MutedTextColor(), {640, 36});
  auto map = cocos2d::Node::create();
  addChild(map);
  auto trail = DrawNode::create();
  map->addChild(trail);
  ui::AddLabel(map, "渡口营地   /   两人各选一项，随后共同出发", 26,
               ui::TitleColor(), {640, 552});
  auto summary = ui::AddLabel(map, "", 21, ui::TextColor(), {640, 292});
  auto next = ui::AddLabel(map, "", 22, ui::EnergyColor(), {640, 88});
  for (int i = 0; i < 5; ++i) {
    const float x = 164.f + i * 238;
    const float y = 406.f + 54 * (i % 2);
    ui::AddLabel(map, Match::kRoute[i].name, 20, ui::TextColor(), {x, y - 48});
    ui::AddLabel(map, std::to_string(i + 1), 22, ui::TextColor(), {x, y});
  }
  std::array<ui::MenuButton*, 3> rewards{};
  const char* options[] = {"休整  ·  回复20生命", "磨砺  ·  每次攻击+2伤",
                           "战技  ·  加入破浪牌"};
  for (int i = 0; i < 3; ++i) {
    rewards[i] = ui::AddSizedButton(map, options[i], {324, 70}, {282.f + 358*i, 199},
        [room, i]() { room->Act("HPB"[i]); }, 22);
    if (!rewards[i]) return false;
    rewards[i]->SetEnabled(false);
  }
  ui::AddLabel(map, "强化保留到本章结束。破浪耗1能量，造成12伤害并获得4盾。",
               18, ui::MutedTextColor(), {640, 138});
  if (!host || !join || !ready || !seats || !piles || !event || !phase ||
      !end || !again || !summary || !next) return false;
  map->setVisible(false);
  ready->SetEnabled(false);
  end->SetEnabled(false);
  again->SetEnabled(false);

  // 仅在关卡或手牌变化时重绘，避免每次网络轮询都创建卡牌。
  schedule([=, painted = -1, signature = -1, last_hp = -1](float dt) mutable {
    using std::to_string;
    room->Poll(dt);
    const auto& game = room->match();
    const int me = room->seat();
    const auto& mine = game.player(me);
    const bool active = room->online() && !game.over() && game.turn() == me;
    status->setString((room->idle() ? std::string() : std::string(me ? "你是队友 · " : "你是房主 · ") + mine.hero.name() + "  ·  ") +
                      room->status());
    const bool choosing = room->online() && !game.round();
    input->setVisible(room->idle());
    host->setVisible(room->idle());
    join->setVisible(room->idle());
    host->SetEnabled(room->idle());
    join->SetEnabled(room->idle());
    for (auto* role : roles) {
      role->setVisible(choosing);
      role->SetEnabled(choosing && !mine.ready);
    }
    again->setVisible(game.finished());
    again->SetEnabled(room->online() && game.finished() && !mine.rematch);
    ready->setVisible(choosing);
    lobby->setVisible(!game.round());
    const bool fighting = game.round() && !game.camp();
    field->setVisible(fighting);
    map->setVisible(game.camp());
    for (auto* button : rewards) {
      button->SetEnabled(room->online() && game.camp() && !mine.reward);
    }
    end->SetEnabled(active);
    end->setVisible(active);
    if (!fighting) {
      hand->removeAllChildren();
      signature = last_hp = -1;
    }
    if (!game.round()) {
      painted = -1;
      ready->SetEnabled(choosing && !mine.ready);
      ready->SetText(mine.ready ? "已准备" : "准备");
      const auto& first = game.player(0);
      const auto& second = game.player(1);
      seats->setString(choosing ? "房主 · " + first.hero.name() +
          (first.ready ? " 已准备" : " 未准备") + "       队友 · " + second.hero.name() +
          (second.ready ? " 已准备" : " 未准备") : "");
      return;
    }
    ready->SetEnabled(false);
    if (game.camp()) {
      if (painted != -2) {
        trail->clear();
        Vec2 previous;
        for (int i = 0; i < 5; ++i) {
          const Vec2 pos{164.f + i * 238, 406.f + 54 * (i % 2)};
          const auto color = i <= game.stage() ? kMint :
              (i == game.stage() + 1 ? kGold : Color4F(.38f, .42f, .50f, 1));
          if (i) trail->drawSegment(previous, pos, 2, color);
          previous = pos;
        }
        for (int i = 0; i < 5; ++i) {
          const Vec2 pos{164.f + i * 238, 406.f + 54 * (i % 2)};
          const auto color = i <= game.stage() ? kMint :
              (i == game.stage() + 1 ? kGold : Color4F(.38f, .42f, .50f, 1));
          trail->drawSolidCircle(pos, 27, 0, 36, color);
          trail->drawSolidCircle(pos, 23, 0, 36, kInk);
        }
        painted = -2;
      }
      auto info = [&](int seat) {
        const auto& p = game.player(seat);
        return std::string(seat ? "队友 " : "房主 ") + p.hero.name() +
            "  " + to_string(p.hero.hp()) + "/" + to_string(p.hero.max_hp()) +
            "  ·  " + Match::Reward(p.reward);
      };
      summary->setString(info(0) + "          " + info(1));
      next->setString(std::string(mine.reward ? "等待对方选择    " : "本战胜利    ") +
          "下一战   " + Match::kRoute[game.stage() + 1].name);
      return;
    }
    if (painted != game.stage()) {
      painted = game.stage();
      PaintValley(valley, painted);
      PaintHero(actors[0], game.player(0).role);
      PaintHero(actors[1], game.player(1).role);
      PaintMonster(actors[2], painted);
    }
    if (last_hp > game.hp()) {
      actors[2]->stopAllActions();
      actors[2]->setPositionX(1020);
      actors[2]->runAction(cocos2d::Sequence::create(
          cocos2d::MoveBy::create(.06f, {12, 0}),
          cocos2d::MoveBy::create(.11f, {-12, 0}), nullptr));
    }
    last_hp = game.hp();
    for (int i : {0, 1}) {
      const auto& h = game.player(i).hero;
      labels[i]->setString(h.name() + (me == i ? "（你）" : "（对方）") +
          "  盾 " + to_string(h.block()) + "   能量 " + to_string(h.energy()));
      bars[i]->SetValue(h.hp(), h.max_hp(), h.block());
    }
    bars[2]->SetValue(game.hp(), game.enemy().life, 0);
    labels[2]->setString(std::string(game.enemy().name) + "   毒 " +
        to_string(game.poison()) + (game.over() ? "" : "   群攻 " + to_string(game.intent())));
    piles->setString("抽牌堆 " + to_string(mine.draw.size()) + "     弃牌堆 " +
        to_string(mine.discard.size()) + "     磨砺 +" + to_string(mine.power) +
        "       ·       敌人中毒时扣2血，本次攻击减2，消耗1层");
    event->setString(game.event());
    const auto progress = "第 " + to_string(game.stage() + 1) + " / 5 战   ·   ";
    if (game.finished()) {
      again->SetText(mine.rematch ? "等待对方同意" :
          (game.player(1 - me).rematch ? "接受再战" : "再来一章"));
      phase->setString(game.hp() == 0 ? "烬河远征通关   ·   五战全胜" :
          progress + "队员倒下，远征结束");
    } else {
      phase->setString(progress + "第 " + to_string(game.round()) + " 回合   ·   " +
          (!room->online() ? "连接中断" : active ? "轮到你出牌" : "等待对方行动"));
    }
    int key = active ? 10 + mine.hero.energy() : 1;
    for (int id : mine.hand) key = key * 10 + id;
    if (game.over()) key = 0;
    if (signature == key) return;
    signature = key;
    hand->removeAllChildren();
    if (!key) return;
    const char* titles[] = {"", "打击", "防御", "重击", "守望", "毒刃", "破浪"};
    const char* effects[] = {"", "6 伤害", "6 护盾", "14 伤害", "双方加8盾", "4伤 + 1毒", "12伤 + 4盾"};
    for (int i = 0; i < 3; ++i) {
      const int id = mine.hand[i];
      if (!id) continue;
      const int cost = Match::Cost(id);
      const bool playable = active && mine.hero.CanAfford(cost);
      auto kind = id == 2 || id == 4 ? combat::CardKind::kSkill : combat::CardKind::kActive;
      auto* card = ui::CardView::Create(titles[id], cost, kind, effects[id], playable,
          false, [room, i, playable]() {
            if (playable) room->Act(static_cast<char>('0' + i));
          });
      if (!card) continue;
      card->setPosition(480.f + i * 160, 149);
      hand->addChild(card);
    }
  }, 0.05f, "coop_poll");
#endif
  return true;
}

}  // namespace sts::scenes
