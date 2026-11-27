#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <tuple>

#include "game/character/character_data.h"
#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/attack_post_step.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/explorer/magician/wizard_fire_poison.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "world/party/party.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

constexpr size_t kMercuryHealEndValue = 1;
constexpr size_t kMercuryNextHealValue = 2;
constexpr int64_t kMercuryHealStepMs = util::kMillisPerSecond;
constexpr size_t kMaxMercuryHealedMobs = kMaxSkillTargetMobs;

constexpr int64_t kNohimeFlatDotLine = util::kPercent;

[[nodiscard]] SkillBurn MakeNohimeFlatBurn(const int32_t skill_id,
                                           const wz::SkillLevelData& data) {
  return {.skill_id = skill_id,
          .lines = 1,
          .dot = data.dot(),
          .interval_seconds = std::max(data.dot_interval(), 1),
          .time_seconds = data.dot_time()};
}

[[nodiscard]] field::FieldPoint NohimeCasterPoint(const user::User& user) {
  return {.x = user.position().x, .y = user.position().y};
}

[[nodiscard]] bool IsInNohimeCasterRect(const user::User& caster,
                                        const wz::SkillLevelData& data,
                                        const mob::Mob& mob) {
  return IsInPartySkillRange(data, NohimeCasterPoint(caster),
                             IsFacingLeft(caster),
                             {.x = mob.x(), .y = mob.y()});
}

[[nodiscard]] bool IsMercuryHealTarget(const user::User& caster,
                                       const wz::SkillLevelData& data,
                                       const mob::Mob& mob) {
  return !mob.dead() && mob.mob_template().damaged_by_mob() != 0 &&
         IsInNohimeCasterRect(caster, data, mob);
}

[[nodiscard]] bool ListsMercuryHealTarget(const user::User& caster,
                                          const field::Field& field,
                                          const wz::SkillLevelData& data,
                                          const SkillTargetMobs& mobs) {
  return std::ranges::any_of(mobs.list(), [&](const uint32_t mob_id) {
    const mob::Mob* mob = field.mob_pool().Find(mob_id);
    return mob != nullptr && IsMercuryHealTarget(caster, data, *mob);
  });
}

void HealMercuryMobs(field::Field& field, const user::User& caster,
                     const wz::SkillLevelData& data, const int64_t amount,
                     const field::FieldClock::time_point now) {
  std::array<field::ObjectId, kMaxMercuryHealedMobs> healed{};
  size_t count = 0;
  for (const mob::Mob& mob : field.mob_pool().mobs()) {
    if (count == healed.size()) {
      break;
    }
    if (IsMercuryHealTarget(caster, data, mob)) {
      healed[count++] = mob.object_id();
    }
  }
  constexpr int32_t kNoMobAffectedSkill = 0;
  constexpr int32_t kNoMobAffectedLevel = 0;
  for (const field::ObjectId mob_id : std::span(healed).first(count)) {
    std::ignore = field.HealMob(mob_id, amount, kNoMobAffectedSkill,
                                kNoMobAffectedLevel, now);
  }
}

void StopMercuryMobHeal(user::User& user, const int32_t skill_id) {
  std::ignore = user.skills().SetSkillValue(skill_id, kMercuryHealEndValue, 0);
  std::ignore = user.skills().SetSkillValue(skill_id, kMercuryNextHealValue, 0);
}

void ReleaseIdleMercuryValues(user::User& user, const int32_t skill_id) {
  const SkillValues& values = user.skills().skill_values();
  if (values.Has(skill_id) &&
      values.Get(skill_id, kAttackPermitValue) == 0 &&
      values.Get(skill_id, kMercuryHealEndValue) == 0) {
    user.skills().ClearSkillValues(skill_id);
  }
}

[[nodiscard]] int64_t NohimeDotTickDamage(const mob::Mob& mob,
                                          const int32_t owner_job,
                                          const int64_t flat_damage) {
  const int32_t fixed =
      combat::GetMobFixedDamage(mob.mob_template(), mob.client_max_hp());
  if (fixed > 0) {
    return fixed;
  }
  if (const wz::MobDamageModification* rule =
          mob::FindDamageModification(mob.mob_template(), owner_job);
      rule != nullptr &&
      rule->type == wz::MobDamageModificationType::kFixed) {
    return std::max(rule->value, 1);
  }
  return flat_damage;
}

