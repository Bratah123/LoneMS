#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/cygnus/wind_breaker/wind_breaker.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "user/combat/user_skills.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Albatross and its four indie stats, which Albatross Max's four follow
constexpr size_t kAlbatrossStats = 5;
// A flower's SkillValues slot, the steady clock ms of its next aura pass
constexpr size_t kEmeraldAuraReadyValue = 0;
// Emerald Dust sets the most stats, three
constexpr size_t kMaxEmeraldAuraStats = 3;
// The flower's lt / rb is the same on both sides, so no side mirrors it
constexpr bool kEmeraldAuraFacesLeft = true;
// Pinpoint Pierce marks bosses too
constexpr bool kPinpointPierceOnBosses = true;

bool IsEmeraldAuraSkill(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kWindBreaker3EmeraldFlower) ||
         skill_id == SkillIdValue(SkillId::kWindBreaker4EmeraldDust);
}

// A mob holds one entry per stat, so an aura yields to any other skill's
bool MaySetEmeraldAura(const mob::Mob& mob,
                       const mob::MobTemporaryStatEntry& aura,
                       const bool bosses) {
  if (!bosses && mob.IsBossMob()) {
    return false;
  }
  const mob::MobTemporaryStatEntry* held = mob.GetTemporaryStat(aura.stat);
  if (held == nullptr) {
    return true;
  }
  const int32_t held_value = std::abs(held->value);
  const int32_t aura_value = std::abs(aura.value);
  return held->reason == aura.reason
             ? held_value <= aura_value
             : IsEmeraldAuraSkill(held->reason) && held_value < aura_value;
}

}  // namespace

void ApplyAlbatross(user::User& user, const wz::SkillEntry& skill,
                    const int32_t level) {
  const bool upgraded =
      skill.skill_id() == SkillIdValue(SkillId::kWindBreaker4AlbatrossMax);
  user.buffs().ResetTemporaryStat(
      SkillIdValue(upgraded ? SkillId::kWindBreaker3Albatross
                            : SkillId::kWindBreaker4AlbatrossMax));
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  // CAvatar::SetAlbatross 0x568C10 reads the wings from level data n of r
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kAlbatross, level, skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             data.indie_pad(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMHP,
                             data.indie_mhp(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieCr, data.indie_cr(),
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieBooster,
                             data.indie_booster(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieIgnoreMobpdpR,
                             data.ignore_mobpdp_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieAsrR,
                             data.indie_asr_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieTerR,
                             data.indie_ter_r(), skill, level, now),
  };
  user.buffs().SetTemporaryStat(
      std::span(entries).first(upgraded ? entries.size() : kAlbatrossStats));
}

void TickEmeraldAura(user::User& user, const wz::SkillEntry& skill,
                     const int32_t level,
                     const std::span<const EmeraldAuraStat> stats) {
  field::Field* field = user.field();
  const int32_t skill_id = skill.skill_id();
  if (level <= 0 || field == nullptr || stats.size() > kMaxEmeraldAuraStats ||
      field->summoned_pool().CountOwned(user.character_id(), skill_id) == 0) {
    if (user.skills().skill_values().Has(skill_id)) {
      user.skills().ClearSkillValues(skill_id);
    }
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms <
          user.skills().skill_values().Get(skill_id, kEmeraldAuraReadyValue) ||
      !user.skills().SetSkillValue(
          skill_id, kEmeraldAuraReadyValue,
          now_ms + constants::kEmeraldAuraInterval.count())) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const field::FieldClock::time_point now = field::FieldClock::now();
  std::array<mob::MobTemporaryStatEntry, kMaxEmeraldAuraStats> entries{};
  for (size_t index = 0; index < stats.size(); ++index) {
    entries[index] = mob::MobTemporaryStatEntry{
        .stat = stats[index].stat,
        .value = (data.*stats[index].value)(),
        .reason = skill_id,
        .expire = now + constants::kEmeraldAuraLinger};
  }
  for (const summoned::Summoned& flower : field->summoned_pool().summoned()) {
    if (flower.owner_id() != user.character_id() ||
        flower.skill_id() != skill_id) {
      continue;
    }
    const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
        data, field::FieldPoint{.x = flower.x(), .y = flower.y()},
        kEmeraldAuraFacesLeft);
    if (!rect) {
      continue;
    }
    for (const mob::Mob& mob : field->mob_pool().mobs()) {
      if (mob.dead() || !rect->ContainsMob(mob)) {
        continue;
      }
      std::array<mob::MobTemporaryStatEntry, kMaxEmeraldAuraStats> allowed{};
      size_t count = 0;
      for (size_t index = 0; index < stats.size(); ++index) {
        if (MaySetEmeraldAura(mob, entries[index], stats[index].bosses)) {
          allowed[count++] = entries[index];
        }
      }
      if (count != 0) {
        std::ignore = field->SetMobTemporaryStat(
            mob.object_id(), std::span(allowed).first(count), now);
      }
    }
  }
}

LONEMS_SKILL_HANDLER(SkillId::kWindBreaker3Albatross) {
  ApplyAlbatross(user, skill, level);
}

// Its text: the target takes x percent more damage. PDamageForPvM 0xD336BE
LONEMS_ATTACK_HANDLER(SkillId::kWindBreaker3PinpointPierce) {
  mob::MobTemporaryStatEntry mark{
      .stat = mob::MobStatFlag::kAddDamParty,
      .value = skill.x(),
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + constants::kPinpointPierceDebuff};
  mark.extra[mob::kAddDamPartyOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  mark.extra[mob::kAddDamPartyPartyExtra] =
      static_cast<int32_t>(user.party().party_members().party_id);
  SetHitMobStatus(user, result, std::span(&mark, 1), kSkillPropAlways,
                  kPinpointPierceOnBosses);
}

LONEMS_SKILL_EVENT(SkillId::kWindBreaker3EmeraldFlower,
                   SkillEvent::kFieldTick) {
  TickEmeraldAura(user, skill, level, kEmeraldFlowerAura);
}

// The client only starts the micro buff, the Weapon ATT of its text is ours
LONEMS_SKILL_EVENT(SkillId::kWindBreaker3SecondWind,
                   SkillEvent::kMobHitMissed) {
  const SkillEventData::MobHitMissed& missed = event.mob_hit_missed;
  if (level <= 0 || missed.damage != kEvadedHitDamage ||
      missed.page_guard != combat::PageGuard::kNone || missed.guard != 0) {
    return;
  }
  SendDodgeSkillReadyOnEvasion(user, skill.skill_id(), missed);
  static constexpr std::array<SkillStat, 1> kRows = {{
      {CharacterTemporaryStat::kIndiePAD, wz::SkillField::kIndiePad},
  }};
  SetSkillStats(user, skill, level, kRows);
}

}  // namespace lonems::game::skill
