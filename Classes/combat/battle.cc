// Copyright 2026 The Spire Echoes Authors.
// Licensed under the MIT License.

#include "combat/battle.h"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace sts::combat {

namespace {

std::string EnemyNames(const std::vector<std::unique_ptr<Enemy>>& enemies) {
  std::string names;
  for (const auto& enemy : enemies) {
    if (!names.empty()) {
      names += "、";
    }
    names += enemy->name();
  }
  return names;
}

}  // namespace

Battle::Battle(Hero& hero, Deck& deck,
               std::vector<std::unique_ptr<Enemy>> enemies,
               RelicManager* relics)
    : Battle(std::vector<BattleHero>{{&hero, &deck, relics}},
             std::move(enemies)) {}

Battle::Battle(std::vector<BattleHero> party,
               std::vector<std::unique_ptr<Enemy>> enemies)
    : enemies_(std::move(enemies)) {
  seats_ = std::min(static_cast<int>(party.size()), kMaxSeats);
  for (int i = 0; i < seats_; ++i) {
    heroes_[i] = party[i].hero;
    decks_[i] = party[i].deck;
    relics_[i] = party[i].relics;
  }
  if (seats_ == 0) {
    seats_ = 1;
  }
}

void Battle::SetOnChanged(std::function<void()> on_changed) {
  on_changed_ = std::move(on_changed);
}

void Battle::Notify() const {
  if (on_changed_) {
    on_changed_();
  }
}

BattleSummary Battle::summary(int seat) const {
  BattleSummary summary;
  const int at = std::max(0, std::min(seat, seats_ - 1));
  summary.turns = turn_;
  summary.cards_played = cards_played_[at];
  summary.enemies_defeated = enemies_defeated_;
  summary.hero_hp_at_start = hero_hp_at_start_[at];
  summary.hero_hp_lost =
      std::max(0, hero_hp_at_start_[at] - heroes_[at]->hp());
  return summary;
}

bool Battle::AnyHeroDead() const {
  for (int i = 0; i < seats_; ++i) {
    if (!heroes_[i]->IsAlive()) {
      return true;
    }
  }
  return false;
}

void Battle::GrantStrength(int seat, int amount, int turns) {
  if (phase_ != BattlePhase::kSetup || seat < 0 || seat >= seats_) {
    return;
  }
  bonus_strength_[seat] = std::max(0, amount);
  bonus_strength_turns_[seat] = std::max(0, turns);
}

void Battle::Start() {
  if (phase_ != BattlePhase::kSetup) {
    return;
  }
  for (int i = 0; i < seats_; ++i) {
    hero_hp_at_start_[i] = heroes_[i]->hp();
  }
  std::string party;
  for (int i = 0; i < seats_; ++i) {
    if (i > 0) party += "、";
    party += heroes_[i]->name();
  }
  log_.Add("战斗开始：" + party + " 对阵 " + EnemyNames(enemies_));
  for (int i = 0; i < seats_; ++i) {
    decks_[i]->Reset();
    if (bonus_strength_[i] > 0 && bonus_strength_turns_[i] > 0) {
      heroes_[i]->AddStrength(bonus_strength_[i]);
      log_.Add(heroes_[i]->name() + " 的伤害 +" +
               std::to_string(bonus_strength_[i]) + "，持续 " +
               std::to_string(bonus_strength_turns_[i]) + " 回合");
    }
  }
  for (auto& enemy : enemies_) {
    enemy->RefillFlying();
    enemy->ChooseNextIntent(*heroes_[0]);
  }
  BeginRound();
}

void Battle::BeginRound() {
  phase_ = BattlePhase::kPlayerTurn;
  ++turn_;
  // Every round living flyers regain their flying layers.
  for (auto& enemy : enemies_) {
    enemy->RefillFlying();
  }
  for (int seat = 0; seat < seats_; ++seat) {
    BeginSeatTurn(seat);
    if (phase_ != BattlePhase::kPlayerTurn) {
      return;
    }
  }
  active_ = 0;
  Notify();
}

