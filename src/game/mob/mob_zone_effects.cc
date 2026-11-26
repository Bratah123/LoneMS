#include "game/mob/mob_zone_effects.h"

#include <algorithm>
#include <chrono>
#include <cstdint>

#include "game/character/character_data.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "net/packets/user/user_packet.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::mob {

namespace {

constexpr int64_t kMobZoneRatePercent = 100;
constexpr int32_t kMaxMobZoneDecHpRate = 100;
constexpr std::chrono::steady_clock::time_point kMobZoneDrainUnarmed{};

bool IsMobZoneEffectMob(const Mob& mob) {
  return !mob.dead() && mob.current_zone_data_type() > 0 &&
         mob.mob_template().has_mob_zone() &&
         wz::MobZoneInfo::Get().IsHaveMobZoneInfo(mob.template_id());
}

bool HasMobZoneEffectMob(const field::Field& field) {
  if (field.mob_pool().active_zone_mob_count() == 0) {
    return false;
  }
  return std::ranges::any_of(field.mob_pool().mobs(), IsMobZoneEffectMob);
}

wz::MobZoneRate MobZoneRateOfUser(const Mob& mob, const user::User& user) {
  const user::FieldPosition& position = user.position();
  const wz::MobZoneInfo& info = wz::MobZoneInfo::Get();
  return IsInMobZone(mob, position.x, position.y)
             ? info.GetMobZoneInInfo(mob.template_id())
             : info.GetMobZoneOutInfo(mob.template_id());
}

int32_t MobZoneDrainOfUser(const field::Field& field, const user::User& user) {
  const int64_t max_hp = user.stat().basic_stat().mhp;
  const int64_t dec_hp_r =
      std::clamp(field.field_template().dec_hp_r(), 0, kMaxMobZoneDecHpRate);
  if (max_hp <= 0 || dec_hp_r == 0) {
    return 0;
  }
  int64_t largest = 0;
  for (const Mob& mob : field.mob_pool().mobs()) {
    if (!IsMobZoneEffectMob(mob)) {
      continue;
    }
    const int64_t auto_dec = std::max(MobZoneRateOfUser(mob, user).auto_dec, 0);
    largest = std::max(largest, max_hp * dec_hp_r / kMobZoneRatePercent *
                                    auto_dec / kMobZoneRatePercent);
  }
  return static_cast<int32_t>(std::min(largest, max_hp));
}

}  // namespace

void MobZoneDrain::Update(field::Field& field,
                          const std::chrono::steady_clock::time_point now) {
  const int32_t interval_ms = field.field_template().dec_interval();
  if (interval_ms <= 0) {
    return;
  }
  if (!HasMobZoneEffectMob(field)) {
    next_drain_ = kMobZoneDrainUnarmed;
    return;
  }
  const std::chrono::milliseconds interval(interval_ms);
  if (next_drain_ == kMobZoneDrainUnarmed) {
    next_drain_ = now + interval;
    return;
  }
  if (now < next_drain_) {
    return;
  }
  next_drain_ = now + interval;
  Drain(field);
}

void MobZoneDrain::Drain(field::Field& field) {
  targets_.clear();
  for (const user::User* user : field.user_pool().users()) {
    if (user->dead()) {
      continue;
    }
    if (const int32_t drain = MobZoneDrainOfUser(field, *user); drain > 0) {
      targets_.push_back(
          {.character_id = user->character_id(), .drain = drain});
    }
  }
  for (const MobZoneDrainTarget& target : targets_) {
    user::User* user = field.user_pool().Find(target.character_id);
    if (user == nullptr || user->dead()) {
      continue;
    }
    const int32_t lost =
        std::min(target.drain, user->character_data().character_stat().hp);
    if (lost <= 0) {
      continue;
    }
    user->socket().SendPacket(
        net::packets::user::UserEffectLocalIncDecHpEx(-lost));
    field.user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteIncDecHpEx(target.character_id,
                                                       -lost),
        user);
    user->stat().IncHp(-lost);
    if (user->dead()) {
      util::LogInfo("[Field {}] {} died to the mob zone drain ({} HP)",
                    field.field_id(), target.character_id, lost);
    }
  }
}

int32_t MobZoneRecoveryRate(const field::Field& field, const user::User& user,
                            const MobZoneRecovery recovery) {
  if (field.mob_pool().active_zone_mob_count() == 0) {
    return kMobZoneFullRecoveryRate;
  }
  int32_t rate = kMobZoneFullRecoveryRate;
  for (const Mob& mob : field.mob_pool().mobs()) {
    if (!IsMobZoneEffectMob(mob)) {
      continue;
    }
    const wz::MobZoneRate zone_rate = MobZoneRateOfUser(mob, user);
    rate =
        std::min(rate, recovery == MobZoneRecovery::kHeal ? zone_rate.heal_rate
                                                          : zone_rate.consume);
  }
  return std::max(rate, 0);
}

}  // namespace lonems::game::mob
