#include "game/mob/mob.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

#include "net/packet.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/mob_info.h"
#include "wz/wz_package.h"

namespace lonems::game::mob {

namespace {

// CMob::Init sub_AE3090 reads one more u8 after the move action for these
constexpr std::array kExtraMoveActionTemplates = {8910000, 8910100, 9990033};

// CMob::Init move action is (action << 1) | facing. Stand is action 2
constexpr uint8_t kMobStandAction = 2;

uint8_t StandMoveAction(const bool flip) {
  return static_cast<uint8_t>((kMobStandAction << 1) | (flip ? 0 : 1));
}

// CMob::OnHPIndicator 0xAE90E0 stores the u8 as a percent of the gauge
constexpr int64_t kHpPercentFull = 100;

// MobStat::DecodeTemporary 0xD29020 expires a block at now + 500 * t
constexpr int64_t kMobStatTimeUnitMillis = 500;

bool HasAppearOption(const MobAppearType appear) {
  return appear == MobAppearType::kRevived || static_cast<int8_t>(appear) >= 0;
}

}  // namespace

Mob::Mob(const wz::MobTemplate& mob_template, const MobSpawn& spawn,
         const uint32_t gen_index)
    : template_(&mob_template),
      gen_index_(gen_index),
      x_(spawn.x),
      y_(spawn.y),
      move_action_(StandMoveAction(spawn.flip)),
      foothold_(spawn.foothold),
      home_foothold_(spawn.foothold),
      hp_(max_hp()),
      mp_(mob_template.max_mp()) {}

int32_t Mob::template_id() const { return template_->template_id(); }

void Mob::SetController(const uint32_t character_id) {
  controller_ = character_id;
  ++ctrl_sn_;
}

int64_t Mob::max_hp() const {
  return template_->final_max_hp() > 0 ? template_->final_max_hp()
                                       : template_->max_hp();
}

int32_t Mob::client_max_hp() const {
  return util::ClampToInt32(template_->max_hp());
}

uint8_t Mob::hp_percent() const {
  const int64_t max = max_hp();
  if (max <= 0 || hp_ <= 0) {
    return 0;
  }
  return static_cast<uint8_t>(
      std::clamp<int64_t>(hp_ * kHpPercentFull / max, 1, kHpPercentFull));
}

DamageResult Mob::Damage(const uint32_t attacker, const int64_t amount) {
  if (dead_ || amount <= 0) {
    return DamageResult{.dealt = 0, .killed = false, .hp_after = hp_};
  }
  const int64_t dealt = std::min(amount, hp_);
  hp_ -= dealt;
  const std::span<DamageLogEntry> log =
      std::span(damage_log_).first(damage_log_size_);
  const auto entry =
      std::ranges::find(log, attacker, &DamageLogEntry::character_id);
  if (entry != log.end()) {
    entry->damage += dealt;
  } else if (damage_log_size_ < damage_log_.size()) {
    damage_log_[damage_log_size_++] =
        DamageLogEntry{.character_id = attacker, .damage = dealt};
  } else {
    unlogged_damage_ += dealt;
  }
  const bool killed = hp_ == 0;
  dead_ = killed;
  return DamageResult{.dealt = dealt, .killed = killed, .hp_after = hp_};
}

void Mob::OnMove(const int16_t x, const int16_t y, const uint8_t move_action,
                 const int16_t foothold) {
  x_ = x;
  y_ = y;
  move_action_ = move_action;
  foothold_ = foothold;
}

void Mob::EncodeEnterData(net::OutPacket& packet) const {
  packet.Encode1(sealed_instead_of_dead_ ? 1 : 0);
  packet.Encode4(object_id_);
  EncodeStatData(packet);
}

void Mob::EncodeStatData(net::OutPacket& packet) const {
  packet.Encode1(calc_damage_stat_index_);
  packet.Encode4(static_cast<uint32_t>(template_id()));
  packet.Encode1(has_forced_stat_ ? 1 : 0);
  EncodeTemporary(packet);
}

void Mob::EncodeTemporary(net::OutPacket& packet) const {
  EncodeTemporary(packet, temporary_flags_, MobStatClock::now());
}

void Mob::EncodeTemporary(net::OutPacket& packet, const MobStatFlags& flags,
                          const MobStatClock::time_point now) const {
  flags.Encode(packet);
  for (size_t bit = 0; bit < static_cast<size_t>(kFirstTrailerOnlyMobStat);
       ++bit) {
    const auto stat = static_cast<MobStatFlag>(bit);
    if (!flags.Test(stat)) {
      continue;
    }
    const MobTemporaryStatEntry* entry = GetTemporaryStat(stat);
    const int64_t remain =
        entry == nullptr
            ? 0
            : std::chrono::duration_cast<std::chrono::milliseconds>(
                  entry->expire - now)
                  .count();
    packet.Encode4(static_cast<uint32_t>(entry != nullptr ? entry->value : 0));
    packet.Encode4(static_cast<uint32_t>(entry != nullptr ? entry->reason : 0));
    packet.Encode2(static_cast<uint16_t>(
        std::clamp<int64_t>(remain / kMobStatTimeUnitMillis, 0,
                            std::numeric_limits<int16_t>::max())));
  }
}

bool IsSupportedMobTemporaryStat(const MobStatFlag stat) {
  return stat < kFirstTrailerOnlyMobStat &&
         !std::ranges::contains(kMobStatsWithTrailer, stat);
}

bool HasMovementAffectingMobStat(const MobStatFlags& flags) {
  return std::ranges::any_of(
      kMovementAffectingMobStats,
      [&](const MobStatFlag stat) { return flags.Test(stat); });
}

const MobTemporaryStatEntry* Mob::GetTemporaryStat(
    const MobStatFlag stat) const {
  const std::span<const MobTemporaryStatEntry> stats = temporary_stats();
  const auto found =
      std::ranges::find(stats, stat, &MobTemporaryStatEntry::stat);
  return found == stats.end() ? nullptr : &*found;
}

MobStatFlags Mob::SetTemporaryStat(
    const std::span<const MobTemporaryStatEntry> entries) {
  MobStatFlags changed;
  for (const MobTemporaryStatEntry& entry : entries) {
    if (!IsSupportedMobTemporaryStat(entry.stat)) {
      util::LogWarn("[Mob] stat {} has no plain MobStat block",
                    static_cast<int>(entry.stat));
      continue;
    }
    size_t index = 0;
    while (index < temporary_stat_count_ &&
           temporary_stats_[index].stat != entry.stat) {
      ++index;
    }
    if (index == temporary_stat_count_) {
      if (temporary_stat_count_ == temporary_stats_.size()) {
        continue;
      }
      ++temporary_stat_count_;
    }
    temporary_stats_[index] = entry;
    temporary_flags_.Set(entry.stat);
    changed.Set(entry.stat);
  }
  if (!changed.IsEmpty()) {
    ++calc_damage_stat_index_;
  }
  return changed;
}

MobStatFlags Mob::ResetExpiredTemporaryStats(
    const MobStatClock::time_point now) {
  MobStatFlags reset;
  size_t kept = 0;
  for (size_t index = 0; index < temporary_stat_count_; ++index) {
    const MobTemporaryStatEntry& entry = temporary_stats_[index];
    if (entry.expire <= now) {
      temporary_flags_.Reset(entry.stat);
      reset.Set(entry.stat);
    } else {
      temporary_stats_[kept++] = entry;
    }
  }
  temporary_stat_count_ = kept;
  if (!reset.IsEmpty()) {
    ++calc_damage_stat_index_;
  }
  return reset;
}

void Mob::EncodeInitData(net::OutPacket& packet,
                         const MobAppearType appear) const {
  packet.Encode2(static_cast<uint16_t>(x_));
  packet.Encode2(static_cast<uint16_t>(y_));
  packet.Encode1(move_action_);
  if (std::ranges::contains(kExtraMoveActionTemplates, template_id())) {
    packet.Encode1(unknown_extra_move_action_);
  }
  packet.Encode2(static_cast<uint16_t>(foothold_));
  packet.Encode2(static_cast<uint16_t>(home_foothold_));
  packet.Encode1(static_cast<uint8_t>(appear));
  if (HasAppearOption(appear)) {
    packet.Encode4(static_cast<uint32_t>(appear_option_));
  }
  packet.Encode1(carnival_team_);
  // CMob::Init takes hp * 100 / GetMaxHP as the bar, so scale to that max
  const int64_t client_hp =
      max_hp() > 0
          ? static_cast<int64_t>(static_cast<double>(hp_) * client_max_hp() /
                                 static_cast<double>(max_hp()))
          : 0;
  packet.Encode4(static_cast<uint32_t>(util::ClampToInt32(client_hp)));
  packet.Encode4(static_cast<uint32_t>(effect_item_id_));
  if (const wz::WzProperty patrol = template_->info()["patrol"]) {
    const int32_t range = patrol.GetInt("range", 0);
    packet.Encode4(static_cast<uint32_t>(x_ - range));
    packet.Encode4(static_cast<uint32_t>(x_ + range));
    packet.Encode4(static_cast<uint32_t>(patrol.GetInt("detectX", 0)));
    packet.Encode4(static_cast<uint32_t>(patrol.GetInt("senseX", 0)));
  }
  packet.Encode4(static_cast<uint32_t>(phase_));
  packet.Encode4(static_cast<uint32_t>(current_zone_data_type_));
  packet.Encode4(static_cast<uint32_t>(ref_image_mob_id_));
  packet.Encode4(static_cast<uint32_t>(wander_left_));
  packet.Encode1(has_life_release_owner_ ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(after_attack_));
  packet.Encode4(static_cast<uint32_t>(after_attack_action_));
  packet.Encode1(after_attack_left_);
  packet.Encode4(static_cast<uint32_t>(unknown_timed_values_.size()));
  for (const auto& [key, remaining] : unknown_timed_values_) {
    packet.Encode4(static_cast<uint32_t>(key));
    packet.Encode4(static_cast<uint32_t>(remaining));
  }
  packet.Encode4(static_cast<uint32_t>(elite_grade_));
  packet.Encode1(has_shooting_mob_stat_ ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(unknown_team_1804_));
}

}  // namespace lonems::game::mob
