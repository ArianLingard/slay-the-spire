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

// 第 2、4 战各有两条路。通过后只点亮实际走过的一支。
Vec2 StopPosition(int stage, bool alternate) {
  const float y = stage % 2 ? (alternate ? 373.f : 483.f) : 428.f;
  return {164.f + stage * 238, y};
}

void PaintRoute(DrawNode* pen, const Match& game) {
  pen->clear();
  const Color4F muted(.31f, .36f, .44f, 1);
  auto color = [&](int i, bool alternate) {
    if (i > game.stage()) return i == game.stage() + 1 ? kGold : muted;
    if (i % 2 && game.alternate(i) != alternate) return muted;
    return kMint;
  };
  for (int i : {1, 3}) {
    for (bool other : {false, true}) {
      const auto p = StopPosition(i, other);
      const auto tint = color(i, other);
      pen->drawSegment(StopPosition(i - 1, false), p, 2, tint);
      pen->drawSegment(p, StopPosition(i + 1, false), 2,
          i <= game.stage() && game.alternate(i) == other ? color(i + 1, false) : muted);
    }
  }
  for (int i = 0; i < 5; ++i) {
    for (bool other : {false, true}) {
      if (other && !(i % 2)) continue;
      auto p = StopPosition(i, other);
      pen->drawSolidCircle(p, 23, 0, 36, color(i, other));
      pen->drawSolidCircle(p, 19, 0, 36, kInk);
    }
  }
}