void Battle::BeginSeatTurn(int seat) {
  Hero& hero = *heroes_[seat];
  play_context_[seat] = CardPlayContext();
  // Snapshot before start-of-turn effects.
  if (turn_ > 1) {
    play_context_[seat].previous_hp_loss =
        hero.total_hp_lost() - loss_at_turn_start_[seat];
  }
  loss_at_turn_start_[seat] = hero.total_hp_lost();
  if (bonus_strength_[seat] > 0 && turn_ == bonus_strength_turns_[seat] + 1) {
    hero.RemoveStrength(bonus_strength_[seat]);
    bonus_strength_[seat] = 0;
    log_.Add(hero.name() + " 的伤害加成消失了");
  }

  // Poison turns on the -2 attack penalty for this turn; burn costs 2 hp.
  const bool was_poisoned = hero.poison() > 0;
  hero.TickPoison();
  if (was_poisoned) {
    log_.Add(hero.name() + " 中毒发作，本回合每段攻击伤害 -2（剩余 " +
             std::to_string(hero.poison()) + " 回合）");
  }
  const int burn_damage = hero.TickBurn();
  if (burn_damage > 0) {
    log_.Add(hero.name() + " 受到 " + std::to_string(burn_damage) +
             " 点灼烧伤害（剩余 " + std::to_string(hero.burn()) +
             " 回合）");
  }
  if (!hero.IsAlive()) {
    phase_ = BattlePhase::kDefeat;
    log_.Add(hero.name() + " 被烧倒了，战斗失败");
    last_message_ = "战斗失败……";
    return;
  }

  const bool frozen = hero.ConsumeFreeze();
  // OnTurnStart checks fortify before the last stack is consumed.
  hero.OnTurnStart();
  RelicManager* relics = relics_[seat];
  // 首回合清盾后再结算开战遗物
  if (turn_ == 1 && relics != nullptr) {
    relics->OnBattleStart(hero, log_);
  }
  if (relics != nullptr) relics->OnTurnStart(hero, log_);
  const bool fortified = hero.ConsumeFortify();
  attack_locked_[seat] = frozen || fortified;
  attack_lock_reason_[seat] = frozen && fortified ? "冰冻和固守"
                                            : fortified ? "固守" : "冰冻";
  int drawn = decks_[seat]->Draw(kCardsPerTurn);
  if (relics != nullptr) {
    const bool first = turn_ == 1 && relics->HasRelic(RelicId::kNotebook);
    const bool even = turn_ % 2 == 0 && relics->HasRelic(RelicId::kAtlas);
    if (first || even) {
      const int extra = decks_[seat]->Draw(1);
      drawn += extra;
      log_.Add(std::string("[遗物] ") + (first ? "旧手札" : "星图卷") +
               "：额外抽牌" + std::to_string(extra) + "张");
    }
  }
  log_.Add("第 " + std::to_string(turn_) + " 回合：" + hero.name() +
           " 恢复能量至 " + std::to_string(hero.energy()) + "，抽 " +
           std::to_string(drawn) + " 张牌");
  last_message_ = "第 " + std::to_string(turn_) + " 回合，轮到你了";
  if (attack_locked_[seat]) {
    log_.Add(hero.name() + " " + attack_lock_reason_[seat] +
             "，本回合无法使用主动牌");
    last_message_ += "（" + attack_lock_reason_[seat] + "：无法使用主动牌）";
  }
}

std::vector<std::unique_ptr<Enemy>> Battle::SpawnReplacements(
    const Enemy& dead) {
  std::vector<std::unique_ptr<Enemy>> spawned;
  for (const EnemySpec& spec : dead.on_death()) {
    std::unique_ptr<Enemy> enemy = MakeEnemy(spec, spawn_seed_++);
    if (enemy == nullptr) {
      continue;
    }
    log_.Add(enemy->name() + " 从 " + dead.name() + " 的残骸中分裂出来");
    enemy->RefillFlying();
    enemy->ChooseNextIntent(*heroes_[0]);
    spawned.push_back(std::move(enemy));
  }
  return spawned;
}

void Battle::RemoveDeadEnemies() {
  // Survivors keep their order; whatever a dead enemy splits into takes its
  // place in the line.
  std::vector<std::unique_ptr<Enemy>> kept;
  for (std::unique_ptr<Enemy>& enemy : enemies_) {
    if (enemy->IsAlive()) {
      kept.push_back(std::move(enemy));
      continue;
    }
    log_.Add(enemy->name() + " 被击败");
    ++enemies_defeated_;
    for (std::unique_ptr<Enemy>& spawned : SpawnReplacements(*enemy)) {
      kept.push_back(std::move(spawned));
    }
  }
  enemies_ = std::move(kept);
}

