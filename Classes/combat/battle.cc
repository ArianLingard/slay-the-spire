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
    : hero_(hero),
      deck_(deck),
      relics_(relics),
      enemies_(std::move(enemies)) {}

void Battle::SetOnChanged(std::function<void()> on_changed) {
  on_changed_ = std::move(on_changed);
}

void Battle::Notify() const {
  if (on_changed_) {
    on_changed_();
  }
}

BattleSummary Battle::summary() const {
  BattleSummary summary;
  summary.turns = turn_;
  summary.cards_played = cards_played_;
  summary.enemies_defeated = enemies_defeated_;
  summary.hero_hp_at_start = hero_hp_at_start_;
  summary.hero_hp_lost = std::max(0, hero_hp_at_start_ - hero_.hp());
  return summary;
}

void Battle::GrantStrength(int amount, int turns) {
  if (phase_ != BattlePhase::kSetup) {
    return;
  }
  bonus_strength_ = std::max(0, amount);
  bonus_strength_turns_ = std::max(0, turns);
}

void Battle::Start() {
  if (phase_ != BattlePhase::kSetup) {
    return;
  }
  hero_hp_at_start_ = hero_.hp();
  log_.Add("战斗开始：" + hero_.name() + " 对阵 " + EnemyNames(enemies_));
  deck_.Reset();
  if (bonus_strength_ > 0 && bonus_strength_turns_ > 0) {
    hero_.AddStrength(bonus_strength_);
    log_.Add(hero_.name() + " 的伤害 +" + std::to_string(bonus_strength_) +
             "，持续 " + std::to_string(bonus_strength_turns_) + " 回合");
  }
  for (auto& enemy : enemies_) {
    enemy->ChooseNextIntent(hero_);
  }
  BeginPlayerTurn();
}

