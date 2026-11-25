#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>

#include "game/constants/mob/mob_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_pools.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr std::chrono::milliseconds kReturnTeleportClientLead{1000};
constexpr std::chrono::milliseconds kReturnTeleportDoneSlack{1000};

[[nodiscard]] uint16_t MobTimeZoneStartDelay(const int32_t level) {
  if (level < 1 ||
      std::cmp_greater(level, constants::kMobTimeZoneStartDelays.size())) {
    return constants::kMobTimeZoneStartDelays.back();
  }
  return constants::kMobTimeZoneStartDelays[static_cast<size_t>(level - 1)];
}

[[nodiscard]] bool FitsTimeZonePoint(const FieldPoint point) {
  return std::in_range<int16_t>(point.x) && std::in_range<int16_t>(point.y);
}

}  // namespace

bool Field::CreateMobTimeZone(const mob::Mob& caster,
                              const mob::MobSkillCast& cast,
                              const wz::MobSkillLevelData& data,
                              const FieldClock::time_point now) {
  const ObjectId caster_id = caster.object_id();
  const FieldPoint cast_point{.x = cast.x, .y = cast.y};
  FieldPoint zone = cast_point;
  if (Encounter* encounter = running_encounter()) {
    EncounterContext context(*instance_, now);
    if (const std::optional<FieldPoint> placed = encounter->PlaceTimeZone(
            context, caster, field_id(), cast.slot.level)) {
      zone = *placed;
    }
  }
  if (!FitsTimeZonePoint(zone)) {
    util::LogWarn(
        "[Field {}] mob {} time zone {} level {} placed at ({}, {}) off the "
        "field, cast at the caster",
        field_id(), caster_id, cast.slot.skill, cast.slot.level, zone.x,
        zone.y);
    zone = cast_point;
  }
  const AffectedArea* area = pools_->affected_area_pool.CreateMobSkillArea(
      caster_id, cast.slot.skill, cast.slot.level, data, zone, true, now,
      user_pool_, MobTimeZoneStartDelay(cast.slot.level));
  if (area == nullptr) {
    util::LogWarn("[Field {}] mob {} time zone {} level {} with no area",
                  field_id(), caster_id, cast.slot.skill, cast.slot.level);
    return false;
  }
  util::LogDebug("[Field {}] mob {} time zone {} level {} area {} at ({}, {})",
                 field_id(), caster_id, cast.slot.skill, cast.slot.level,
                 area->id, zone.x, zone.y);
  return true;
}

void Field::ApplyMobReturnTeleports(const mob::MobSkillPlan& plan,
                                    const mob::MobSkillCast& cast,
                                    const wz::MobSkillLevelData& data,
                                    const FieldClock::time_point now,
                                    mob::MobSkillEffectResult& result) {
  for (const uint32_t character_id : plan.user_list()) {
    user::User* target = user_pool_.Find(character_id);
    if (target == nullptr || target->dead() ||
        !MobDiseaseLands(*target, cast.slot.skill, cast.slot.level, data,
                         stat::CharacterTemporaryStat::kReturnTeleport)) {
      continue;
    }
    const user::FieldPosition at = target->position();
    const stat::TemporaryStatEntry entry =
        mob::MakeReturnTeleportStat(cast.slot.level, data, at.x, at.y, now);
    target->buffs().SetTemporaryStat(std::span(&entry, 1));
    util::LogDebug(
        "[Field {}] {} marked by return teleport {} level {} at ({}, {})",
        field_id(), character_id, cast.slot.skill, cast.slot.level, at.x, at.y);
    if (result.users_affected < std::numeric_limits<uint8_t>::max()) {
      ++result.users_affected;
    }
  }
}

void Field::BreakDownTimeZoneTimeOut(const ObjectId mob_id) {
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return;
  }
  user_pool_.Broadcast(
      net::packets::mob_pool::MobBreakDownTimeZoneTimeOut(mob_id), nullptr);
}

bool Field::SetMobBanbanCasting(const ObjectId mob_id, const bool casting) {
  mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  mob->set_banban_casting(casting);
  return true;
}

bool Field::OnReturnTeleportDone(user::User& user,
                                 const FieldClock::time_point now) {
  const stat::TemporaryStatEntry* held = user.buffs().temporary_stats().Get(
      stat::CharacterTemporaryStat::kReturnTeleport);
  if (user.field() != this || held == nullptr ||
      !mob::IsMobSkillReason(held->reason, mob::MobSkillId::kReturnTeleport)) {
    util::LogDebug("[Field {}] {} return teleport done with no mark",
                   field_id(), user.character_id());
    return false;
  }
  if (now + kReturnTeleportClientLead + kReturnTeleportDoneSlack <
      held->expire) {
    util::LogDebug(
        "[Field {}] {} return teleport done {} ms before the client's lead",
        field_id(), user.character_id(),
        std::chrono::duration_cast<std::chrono::milliseconds>(
            held->expire - now - kReturnTeleportClientLead)
            .count());
  }
  user.buffs().ResetTemporaryStat(held->reason);
  return true;
}

}  // namespace lonems::game::field