PlayResult Battle::TryPlayCard(std::size_t hand_index, Target target) {
  return TryPlayCard(0, hand_index, target);
}

PlayResult Battle::TryPlayCard(int seat, std::size_t hand_index, Target target) {
  if (IsOver()) {
    last_message_ = "战斗已经结束";
    Notify();
    return PlayResult::kBattleEnded;
  }
  if (phase_ != BattlePhase::kPlayerTurn) {
    last_message_ = "现在不是你的回合";
    Notify();
    return PlayResult::kNotPlayerTurn;
  }
  if (seat != active_) {
    last_message_ = "请等待对方结束行动";
    Notify();
    return PlayResult::kNotPlayerTurn;
  }
  if (awaiting_redraw(seat)) {
    last_message_ = "请先选择一张手牌重抽";
    Notify();
    return PlayResult::kAwaitingRedraw;
  }
  Hero& hero = *heroes_[seat];
  Deck& deck = *decks_[seat];
  const Card* card = deck.CardAt(hand_index);
  if (card == nullptr) {
    last_message_ = "没有这张牌";
    Notify();
    return PlayResult::kInvalidHandIndex;
  }
  if (target.side != card->target()) {
    last_message_ = "「" + card->name() + "」只能对" +
                    (card->target() == TargetSide::kEnemy
                         ? "敌人"
                         : (card->ally_target() ? "自己或队友" : "自己")) +
                    "使用";
    Notify();
    return PlayResult::kInvalidTarget;
  }
  if (target.side == TargetSide::kEnemy &&
      target.enemy_index >= enemies_.size()) {
    last_message_ = "这个敌人已经不在场上";
    Notify();
    return PlayResult::kInvalidTarget;
  }
  // 目标为英雄时默认是自己；联机可以点队友，但只有可施加给队友的牌合法。
  int target_seat = seat;
  if (target.side == TargetSide::kHero) {
    target_seat = target.hero_seat < 0 ? seat : target.hero_seat;
    if (target_seat >= seats_ || heroes_[target_seat] == nullptr) {
      last_message_ = "没有这名英雄";
      Notify();
      return PlayResult::kInvalidTarget;
    }
    if (target_seat != seat && !card->ally_target()) {
      last_message_ = "「" + card->name() + "」只能对自己使用";
      Notify();
      return PlayResult::kInvalidTarget;
    }
    if (!heroes_[target_seat]->IsAlive()) {
      last_message_ = "目标英雄已经倒下";
      Notify();
      return PlayResult::kInvalidTarget;
    }
  }
  if (attack_locked_[seat] && card->kind() == CardKind::kActive) {
    last_message_ = attack_lock_reason_[seat] + "中，本回合无法使用主动牌「" +
                    card->name() + "」";
    Notify();
    return PlayResult::kAttackLocked;
  }
  if (!hero.CanAfford(card->cost())) {
    last_message_ = "能量不足：「" + card->name() + "」需要 " +
                    std::to_string(card->cost()) + " 点，当前只有 " +
                    std::to_string(hero.energy()) + " 点";
    Notify();
    return PlayResult::kNotEnoughEnergy;
  }
  if (card->requires_spare_energy() &&
      hero.energy() - card->cost() <= 0) {
    last_message_ = "「" + card->name() + "」需要本回合还有能量留存：打出后" +
                    std::string("至少剩 1 点能量（当前能量 ") +
                    std::to_string(hero.energy()) + "，费用 " +
                    std::to_string(card->cost()) + "）";
    Notify();
    return PlayResult::kRequirementUnmet;
  }

  const std::string card_name = card->name();
  const CardKind card_kind = card->kind();

  // A choice card leaves the hand without resolving an effect; the player
  // then picks the card to redraw.
  if (card->requires_card_choice()) {
    hero.SpendEnergy(card->cost());
    std::unique_ptr<Card> played = deck.TakeCard(hand_index);
    if (deck.hand_size() == 0) {
      deck.Discard(std::move(played));
      log_.Add(hero.name() + " 使用「" + card_name +
               "」，但手牌已空，无法重抽");
      last_message_ = "使用了「" + card_name + "」";
    } else {
      pending_choice_card_[seat] = std::move(played);
      log_.Add(hero.name() + " 使用「" + card_name + "」，选择一张手牌重抽");
      last_message_ = "选择一张手牌重抽";
    }
    RecordCardPlayed(seat, {card_kind});
    Notify();
    return awaiting_redraw(seat) ? PlayResult::kAwaitingRedraw : PlayResult::kOk;
  }

  std::vector<Combatant*> victims;
  if (target.side == TargetSide::kHero) {
    victims.push_back(heroes_[target_seat]);
  } else if (card->scope() == TargetScope::kAllEnemies) {
    for (const auto& enemy : enemies_) {
      victims.push_back(enemy.get());
    }
  } else if (card->scope() == TargetScope::kTargetAndBehind) {
    victims.push_back(enemies_[target.enemy_index].get());
    const std::size_t behind = target.enemy_index + 1;
    if (behind < enemies_.size()) {
      victims.push_back(enemies_[behind].get());
    }
  } else {
    victims.push_back(enemies_[target.enemy_index].get());
  }
  // 对比实际状态，闪避或已被击败的目标不会误触发遗物
  struct BeforePlay {
    int poison;
    int freeze;
    int burn;
  };
  std::vector<BeforePlay> before;
  before.reserve(enemies_.size());
  for (const auto& enemy : enemies_) {
    before.push_back({enemy->poison(), enemy->freeze(), enemy->burn()});
  }
  deck.PlayCard(hand_index, hero, victims, log_, play_context_[seat]);
  RelicCardEvent event{card_kind};
  last_message_ = "使用了「" + card_name + "」";
  for (std::size_t i = 0; i < enemies_.size(); ++i) {
    auto& enemy = *enemies_[i];
    if (!enemy.IsAlive()) continue;
    if (!event.poisoned && enemy.poison() > before[i].poison) {
      event.poisoned = &enemy;
    }
    if (enemy.freeze() > before[i].freeze || enemy.burn() > before[i].burn) {
      event.applied_element = true;
    }
  }
  RecordCardPlayed(seat, event);
  RemoveDeadEnemies();
  if (!hero.IsAlive()) {
    phase_ = BattlePhase::kDefeat;
    log_.Add(hero.name() + " 倒下了，战斗失败");
    last_message_ = "战斗失败……";
    Notify();
    return PlayResult::kOk;
  }
  if (enemies_.empty()) {
    FinishVictory();
  }
  Notify();
  return PlayResult::kOk;
}