void Battle::BeginPlayerTurn() {
  phase_ = BattlePhase::kPlayerTurn;
  ++turn_;
  play_context_ = CardPlayContext();
  // Snapshot before start-of-turn effects.
  if (turn_ > 1) {
    play_context_.previous_hp_loss =
        hero_.total_hp_lost() - loss_at_turn_start_;
  }
  loss_at_turn_start_ = hero_.total_hp_lost();
  if (bonus_strength_ > 0 && turn_ == bonus_strength_turns_ + 1) {
    hero_.RemoveStrength(bonus_strength_);
    bonus_strength_ = 0;
    log_.Add(hero_.name() + " 的伤害加成消失了");
  }

  // Poison and burn tick at the start of their owner's turn and ignore
  // block. Poison also reduces outgoing attack damage.
  const int poison_damage = hero_.TickPoison();
  if (poison_damage > 0) {
    log_.Add(hero_.name() + " 受到 " + std::to_string(poison_damage) +
             " 点中毒伤害，本回合每段攻击伤害 -2（剩余 " + std::to_string(hero_.poison()) +
             " 层）");
  }
  if (!hero_.IsAlive()) {
    phase_ = BattlePhase::kDefeat;
    log_.Add(hero_.name() + " 被毒倒了，战斗失败");
    last_message_ = "战斗失败……";
    Notify();
    return;
  }
  const int burn_damage = hero_.TickBurn();
  if (burn_damage > 0) {
    log_.Add(hero_.name() + " 受到 " + std::to_string(burn_damage) +
             " 点灼烧伤害（剩余 " + std::to_string(hero_.burn()) +
             " 层）");
  }
  if (!hero_.IsAlive()) {
    phase_ = BattlePhase::kDefeat;
    log_.Add(hero_.name() + " 被烧倒了，战斗失败");
    last_message_ = "战斗失败……";
    Notify();
    return;
  }

  const bool frozen = hero_.ConsumeFreeze();
  // OnTurnStart checks fortify before the last stack is consumed.
  hero_.OnTurnStart();
  // 首回合清盾后再结算开战遗物
  if (turn_ == 1 && relics_ != nullptr) {
    relics_->OnBattleStart(hero_, log_);
  }
  if (relics_) relics_->OnTurnStart(hero_, log_);
  const bool fortified = hero_.ConsumeFortify();
  attack_locked_ = frozen || fortified;
  attack_lock_reason_ = frozen && fortified ? "冰冻和固守"
                        : fortified ? "固守" : "冰冻";
  int drawn = deck_.Draw(kCardsPerTurn);
  if (relics_) {
    const bool first = turn_ == 1 && relics_->HasRelic(RelicId::kNotebook);
    const bool even = turn_ % 2 == 0 && relics_->HasRelic(RelicId::kAtlas);
    if (first || even) {
      const int extra = deck_.Draw(1);
      drawn += extra;
      log_.Add(std::string("[遗物] ") + (first ? "旧手札" : "星图卷") +
               "：额外抽牌" + std::to_string(extra) + "张");
    }
  }
  log_.Add("第 " + std::to_string(turn_) + " 回合：" + hero_.name() +
           " 恢复能量至 " + std::to_string(hero_.energy()) + "，抽 " +
           std::to_string(drawn) + " 张牌");
  last_message_ = "第 " + std::to_string(turn_) + " 回合，轮到你了";
  if (attack_locked_) {
    log_.Add(hero_.name() + attack_lock_reason_ + "，本回合无法使用主动牌");
    last_message_ += "（" + attack_lock_reason_ + "：无法使用主动牌）";
  }
  Notify();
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
    enemy->ChooseNextIntent(hero_);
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
  if (awaiting_redraw()) {
    last_message_ = "请先选择一张手牌重抽";
    Notify();
    return PlayResult::kAwaitingRedraw;
  }
  const Card* card = deck_.CardAt(hand_index);
  if (card == nullptr) {
    last_message_ = "没有这张牌";
    Notify();
    return PlayResult::kInvalidHandIndex;
  }
  if (target.side != card->target()) {
    last_message_ = "「" + card->name() + "」只能对" +
                    (card->target() == TargetSide::kEnemy ? "敌人" : "自己") +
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
  if (attack_locked_ && card->kind() == CardKind::kActive) {
    last_message_ = attack_lock_reason_ + "中，本回合无法使用主动牌「" +
                    card->name() + "」";
    Notify();
    return PlayResult::kAttackLocked;
  }
  if (!hero_.CanAfford(card->cost())) {
    last_message_ = "能量不足：「" + card->name() + "」需要 " +
                    std::to_string(card->cost()) + " 点，当前只有 " +
                    std::to_string(hero_.energy()) + " 点";
    Notify();
    return PlayResult::kNotEnoughEnergy;
  }

  const std::string card_name = card->name();
  const CardKind card_kind = card->kind();

  // A choice card leaves the hand without resolving an effect; the player
  // then picks the card to redraw.
  if (card->requires_card_choice()) {
    hero_.SpendEnergy(card->cost());
    std::unique_ptr<Card> played = deck_.TakeCard(hand_index);
    if (deck_.hand_size() == 0) {
      deck_.Discard(std::move(played));
      log_.Add(hero_.name() + " 使用「" + card_name +
               "」，但手牌已空，无法重抽");
      last_message_ = "使用了「" + card_name + "」";
    } else {
      pending_choice_card_ = std::move(played);
      log_.Add(hero_.name() + " 使用「" + card_name + "」，选择一张手牌重抽");
      last_message_ = "选择一张手牌重抽";
    }
    RecordCardPlayed({card_kind});
    Notify();
    return awaiting_redraw() ? PlayResult::kAwaitingRedraw : PlayResult::kOk;
  }

  std::vector<Combatant*> victims;
  if (target.side == TargetSide::kHero) {
    victims.push_back(&hero_);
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
    int dodges;
    int poison;
    int freeze;
    int burn;
  };
  std::vector<BeforePlay> before;
  before.reserve(enemies_.size());
  for (const auto& enemy : enemies_) {
    before.push_back({enemy->dodges(), enemy->poison(), enemy->freeze(),
                      enemy->burn()});
  }
  deck_.PlayCard(hand_index, hero_, victims, log_, play_context_);
  RelicCardEvent event{card_kind};
  last_message_ = "使用了「" + card_name + "」";
  bool reported_dodge = false;
  for (std::size_t i = 0; i < enemies_.size(); ++i) {
    auto& enemy = *enemies_[i];
    if (!reported_dodge && enemy.dodges() > before[i].dodges) {
      last_message_ = enemy.name() + " 闪避了「" + card_name + "」！";
      reported_dodge = true;
    }
    if (!enemy.IsAlive()) continue;
    if (!event.poisoned && enemy.poison() > before[i].poison) {
      event.poisoned = &enemy;
    }
    if (enemy.freeze() > before[i].freeze || enemy.burn() > before[i].burn) {
      event.applied_element = true;
    }
  }
  RecordCardPlayed(event);
  RemoveDeadEnemies();
  if (!hero_.IsAlive()) {
    phase_ = BattlePhase::kDefeat;
    log_.Add(hero_.name() + " 倒下了，战斗失败");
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
void Battle::RecordCardPlayed(const RelicCardEvent& event) {
  if (event.kind == CardKind::kActive) {
    ++play_context_.attacks_played_this_turn;
  } else if (event.kind == CardKind::kSkill) {
    ++play_context_.skills_played_this_turn;
  }
  ++play_context_.cards_played_this_turn;
  ++cards_played_;
  if (relics_ && hero_.IsAlive()) relics_->OnCardPlayed(event, hero_, log_);
}

// 直接击杀和敌方回合的持续伤害都能结束战斗
void Battle::FinishVictory() {
  phase_ = BattlePhase::kVictory;
  log_.Add("所有敌人都被击败，战斗胜利");
  last_message_ = "战斗胜利！";
  if (relics_) relics_->OnBattleWon(hero_, log_);
}

bool Battle::ChooseRedraw(std::size_t hand_index) {
  if (pending_choice_card_ == nullptr) {
    last_message_ = "现在不需要选择重抽的牌";
    Notify();
    return false;
  }
  const Card* chosen = deck_.CardAt(hand_index);
  if (chosen == nullptr) {
    last_message_ = "没有这张牌";
    Notify();
    return false;
  }
  const std::string discarded = chosen->name();
  const std::string drawn = deck_.RedrawCard(hand_index);
  std::string line = "重抽：弃掉「" + discarded + "」";
  if (drawn.empty()) {
    line += "，牌堆已空，没有抽到牌";
  } else {
    line += "，抽到「" + drawn + "」";
  }
  log_.Add(line);
  deck_.Discard(std::move(pending_choice_card_));
  last_message_ = "重抽完成";
  Notify();
  return true;
}

void Battle::FinishPlayerActionPhase() {
  deck_.DiscardHand();
  // Regeneration and the hero's offensive debuffs settle at the end of the
  // hero's own action phase, before the enemies act.
  const int healed = hero_.TickRegeneration();
  if (healed > 0) {
    log_.Add(hero_.name() + " 再生回复 " + std::to_string(healed) +
             " 点生命（当前生命 " + std::to_string(hero_.hp()) +
             "，剩余再生 " + std::to_string(hero_.regeneration()) + " 层）");
  }
  if (hero_.ResolveFlow(play_context_.cards_played_this_turn)) {
    log_.Add(hero_.name() + " 心流发动：下回合闪避第一次攻击");
  }
  hero_.TickWeak();
  hero_.TickFrail();
  hero_.TickFocus();
  hero_.EndPoisonPenalty();
  hero_.BeginDefensePhase();
}

void Battle::RunEnemyPhase() {
  phase_ = BattlePhase::kEnemyTurn;
  log_.Add("第 " + std::to_string(turn_) + " 回合结束，敌人依次行动");
  for (std::size_t i = 0; i < enemies_.size();) {
    enemies_[i]->TakeTurn(hero_, log_);
    if (!hero_.IsAlive()) {
      // Later enemies do not act once the hero is down.
      phase_ = BattlePhase::kDefeat;
      log_.Add(hero_.name() + " 倒下了，战斗失败");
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
  hero_.TickVulnerable();
  // A stun put on the hero covers the next enemy phase and then expires.
  hero_.TickStunEndOfOpponentTurn();
  for (auto& enemy : enemies_) {
    // Stun covers the turn after it was applied and then expires.
    enemy->TickStunEndOfOpponentTurn();
    enemy->ChooseNextIntent(hero_);
  }
}

void Battle::EndPlayerTurn() {
  if (phase_ != BattlePhase::kPlayerTurn || awaiting_redraw()) {
    return;
  }
  if (relics_) relics_->OnTurnEnd(hero_, log_);
  FinishPlayerActionPhase();
  RunEnemyPhase();
  if (IsOver()) {
    return;
  }
  BeginPlayerTurn();
}

}  // namespace sts::combat
