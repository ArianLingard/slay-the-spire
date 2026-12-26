#pragma once

#include <stdexcept>
#include <type_traits>
#include "coop/coop_game.h"
#include "gallery/card_catalog.h"
#include "sandbox/map_library.h"

namespace sts::coop {

// Network view only. No PRNG, enemy AI or relic triggers run on the guest.
// Decode into a fresh Game so partial frames never replace the visible match.
class ViewCodec {
 public:
  static constexpr size_t kLimit = 4 * 1024 * 1024;
  static std::string Encode(Game& game) {
    ViewCodec writer;
    writer.Transfer(game);
    Check(writer.data_.size() <= kLimit);
    return std::move(writer.data_);
  }
  static bool Decode(std::string bytes, Game& target) {
    if (bytes.size() > kLimit) return false;
    try {
      ViewCodec reader;
      reader.read_ = true;
      reader.data_ = std::move(bytes);
      Game fresh;
      reader.Transfer(fresh);
      Check(reader.pos_ == reader.data_.size());
      target = std::move(fresh);
      return true;
    } catch (const std::exception&) {
      return false;
    }
  }

 private:
  bool read_ = false;
  size_t pos_ = 0;
  std::string data_;
  static void Check(bool ok) {
    if (!ok) throw std::runtime_error("invalid co-op view");
  }
  // Fixed-width big-endian integers, independent of ABI and pointer size.
  void Field(int& v) {
    if (read_) {
      Check(data_.size() - pos_ >= 4);
      uint32_t n = 0;
      for (int i = 0; i < 4; ++i)
        n = (n << 8) | static_cast<unsigned char>(data_[pos_++]);
      v = n <= INT32_MAX ? int(n) : -1 - int(~n);
    } else {
      for (int i = 24; i >= 0; i -= 8)
        data_ += static_cast<char>(uint32_t(v) >> i);
    }
  }
  void Field(bool& v) {
    int n = v;
    Field(n);
    Check(n == 0 || n == 1);
    v = n != 0;
  }
  void Field(std::string& s) {
    int n = int(s.size());
    Field(n);
    if (read_) {
      Check(n >= 0 && size_t(n) <= data_.size() - pos_);
      s.assign(data_, pos_, n);
      pos_ += n;
    } else {
      data_ += s;
    }
  }
  template<class T> void Enum(T& value, T last) {
    int n = int(value);
    Field(n);
    Check(n >= 0 && n <= int(last));
    value = static_cast<T>(n);
  }
  template<class... T> void Fields(T&... v) { (Field(v), ...); }
  template<class T, class F>
  void List(std::vector<T>& items, int limit, F visit) {
    int count = int(items.size());
    Field(count);
    Check(count >= 0 && count <= limit);
    if (read_) items.resize(count);
    for (auto& item : items) visit(item);
  }
  void Log(combat::BattleLog& log) {
    List(log.entries_, 100000, [&](auto& line) { Field(line); });
  }
  void Stats(combat::Combatant& c) {
    Fields(c.name_, c.max_hp_, c.hp_, c.total_hp_lost_);
    Fields(c.block_, c.strength_, c.dexterity_, c.vulnerable_);
    Fields(c.weak_, c.frail_, c.poison_, c.poison_penalty_);
    Fields(c.regeneration_, c.thorns_, c.turn_thorns_, c.thorn_armor_);
    Fields(c.damage_reduction_, c.evasion_, c.weak_retaliation_, c.burn_);
    Fields(c.freeze_, c.stun_, c.fortify_, c.focus_);
    Fields(c.flow_, c.flow_at_cards_, c.dodge_next_attack_, c.invincible_);
    Fields(c.in_action_, c.vulnerable_added_in_action_, c.weak_added_in_action_, c.frail_added_in_action_);
    Fields(c.focus_added_in_action_, c.stun_fresh_);
    Check(c.max_hp_ > 0 && c.hp_ >= 0 && c.hp_ <= c.max_hp_);
  }
  void Card(std::unique_ptr<combat::Card>& card) {
    const auto& catalog = gallery::CardCatalog::Default();
    std::string id;
    if (!read_) {
      Check(bool(card));
      for (const auto& entry : catalog.entries())
        if (entry.name == card->name()) { id = entry.id; break; }
      Check(!id.empty());
    }
    Field(id);
    if (read_) {
      auto entry = catalog.Find(id);
      Check(entry != nullptr);
      card = combat::MakeCard(gallery::ToCardSpec(*entry));
      Check(bool(card));
    }
  }
  void Member(Game::Member& m) {
    Fields(m.hero_slot, m.ready, m.rematch, m.reward_pick);
    Check(m.hero_slot >= -1 && m.hero_slot < run::kHeroSlotCount);
    if (m.hero_slot < 0) return;
    if (read_) {
      m.hero_template = run::HeroForSlot(m.hero_slot);
      m.hero = std::make_unique<combat::Hero>("", 1, 0);
      m.deck = std::make_unique<combat::Deck>(
          std::vector<std::unique_ptr<combat::Card>>{}, 0);
      m.relics.AddRelic(run::MakeStarterRelic(m.hero_slot));
    }
    Stats(*m.hero);
    Fields(m.hero->energy_, m.hero->base_energy_);
    auto visit = [&](auto& card) { Card(card); };
    List(m.deck->hand_, 10, visit);
    List(m.deck->draw_pile_, 4096, visit);
    List(m.deck->discard_pile_, 4096, visit);
    List(m.deck->exhaust_pile_, 4096, visit);
    List(m.drops, 128, [&](auto& id) {
      int n = int(id);
      Field(n);
      if (read_) {
        id = static_cast<combat::RelicId>(n);
        Check(m.relics.AddRelic(combat::MakeDropRelic(id)));
      }
    });
    List(m.rewards, 3, [&](auto& r) {
      Fields(r.card_id, r.taken, r.reason, r.synergy);
      Check(gallery::CardCatalog::Default().Find(r.card_id) != nullptr);
    });
  }
  void Battle(Game& g) {
    using namespace combat;
    bool present = bool(g.battle_);
    Field(present);
    Check(present || g.phase_ != GamePhase::kBattle);
    if (!present) return;
    if (read_) {
      std::vector<BattleHero> party;
      for (auto& m : g.members_) {
        Check(m->chosen());
        party.push_back({m->hero.get(), m->deck.get(), &m->relics});
      }
      g.battle_ = std::make_unique<combat::Battle>(
          std::move(party), std::vector<std::unique_ptr<Enemy>>{});
    }
    auto& b = *g.battle_;
    Enum(b.phase_, BattlePhase::kDefeat);
    Fields(b.active_, b.turn_, b.last_message_);
    Check(b.active_ >= -1 && b.active_ < 2);
    Log(b.log_);
    for (int i = 0; i < 2; ++i) {
      Fields(b.attack_locked_[i], b.attack_lock_reason_[i]);
      bool pending = bool(b.pending_choice_card_[i]);
      Field(pending);
      if (pending) Card(b.pending_choice_card_[i]);
    }
    List(b.enemies_, 128, [&](auto& e) {
      // A display-only enemy: its behaviour is never invoked on this side.
      if (read_) e = std::make_unique<Slime>();
      Stats(*e);
      Enum(e->tag_, EnemyTag::kBoss);
      Enum(e->intent_.kind, IntentKind::kDefend);
      Fields(e->intent_.value, e->intent_.special, e->flying_,
             e->flying_max_, e->flying_layers_, e->flight_interrupted_,
             e->special_attacker_);
    });
  }
  void Transfer(Game& g) {
    Enum(g.phase_, GamePhase::kDefeat);
    Fields(g.gold_, g.gold_earned_, g.current_level_, g.active_, g.event_);
    Log(g.history_);
    auto level = [&](int& n) { Field(n); };
    List(g.available_, 65535, level);
    List(g.cleared_, 65535, level);
    std::string map;
    if (!read_) map = sandbox::MapLibrary::SerializeMap(g.map_);
    Field(map);
    if (read_) {
      sandbox::MapLibrary lib;
      Check(sandbox::MapLibrary::Parse(map, &lib) && lib.maps().size() == 1);
      g.map_ = lib.maps().front();
    }
    for (auto& m : g.members_) {
      Member(*m);
      Check(g.phase_ == GamePhase::kLobby || m->chosen());
    }
    for (auto& reward : g.relic_rewards_) {
      int id = reward ? int(reward->id) : -1;
      Field(id);
      if (read_ && id != -1) {
        auto relic = combat::MakeDropRelic(static_cast<combat::RelicId>(id));
        Check(bool(relic));
        reward = relic->info();
      }
    }
    Battle(g);
  }
};
}  // namespace sts::coop