// 普通牌和重抽牌共用一次记账，选择重抽目标时不会再次触发
void Battle::RecordCardPlayed(int seat, const RelicCardEvent& event) {
  if (event.kind == CardKind::kActive) {
    ++play_context_[seat].attacks_played_this_turn;
  } else if (event.kind == CardKind::kSkill) {
    ++play_context_[seat].skills_played_this_turn;
  }
  ++play_context_[seat].cards_played_this_turn;
  ++cards_played_[seat];
  if (relics_[seat] && heroes_[seat]->IsAlive()) {
    relics_[seat]->OnCardPlayed(event, *heroes_[seat], log_);
  }
}

// 直接击杀和敌方回合的持续伤害都能结束战斗
void Battle::FinishVictory() {
  phase_ = BattlePhase::kVictory;
  active_ = -1;
  log_.Add("所有敌人都被击败，战斗胜利");
  last_message_ = "战斗胜利！";
  for (int i = 0; i < seats_; ++i) {
    if (relics_[i]) relics_[i]->OnBattleWon(*heroes_[i], log_);
  }
}

bool Battle::ChooseRedraw(int seat, std::size_t hand_index) {
  if (seat < 0 || seat >= seats_ || seat != active_) {
    last_message_ = "现在不需要选择重抽的牌";
    Notify();
    return false;
  }
  Deck& deck = *decks_[seat];
  if (pending_choice_card_[seat] == nullptr) {
    last_message_ = "现在不需要选择重抽的牌";
    Notify();
    return false;
  }
  const Card* chosen = deck.CardAt(hand_index);
  if (chosen == nullptr) {
    last_message_ = "没有这张牌";
    Notify();
    return false;
  }
  const std::string discarded = chosen->name();
  const std::string drawn = deck.RedrawCard(hand_index);
  std::string line = "重抽：弃掉「" + discarded + "」";
  if (drawn.empty()) {
    line += "，牌堆已空，没有抽到牌";
  } else {
    line += "，抽到「" + drawn + "」";
  }
  log_.Add(line);
  deck.Discard(std::move(pending_choice_card_[seat]));
  last_message_ = "重抽完成";
  Notify();
  return true;
}

