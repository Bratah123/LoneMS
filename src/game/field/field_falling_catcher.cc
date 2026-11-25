#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/field/field.h"
#include "game/field/field_pools.h"
#include "game/field/pool/falling_catcher_pool.h"
#include "game/mob/mob_skill.h"
#include "net/packets/field/field_packet.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/effect_art_info.h"

namespace lonems::game::field {

namespace {

[[nodiscard]] bool FallingCatcherDiseaseAlreadyActive(
    const user::User& user, const FallingCatcherHit hit,
    const FieldClock::time_point now) {
  const std::optional<stat::CharacterTemporaryStat> disease =
      mob::GetMobDiseaseStat(hit.skill);
  return disease &&
         mob::IsMobDiseaseActive(user.buffs().temporary_stats(), *disease, now);
}

}  // namespace

uint32_t Field::CreateFallingCatchers(
    const std::string_view effect,
    const std::span<const FallingCatcherPoint> points,
    const FallingCatcherHit hit, const FieldClock::time_point now) {
  const wz::DebuffEffectArt* art =
      wz::EffectArtInfo::Get().GetDebuffEffectArt(effect);
  if (art == nullptr) {
    util::LogWarn(
        "[Field {}] falling catcher '{}' refused: Effect.wz has no "
        "DebuffEffect.img/{} range",
        field_id(), effect, effect);
    return 0;
  }
  if (points.empty() || points.size() > kMaxFallingCatcherPoints) {
    util::LogWarn(
        "[Field {}] falling catcher '{}' refused: {} points, it takes 1 to {}",
        field_id(), effect, points.size(), kMaxFallingCatcherPoints);
    return 0;
  }
  const uint32_t key =
      pools_->falling_catcher_pool.Create(*art, points, hit, now);
  if (key == 0) {
    util::LogWarn(
        "[Field {}] falling catcher '{}' refused: the field holds {} live "
        "calls",
        field_id(), effect, kMaxFallingCatchers);
    return 0;
  }
  user_pool_.Broadcast(
      net::packets::field::FieldCreateFallingCatcher(art->effect, key, points));
  return key;
}

FallingCatcherCatch Field::TakeFallingCatcherHit(
    const user::User& user, const uint32_t key,
    const FieldClock::time_point now) {
  if (user.dead() || user.field() != this) {
    return {.refusal = FallingCatcherRefusal::kNotLiving, .on_hit = {}};
  }
  return pools_->falling_catcher_pool.Catch(
      key, user.character_id(), user.position().x, user.position().y, now);
}

bool Field::ApplyFallingCatcherHit(user::User& user, const uint32_t key,
                                   const FieldClock::time_point now) {
  const FallingCatcherCatch caught = TakeFallingCatcherHit(user, key, now);
  if (!caught.accepted()) {
    if (TakeHazardRefusalLog(now)) {
      util::LogDebug("[Field {}] {} falling catcher {} at ({}, {}) refused: {}",
                     field_id(), user.character_id(), key, user.position().x,
                     user.position().y,
                     FallingCatcherRefusalName(caught.refusal));
    }
    return false;
  }
  if (caught.on_hit.skill != 0 &&
      !FallingCatcherDiseaseAlreadyActive(user, caught.on_hit, now) &&
      !ApplyMobDisease(user, caught.on_hit.skill, caught.on_hit.level, now)) {
    util::LogDebug(
        "[Field {}] falling catcher {} disease {}/{} on {} did not land",
        field_id(), key, caught.on_hit.skill, caught.on_hit.level,
        user.character_id());
  }
  return true;
}

void Field::UpdateFallingCatchers(const FieldClock::time_point now) {
  if (!pools_->falling_catcher_pool.empty()) {
    pools_->falling_catcher_pool.Sweep(now);
  }
}

}  // namespace lonems::game::field
