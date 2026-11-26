#include "game/field/encounter/dazzle.h"

#include <algorithm>
#include <chrono>
#include <optional>
#include <span>

#include "game/character/character_data.h"
#include "game/constants/skill/combat_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_geometry.h"
#include "game/stat/temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"

namespace lonems::game::field {
namespace {

constexpr int32_t kDazzleCastSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kDazzle);
constexpr int32_t kDazzleWalkLeft = 1;
constexpr int32_t kDazzleWalkRight = 2;
using DazzleCts = stat::CharacterTemporaryStat;

}

void SetEncounterStat(user::User& user, const stat::CharacterTemporaryStat stat,
                      const int32_t value, const int32_t reason,
                      const int32_t seconds, const FieldClock::time_point now,
                      const FieldClock::duration grace) {
  stat::TemporaryStatEntry entry;
  entry.stat = stat;
  entry.value = value;
  entry.reason = reason;
  entry.duration_ms = seconds * util::kMillisPerSecond32;
  entry.expire = seconds > 0 ? now + std::chrono::seconds(seconds) + grace
                             : FieldClock::time_point::max();
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

bool BodyOverlaps(const user::FieldPosition& at, const mob::MobRect& rect) {
  return at.x + constants::kUserBodyHalfWidth >= rect.left &&
         at.x - constants::kUserBodyHalfWidth <= rect.right &&
         at.y >= rect.top && at.y - constants::kUserBodyHeight <= rect.bottom;
}

int64_t DazzleHealAmount(const int64_t max_hp, const int32_t boss_heal) {
  return max_hp / util::kPercent32 * boss_heal +
         max_hp % util::kPercent32 * boss_heal / util::kPercent32;
}

bool DazzleCasts::Apply(user::User& user, const Field& field,
                        const mob::Mob& caster, const int32_t level,
                        const FieldClock::time_point now) {
  const wz::MobSkillLevelData* data =
      mob::GetUsableDiseaseLevel(kDazzleCastSkill, level);
  if (user.dead() || caster.dead() || data == nullptr ||
      !mob::IsEncounterDisease(kDazzleCastSkill, level)) {
    return false;
  }
  auto slot =
      std::ranges::find(casts_, user.character_id(), &Cast::character_id);
  if (slot == casts_.end()) {
    slot = std::ranges::find(casts_, 0U, &Cast::character_id);
  }
  if (slot == casts_.end()) {
    return false;
  }
  const int32_t seconds = data->after_effect;
  *slot = {.caster = caster.object_id(),
           .character_id = user.character_id(),
           .field_id = field.field_id(),
           .level = level,
           .deadline = now + std::chrono::seconds(seconds),
           .local_body = mob::GetMobLocalBody(caster)};
  const int32_t direction =
      caster.x() < user.position().x ? kDazzleWalkLeft : kDazzleWalkRight;
  SetEncounterStat(user, DazzleCts::kAttract, direction,
                   mob::MobSkillReason(kDazzleCastSkill, level), seconds, now);
  return true;
}

std::optional<DazzleDrain> DazzleCasts::Hit(user::User& user, Field& field,
                                            const int32_t template_id,
                                            const FieldClock::time_point now) {
  auto cast =
      std::ranges::find(casts_, user.character_id(), &Cast::character_id);
  if (cast == casts_.end() || user.dead() || user.field() != &field ||
      cast->field_id != field.field_id() || now >= cast->deadline) {
    return std::nullopt;
  }
  const mob::Mob* caster = field.mob_pool().Find(cast->caster);
  const int32_t reason = mob::MobSkillReason(kDazzleCastSkill, cast->level);
  const stat::TemporaryStatEntry* held =
      user.buffs().temporary_stats().Get(DazzleCts::kAttract);
  if (caster == nullptr || caster->dead() ||
      caster->template_id() != template_id || held == nullptr ||
      held->reason != reason) {
    return std::nullopt;
  }
  const wz::MobSkillLevelData* data =
      mob::GetUsableDiseaseLevel(kDazzleCastSkill, cast->level);
  if (!cast->local_body || data == nullptr ||
      !BodyOverlaps(user.position(),
                    mob::PlaceMobBody(*caster, *cast->local_body))) {
    return std::nullopt;
  }
  const DazzleDrain drain{.caster = cast->caster,
                          .boss_heal = data->boss_heal};
  *cast = {};
  user.buffs().ResetTemporaryStat(reason);
  user.stat().IncHp(-user.character_data().character_stat().hp);
  return drain;
}

std::optional<ObjectId> DazzleCasts::CasterOf(
    const uint32_t character_id) const {
  if (character_id == 0) {
    return std::nullopt;
  }
  const auto cast =
      std::ranges::find(casts_, character_id, &Cast::character_id);
  if (cast == casts_.end()) {
    return std::nullopt;
  }
  return cast->caster;
}

void DazzleCasts::Forget(const uint32_t character_id) {
  if (character_id == 0) {
    return;
  }
  if (auto cast =
          std::ranges::find(casts_, character_id, &Cast::character_id);
      cast != casts_.end()) {
    *cast = {};
  }
}

void DazzleCasts::Forget(user::User& user) {
  Forget(user.character_id());
  const stat::TemporaryStatEntry* held =
      user.buffs().temporary_stats().Get(DazzleCts::kAttract);
  if (held == nullptr ||
      !mob::IsMobSkillReason(held->reason, mob::MobSkillId::kDazzle)) {
    return;
  }
  const int32_t reason = held->reason;
  user.buffs().ResetTemporaryStat(reason);
}

void DazzleCasts::Clear() { casts_ = {}; }

}