void Battle::FinishPlayerActionPhase(int seat) {
  Hero& hero = *heroes_[seat];
  decks_[seat]->DiscardHand();
  // Regeneration and the hero's offensive debuffs settle at the end of the
  // hero's own action phase, before the enemies act.
  const int healed = hero.TickRegeneration();
  if (healed > 0) {
    log_.Add(hero.name() + " 再生回复 " + std::to_string(healed) +
             " 点生命（当前生命 " + std::to_string(hero.hp()) +
             "，剩余再生 " + std::to_string(hero.regeneration()) + " 层）");
  }
  if (hero.ResolveFlow(play_context_[seat].cards_played_this_turn)) {
    log_.Add(hero.name() + " 心流发动：下回合闪避第一次攻击");
  }
  hero.TickWeak();
  hero.TickFrail();
  hero.TickFocus();
  hero.EndPoisonPenalty();
  hero.BeginDefensePhase();
}

void Battle::RunEnemyPhase() {
  phase_ = BattlePhase::kEnemyTurn;
  active_ = -1;
  log_.Add("第 " + std::to_string(turn_) + " 回合结束，敌人依次行动");
  std::vector<Hero*> party;
  for (int i = 0; i < seats_; ++i) {
    party.push_back(heroes_[i]);
  }
  for (std::size_t i = 0; i < enemies_.size();) {
    enemies_[i]->TakeTurn(party, log_);
    if (AnyHeroDead()) {
      // Later enemies do not act once a hero is down.
      phase_ = BattlePhase::kDefeat;
      for (int seat = 0; seat < seats_; ++seat) {
        if (!heroes_[seat]->IsAlive()) {
          log_.Add(heroes_[seat]->name() + " 倒下了，战斗失败");
          break;
        }
      }
      last_message_ = "战斗失败……";
      Notify();
      return;
    }
    if (!enemies_[i]->IsAlive()) {
      // Poison or burn can kill an enemy before it finishes its turn.
      log_.Add(enemies_[i]->name() + " 被击败");
      ++enemies_defeated_;
      std::vector<std::unique_ptr<Enemy>> spawned =
          SpawnReplacements(*enemies_[i]);
      enemies_.erase(enemies_.begin() + static_cast<std::ptrdiff_t>(i));
      // The newcomers take its place but only act from the next turn on.
      const std::size_t count = spawned.size();
      enemies_.insert(enemies_.begin() + static_cast<std::ptrdiff_t>(i),
                      std::make_move_iterator(spawned.begin()),
                      std::make_move_iterator(spawned.end()));
      i += count;
    } else {
      ++i;
    }
  }
  if (enemies_.empty()) {
    FinishVictory();
    Notify();
    return;
  }
  // The hero's vulnerable wears off after the enemies have acted, so it
  // covers the whole enemy phase in which the hero is attacked. Weak and
  // frail already ticked at the end of the player's action phase.
  for (int i = 0; i < seats_; ++i) {
    heroes_[i]->TickVulnerable();
    // A stun put on the hero covers the next enemy phase and then expires.
    heroes_[i]->TickStunEndOfOpponentTurn();
  }
  for (auto& enemy : enemies_) {
    // Stun covers the turn after it was applied and then expires.
    enemy->TickStunEndOfOpponentTurn();
    enemy->ChooseNextIntent(*heroes_[0]);
  }
}

void Battle::EndPlayerTurn() {
  EndPlayerTurn(active_ < 0 ? 0 : active_);
}

void Battle::EndPlayerTurn(int seat) {
  if (phase_ != BattlePhase::kPlayerTurn || seat < 0 || seat >= seats_ ||
      seat != active_ || awaiting_redraw(seat)) {
    return;
  }
  if (relics_[seat]) relics_[seat]->OnTurnEnd(*heroes_[seat], log_);
  FinishPlayerActionPhase(seat);
  if (seat + 1 < seats_) {
    active_ = seat + 1;
    last_message_ = "轮到" + heroes_[active_]->name() + "行动";
    Notify();
    return;
  }
  RunEnemyPhase();
  if (IsOver()) {
    return;
  }
  BeginRound();
}

}  // namespace sts::combat