[[nodiscard]] mob::BurnedInfo MakeNohimeMobBurn(
    const mob::Mob& mob, const uint32_t owner_id, const int32_t owner_job,
    const SkillBurn& burn, const int64_t line,
    const std::chrono::steady_clock::time_point now) {
  mob::BurnedInfo info = MakeLineBurn(owner_id, burn, line, now);
  info.damage = util::ClampToInt32(
      NohimeDotTickDamage(mob, owner_job, int64_t{info.damage}));
  return info;
}

[[nodiscard]] bool CarriesWrathOfSaturn(const mob::Mob& mob) {
  const mob::MobTemporaryStatEntry* paralyze =
      mob.GetTemporaryStat(mob::MobStatFlag::kStun);
  return paralyze != nullptr &&
         paralyze->reason == SkillIdValue(SkillId::kCommon2WrathOfSaturn);
}

}

LONEMS_SKILL_HANDLER(SkillId::kCommon2BlessingOfMercury) {
  field::Field* field = user.field();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (field == nullptr || data.x() <= 0 || data.time() <= 0) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const int32_t heal_per_regen_step = util::ClampToInt32(
      int64_t{data.x()} * constants::kRegenHealInterval.count());
  const stat::TemporaryStatEntry regen =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kRegen,
                             heal_per_regen_step, skill, level, now);
  constexpr size_t kMembers = world::party::kMaxPartyMembers;
  std::array<user::User*, kMembers> members{};
  const size_t member_count = FindPartySkillTargets(
      user, skill, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits), members);
  user.buffs().SetTemporaryStat(std::span(&regen, 1));
  ShareTemporaryStats(user, skill, level,
                      std::span(members).first(member_count),
                      std::span(&regen, 1));
  GrantAttackPermit(user, skill.skill_id(), now);
  if (!ListsMercuryHealTarget(user, *field, data, request.target_mobs)) {
    return;
  }
  const int64_t now_ms = util::SteadyMillis(now);
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kMercuryHealEndValue,
      now_ms + (int64_t{data.time()} * util::kMillisPerSecond));
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kMercuryNextHealValue, now_ms + kMercuryHealStepMs);
}

LONEMS_SKILL_EVENT(SkillId::kCommon2BlessingOfMercury, SkillEvent::kFieldTick) {
  const int32_t skill_id = skill.skill_id();
  if (!user.skills().skill_values().Has(skill_id)) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const int64_t now_ms = util::SteadyMillis(now);
  const int64_t granted =
      user.skills().skill_values().Get(skill_id, kAttackPermitValue);
  if (granted > 0 && now_ms - granted > kHealAttackWindow.count()) {
    std::ignore = user.skills().SetSkillValue(skill_id, kAttackPermitValue, 0);
  }
  const int64_t end =
      user.skills().skill_values().Get(skill_id, kMercuryHealEndValue);
  int64_t next =
      user.skills().skill_values().Get(skill_id, kMercuryNextHealValue);
  field::Field* field = user.field();
  if (end > 0 && (field == nullptr || user.dead())) {
    StopMercuryMobHeal(user, skill_id);
  } else if (end > 0) {
    int64_t steps = 0;
    while (next <= now_ms && next <= end) {
      ++steps;
      next += kMercuryHealStepMs;
    }
    const wz::SkillLevelData data = skill.GetLevelData(level);
    if (steps > 0) {
      HealMercuryMobs(*field, user, data, steps * data.x(), now);
    }
    if (next > end) {
      StopMercuryMobHeal(user, skill_id);
    } else {
      std::ignore =
          user.skills().SetSkillValue(skill_id, kMercuryNextHealValue, next);
    }
  }
  ReleaseIdleMercuryValues(user, skill_id);
}

LONEMS_SKILL_EVENT(SkillId::kCommon2BlessingOfMercury, SkillEvent::kEnterField) {
  if (user.skills().skill_values().Has(skill.skill_id())) {
    StopMercuryMobHeal(user, skill.skill_id());
    ReleaseIdleMercuryValues(user, skill.skill_id());
  }
}