void PaintMonster(DrawNode* pen, int stage, bool alternate) {
  pen->clear();
  const Color4F hide{.64f + .07f * stage, .24f, .28f + .05f * stage, 1};
  const float r = 30.f + stage * 4;
  if (alternate && stage == 3) {
    pen->drawSolidRect({-54, 0}, {54, 80}, kInk);
    for (float x : {-45.f, -15.f, 15.f, 45.f}) {
      pen->drawSolidRect({x - 9, 80}, {x + 9, 96}, kGold);
    }
  }
  if (stage == 4) {
    for (float side : {-1.f, 1.f}) {
      pen->drawTriangle({0, 22}, {side * 109, 101}, {side * 80, 22}, hide);
      pen->drawSegment({0, 22}, {side * 109, 101}, 2, kGold);
    }
  }
  for (int i = 0; i < (stage == 1 && !alternate ? 3 : 1); ++i) {
    const float x = stage == 1 && !alternate ? (i - 1) * 62.f : 0.f;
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
  auto retry = ui::AddSizedButton(this, "重新连接", {190, 42}, {173, 593},
      [room]() { room->Retry(); }, 19);
  if (!retry) return false;
  retry->setVisible(false);
  retry->SetEnabled(false);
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
  auto caption = ui::AddLabel(map, "", 26, ui::TitleColor(), {640, 545});
  auto summary = ui::AddLabel(map, "", 21, ui::TextColor(), {640, 300});
  auto next = ui::AddLabel(map, "", 20, ui::EnergyColor(), {640, 61});
  for (int i = 0; i < 5; ++i) {
    for (bool other : {false, true}) {
      if (other && !(i % 2)) continue;
      const auto p = StopPosition(i, other);
      const auto& stop = other ? (i == 1 ? Match::kFord : Match::kTower) : Match::kRoute[i];
      ui::AddLabel(map, stop.name, 18, ui::TextColor(), {p.x, p.y - 37});
      ui::AddLabel(map, std::to_string(i + 1), 20, ui::TextColor(), p);
    }
  }
  auto chest = DrawNode::create();
  map->addChild(chest);
  chest->drawSolidRect({332, 524}, {393, 564}, kGold);
  chest->drawSolidRect({336, 528}, {389, 560}, {.51f, .23f, .10f, 1});
  chest->drawSegment({332, 545}, {393, 545}, 2, kGold);
  chest->drawSolidRect({356, 536}, {368, 550}, kGold);
  std::array<ui::MenuButton*, 5> rewards{};
  std::array<cocos2d::Label*, 5> hints{};
  struct RewardMenu {
    std::array<char, 5> commands{};
    int phase = -1;
    float delay = 0;
  };
  auto menu = std::make_shared<RewardMenu>();
  for (int i = 0; i < 5; ++i) {
    rewards[i] = ui::AddSizedButton(map, "", {220, 62}, {0, 215},
        [room, menu, i]() {
          if (menu->delay <= 0 && menu->commands[i]) {
            room->Act(menu->commands[i]);
            menu->delay = .35f;
          }
        }, 21);
    hints[i] = ui::AddLabel(map, "", 17, ui::MutedTextColor(), {0, 144});
    if (!rewards[i] || !hints[i]) return false;
    rewards[i]->SetEnabled(false);
  }

  struct Journal {
    int tab = 0;
    int page = 0;
  };
  auto view = std::make_shared<Journal>();
  auto equipment = ui::AddSizedButton(this, "双方遗物", {156, 46}, {707, 661},
      [view]() { view->tab = view->tab == 1 ? 0 : 1; view->page = 0; }, 21);
  auto logs = ui::AddSizedButton(this, "战斗记录", {156, 46}, {885, 661},
      [view]() { view->tab = view->tab == 2 ? 0 : 2; view->page = 0; }, 21);
  auto journal = cocos2d::Node::create();
  addChild(journal);
  auto panel = DrawNode::create();
  journal->addChild(panel);
  panel->drawSolidRect({56, 48}, {1224, 564}, kInk);
  panel->drawRect({56, 48}, {1224, 564}, kGold);
  auto journal_title = ui::AddLabel(journal, "", 24, ui::TitleColor(), {640, 530});
  std::array<cocos2d::Label*, 10> lines{};
  for (int i = 0; i < 10; ++i) {
    lines[i] = ui::AddLeftLabel(journal, "", 19, ui::TextColor(), {102, 482.f - i*38});
    if (!lines[i]) return false;
  }
  auto older = ui::AddSizedButton(journal, "更早", {160, 45}, {355, 88},
      [view]() { ++view->page; }, 20);
  auto newer = ui::AddSizedButton(journal, "更新", {160, 45}, {925, 88},
      [view]() { if (view->page) --view->page; }, 20);
  auto back = ui::AddSizedButton(journal, "返回对局", {180, 45}, {640, 88},
      [view]() { view->tab = 0; }, 20);
  if (!caption || !journal_title || !older || !newer || !back || !equipment || !logs) {
    return false;
  }
  for (auto* button : {older, newer, back, equipment, logs}) {
    button->setVisible(false);
    button->SetEnabled(false);
  }
  journal->setVisible(false);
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
    if (!game.round()) view->tab = 0;
    const bool reading = view->tab != 0;
    for (auto* button : {equipment, logs}) {
      button->setVisible(game.round() != 0);
      button->SetEnabled(game.round() != 0);
    }
    journal->setVisible(reading);
    back->setVisible(reading);
    back->SetEnabled(reading);
    older->setVisible(view->tab == 2);
    newer->setVisible(view->tab == 2);
    if (view->tab != 2) {
      older->SetEnabled(false);
      newer->SetEnabled(false);
    }
    if (reading) {
      for (auto* line : lines) line->setString("");
      if (view->tab == 1) {
        journal_title->setString("已装备遗物   /   按结算优先级排列");
        for (int i : {0, 1}) {
          int row = 5 * i;
          for (const auto& info : game.player(i).relics.EquippedInfo()) {
            if (row >= 5 * (i + 1)) break;
            lines[row++]->setString(std::string(i ? "队友" : "房主") +
                (i == me ? "（你）  " : "（对方）") + info.name + "     " + info.description);
          }
        }
      } else {
        const auto& entries = game.history();
        const int count = static_cast<int>(entries.size());
        const int pages = std::max(1, (count + 9) / 10);
        view->page = std::min(view->page, pages - 1);
        older->SetEnabled(view->page < pages - 1);
        newer->SetEnabled(view->page > 0);
        journal_title->setString("战斗记录   /   第 " + to_string(pages - view->page) +
                                " 页，共 " + to_string(pages) + " 页");
        const int last = count - 10 * view->page;
        const int first = std::max(0, last - 10);
        for (int i = first; i < last; ++i) {
          lines[i - first]->setString(to_string(i + 1) + "    " + entries[i]);
        }
      }
    }
    const bool active = !reading && room->online() && !game.over() && game.turn() == me;
    status->setString((room->idle() ? std::string() : std::string(me ? "你是队友 · " : "你是房主 · ") + mine.hero.name() + "  ·  ") +
                      room->status());
    retry->setVisible(room->can_retry());
    retry->SetEnabled(room->can_retry());
    if (room->can_retry()) retry->SetText(me ? "重新连接" : "恢复房间");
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
    again->SetEnabled(!reading && room->online() && game.finished() && !mine.rematch);
    ready->setVisible(choosing);
    lobby->setVisible(!game.round());
    const bool fighting = !reading && game.round() && !game.camp();
    field->setVisible(fighting);
    map->setVisible(!reading && game.camp());
    if (reading || !game.camp()) {
      menu->phase = -1;
      menu->commands.fill(0);
      for (auto* button : rewards) button->SetEnabled(false);
    }
    end->SetEnabled(active);
    end->setVisible(active);
    if (!fighting) {
      hand->removeAllChildren();
      signature = last_hp = -1;
    }
    if (room->can_retry() && !reading) painted = -1;
    if (reading) return;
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
        PaintRoute(trail, game);
        painted = -2;
      }
      const bool loot = game.looting();
      const bool route = game.routing();
      const int n = loot ? 3 : route ? 2 : 5;
      // 同一排按钮依次用于开箱、营地和岔路，切换时拦截连点。
      if (menu->phase != n) {
        menu->phase = n;
        menu->delay = .35f;
        menu->commands.fill(0);
      } else {
        menu->delay -= dt;
      }
      const bool can_pick = loot ? mine.picked < 0 :
                            route ? me == game.leader() : !mine.reward;
      chest->setVisible(loot);
      caption->setString(loot ? "战利品宝箱   /   每人选择一件遗物" :
          route ? "岔路   /   " + std::string(game.leader() ? "队友" : "房主") + "领路" :
                  "渡口营地   /   休整、磨砺或将一张牌加入牌组");
      auto info = [&](int seat) {
        const auto& p = game.player(seat);
        const std::string pick = loot ? (p.picked < 0 ? "开箱中" : p.offers[p.picked].name) :
                                       Match::Reward(p);
        return std::string(seat ? "队友 " : "房主 ") + p.hero.name() +
            "  " + to_string(p.hero.hp()) + "/" + to_string(p.hero.max_hp()) + "  ·  " + pick;
      };
      summary->setString(info(0) + "          " + info(1));
      for (int i = 0; i < 5; ++i) {
        rewards[i]->setVisible(i < n);
        hints[i]->setVisible(i < n);
        if (i >= n) continue;
        const float x = 640.f + (i - (n - 1) / 2.f) * (n == 5 ? 244 : 390);
        rewards[i]->setPositionX(x);
        hints[i]->setPositionX(x);
        menu->commands[i] = (loot ? "XYZ" : route ? "LU" : "HPBCD")[i];
        rewards[i]->SetEnabled(can_pick && room->online() && menu->delay <= 0);
        if (loot) {
          rewards[i]->SetText(mine.offers[i].name);
          hints[i]->setString(mine.offers[i].description);
        } else if (route) {
          const bool early = !game.stage();
          rewards[i]->SetText(early ? (i ? "浅滩潜猎者" : "渡口狼群") :
                                      (i ? "烽塔守卫" : "灰烬骑士"));
          hints[i]->setString(early ? (i ? "78血 · 起始群攻9" : "90血 · 起始群攻7，偶数轮+2") :
              (i ? "122血 · 起始群攻7，半血+3" : "106血 · 起始群攻9，每三轮+4"));
        } else {
          if (i < 2) {
            rewards[i]->SetText(i ? "磨砺" : "休整");
            hints[i]->setString(i ? "本章每次攻击+2伤" : "恢复20生命");
          } else {
            const auto& card = Match::kCards[mine.choices[i - 2]];
            rewards[i]->SetText(card.name);
            hints[i]->setString(to_string(card.cost) + "费 · " + card.effect);
          }
        }
      }
      next->setString(!room->online() ? "请保留本窗口，房主先恢复房间，队友再重新连接" :
          route && !can_pick ? "等待领队选择下一战" :
          !can_pick ? "已确认，等待对方选择" :
          loot ? "点击领取，双方确定后自动装备。已拥有的遗物不会再出现。" :
          route ? "点击路线带领双方出发，敌人每回合增加 1 点攻击。" :
          "选牌会加入本章牌组，下一战起手可用。点击即确认。");
      return;
    }
    if (painted != game.stage()) {
      painted = game.stage();
      PaintValley(valley, painted);
      PaintHero(actors[0], game.player(0).role);
      PaintHero(actors[1], game.player(1).role);
      PaintMonster(actors[2], painted, game.alternate(painted));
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
    piles->setString("遗物 " + to_string(mine.relics.size()) +
        "    力量 " + to_string(mine.hero.strength()) +
        "    敏捷 " + to_string(mine.hero.dexterity()) +
        "    再生 " + to_string(mine.hero.regeneration()) + "    抽牌堆 " + to_string(mine.draw.size()) + "     弃牌堆 " +
        to_string(mine.discard.size()) + "     磨砺 +" + to_string(mine.power) +
        "    ·    毒伤2，群攻减2，消耗1层");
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
    for (int id : mine.hand) key = key * 16 + id;
    if (game.over()) key = 0;
    if (signature == key) return;
    signature = key;
    hand->removeAllChildren();
    if (!key) return;
    for (int i = 0; i < 3; ++i) {
      const int id = mine.hand[i];
      if (!id) continue;
      const int cost = Match::Cost(id);
      const bool playable = active && mine.hero.CanAfford(cost);
      const auto& spec = Match::kCards[id];
      auto* card = ui::CardView::Create(spec.name, cost, spec.kind(), spec.effect, playable,
          false, [room, i]() {
            room->Act(static_cast<char>('0' + i));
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
