#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <ratio>
#include <span>

#include "game/constants/mob/mob_constants.h"
#include "game/field/field.h"
#include "game/field/field_pools.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kFireWalkAreaSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kAreaPoison);

struct FireWalkTrail {
  int32_t step = 0;
  int32_t area_level = 0;
  const wz::MobSkillLevelData* area = nullptr;
};

[[nodiscard]] bool HoldsFireWalkPassive(const wz::MobTemplate& mob_template,
                                        const int32_t skill,
                                        const int32_t level) {
  return skill == constants::kFireWalkPassiveSkill &&
         std::ranges::any_of(mob_template.passives(),
                             [&](const wz::MobSkillRef& passive) {
                               return passive.skill == skill &&
                                      passive.level == level;
                             });
}

[[nodiscard]] std::optional<FireWalkTrail> FindFireWalkTrail(
    const int32_t level) {
  const wz::SkillInfo& skills = wz::SkillInfo::Get();
  const wz::MobSkillLevelData* passive =
      skills.GetMobSkillLevelData(constants::kFireWalkPassiveSkill, level);
  if (passive == nullptr || passive->x <= 0 ||
      passive->call_skill != kFireWalkAreaSkill) {
    return std::nullopt;
  }
  const int32_t area_level = passive->property.GetInt("level", 0);
  if (!mob::IsMobCallSkillApplicable(kFireWalkAreaSkill, area_level)) {
    return std::nullopt;
  }
  const wz::MobSkillLevelData* area =
      skills.GetMobSkillLevelData(kFireWalkAreaSkill, area_level);
  if (area == nullptr) {
    return std::nullopt;
  }
  return FireWalkTrail{
      .step = passive->x, .area_level = area_level, .area = area};
}

[[nodiscard]] int32_t FireWalkReachPx(const wz::MobTemplate& mob_template,
                                      const int32_t step) {
  const int64_t walk_percent =
      std::max(constants::kMobSpeedBasePercent + mob_template.speed(), 0);
  const int64_t move_path_px =
      int64_t{constants::kPhysicsWalkSpeedPx} * walk_percent *
      constants::kMobMovePathLongestFlush.count() /
      (int64_t{constants::kMobSpeedBasePercent} * std::milli::den);
  return step + constants::kFireWalkSlackPx +
         static_cast<int32_t>(move_path_px);
}

[[nodiscard]] bool FireWalkSpotFree(const AffectedAreaPool& areas,
                                    const ObjectId mob_id, const int16_t x,
                                    const int32_t step,
                                    const FieldClock::time_point now) {
  size_t owned = 0;
  for (const AffectedArea& area : areas.areas()) {
    if (area.type != AffectedAreaType::kMob || area.owner_id != mob_id ||
        area.skill_id != kFireWalkAreaSkill) {
      continue;
    }
    const bool same_step_from_another_copy =
        std::abs(int32_t{area.x} - x) * 2 <= step &&
        now - area.created < constants::kMobMovePathLongestFlush;
    if (same_step_from_another_copy ||
        ++owned >= constants::kMaxFireWalkAreas) {
      return false;
    }
  }
  return areas.mob_area_count() < kMaxMobAffectedAreas;
}

}

void Field::OnMobCreateFireWalk(const user::User& user, const ObjectId mob_id,
                                const int32_t skill, const int32_t level,
                                const int16_t x, const int16_t y,
                                const FieldClock::time_point now) {
  if (user.field() != this || user.dead()) {
    return;
  }
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (mob == nullptr || mob->dead() || now < mob->active_at() ||
      !HoldsFireWalkPassive(mob->mob_template(), skill, level)) {
    return;
  }
  const std::optional<FireWalkTrail> trail = FindFireWalkTrail(level);
  if (!trail) {
    return;
  }
  const int32_t reach = FireWalkReachPx(mob->mob_template(), trail->step);
  if (std::abs(int32_t{x} - mob->x()) > reach ||
      std::abs(int32_t{y} - mob->y()) > constants::kFireWalkSlackPx) {
    if (TakeHazardRefusalLog(now)) {
      util::LogDebug(
          "[Field {}] fire walk of mob {} at ({}, {}) from {} refused: the "
          "server's mob is at ({}, {}), reach {}",
          field_id(), mob_id, x, y, user.character_id(), mob->x(), mob->y(),
          reach);
    }
    return;
  }
  if (!FireWalkSpotFree(pools_->affected_area_pool, mob_id, x, trail->step,
                        now)) {
    return;
  }
  const mob::MobSkillCast cast{
      .slot = mob::MakeMobCallSkillSlot(kFireWalkAreaSkill, trail->area_level),
      .left = mob->facing_left(),
      .x = x,
      .y = y};
  static_cast<void>(CreateMobAreaPoison(*mob, cast, *trail->area, now));
}

}