LONEMS_ATTACK_GATE(SkillId::kCommon2BlessingOfMercury) {
  const int64_t granted =
      user.skills().skill_values().Get(request.skill_id, kAttackPermitValue);
  const int64_t elapsed = util::SteadyMillis(now) - granted;
  if (request.target_count != 0 || granted <= 0 || elapsed < 0 ||
      elapsed > kHealAttackWindow.count()) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no target-free CP 107 right after an accepted CP 229"};
  }
  std::ignore =
      user.skills().SetSkillValue(request.skill_id, kAttackPermitValue, 0);
  ReleaseIdleMercuryValues(user, request.skill_id);
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

LONEMS_ATTACK_HANDLER(SkillId::kCommon2CurseOfVenus) {
  field::Field* field = user.field();
  const stat::LearnedSkill learned =
      user.skills().GetLearnedSkill(request.skill_id);
  if (field == nullptr || user.dead() || !learned.learned()) {
    return;
  }
  const std::span<const combat::AttackTargetResult> hits =
      result.target_list();
  if (hits.empty()) {
    return;
  }
  const auto damaged =
      std::ranges::find_if(hits, [](const combat::AttackTargetResult& target) {
        return target.damage > 0;
      });
  const auto hit = damaged != hits.end() ? damaged : hits.begin();
  std::ignore = field->affected_area_pool().CreateSkillArea(
      user.character_id(), *learned.entry, learned.level,
      field::FieldPoint{.x = hit->x, .y = hit->y}, request.left, std::nullopt,
      std::chrono::steady_clock::now(), field->user_pool());
}

LONEMS_AFFECTED_AREA_TICK(SkillId::kCommon2CurseOfVenus) {
  const user::User* owner = field.user_pool().Find(area.owner_id);
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(area.skill_id);
  if (owner == nullptr || owner->dead() || entry == nullptr) {
    return;
  }
  const wz::SkillLevelData data = entry->GetLevelData(area.level);
  const SkillBurn burn = MakeNohimeFlatBurn(area.skill_id, data);
  if (burn.dot <= 0 || burn.time_seconds <= 0) {
    return;
  }
  const std::chrono::seconds interval{burn.interval_seconds};
  const int32_t owner_job = owner->character_data().character_stat().job;
  for (const mob::Mob& mob : field.mob_pool().mobs()) {
    if (mob.dead() || !area.rect.ContainsMob(mob) ||
        mob.FindBurn(area.owner_id, area.skill_id, now) != nullptr ||
        !field.affected_area_pool().TakeDotHit(area.id, mob.object_id(),
                                               interval, now)) {
      continue;
    }
    const int64_t line = CarriesWrathOfSaturn(mob)
                             ? kNohimeFlatDotLine + data.z()
                             : kNohimeFlatDotLine;
    std::ignore = field.SetMobBurned(
        mob.object_id(),
        MakeNohimeMobBurn(mob, area.owner_id, owner_job, burn, line, now),
        now);
  }
}

LONEMS_SKILL_HANDLER(SkillId::kCommon2WrathOfSaturn) {
  field::Field* field = user.field();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const SkillBurn burn = MakeNohimeFlatBurn(skill.skill_id(), data);
  if (field == nullptr || burn.dot <= 0 || burn.time_seconds <= 0) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const auto limit = static_cast<size_t>(std::max(data.mob_count(), 1));
  std::array<field::ObjectId, kMaxSkillTargetMobs> struck{};
  size_t count = 0;
  for (const uint32_t mob_id : request.target_mobs.list()) {
    if (count == limit) {
      break;
    }
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead() ||
        std::ranges::contains(std::span(struck).first(count), mob_id) ||
        !IsInNohimeCasterRect(user, data, *mob)) {
      continue;
    }
    struck[count++] = mob_id;
  }
  const mob::MobTemporaryStatEntry paralyze{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = skill.skill_id(),
      .expire = now + std::chrono::seconds(burn.time_seconds)};
  const int32_t owner_job = user.character_data().character_stat().job;
  for (const field::ObjectId mob_id : std::span(struck).first(count)) {
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead() ||
        !RollSkillProp(*field, data.prop())) {
      continue;
    }
    const mob::BurnedInfo dot =
        MakeNohimeMobBurn(*mob, user.character_id(), owner_job, burn,
                          kNohimeFlatDotLine, now);
    std::ignore =
        field->SetMobTemporaryStat(mob_id, std::span(&paralyze, 1), now);
    std::ignore = field->SetMobBurned(mob_id, dot, now);
  }
}

}
