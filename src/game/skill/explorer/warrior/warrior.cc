#include "game/skill/explorer/warrior/warrior.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <tuple>

#include "game/character/character_stat.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// DecodeTemporary 0xD297CF -> MobStat+512, which the client never reads
constexpr int32_t kMagicCrashValue = 1;

constexpr std::array kCrashedStats{
    mob::MobStatFlag::kPowerUp,  mob::MobStatFlag::kMagicUp,
    mob::MobStatFlag::kPGuardUp, mob::MobStatFlag::kMGuardUp,
    mob::MobStatFlag::kPImmune,  mob::MobStatFlag::kMImmune,
    mob::MobStatFlag::kPCounter, mob::MobStatFlag::kMCounter,
};

// Each mob the client listed rolls prop on its own
void CrashTargetMobs(const user::User& user, const wz::SkillEntry& skill,
                     const int32_t level, const SkillUseRequest& request) {
  field::Field* field = user.field();
  if (field == nullptr || field->rng() == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry crash{
      .stat = mob::MobStatFlag::kMagicCrash,
      .value = kMagicCrashValue,
      .reason = request.skill_id,
      .expire = now + std::chrono::seconds(data.time())};
  const user::FieldPosition& caster = user.position();
  for (const uint32_t mob_id : request.target_mobs.list()) {
    const mob::Mob* mob = field->mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead() ||
        !IsInPartySkillRange(data, {.x = caster.x, .y = caster.y},
                             (caster.move_action & 1) != 0,
                             {.x = mob->x(), .y = mob->y()}) ||
        !RollSkillProp(*field, data.prop())) {
      continue;
    }
    std::ignore =
        field->ResetMobTemporaryStat(mob_id, GetMobBuffStats(*mob), now);
    std::ignore = field->SetMobTemporaryStat(mob_id, std::span(&crash, 1), now);
  }
}

}  // namespace

// ACC and EVA are a buff only above 0, as a debuff shares the same stat
mob::MobStatFlags GetMobBuffStats(const mob::Mob& mob) {
  mob::MobStatFlags flags;
  for (const mob::MobStatFlag stat : kCrashedStats) {
    flags.Set(stat);
  }
  for (const mob::MobStatFlag stat :
       {mob::MobStatFlag::kACC, mob::MobStatFlag::kEVA}) {
    if (const mob::MobTemporaryStatEntry* entry = mob.GetTemporaryStat(stat);
        entry != nullptr && entry->value > 0) {
      flags.Set(stat);
    }
  }
  return flags;
}

mob::BurnedInfo MakeDotBurn(const user::User& user,
                            const wz::SkillLevelData& data,
                            const int32_t skill_id,
                            const combat::AttackTargetResult& target,
                            const std::chrono::steady_clock::time_point now) {
  const int32_t interval =
      std::max(data.dot_interval(), 1) * util::kMillisPerSecond32;
  const int32_t duration = data.dot_time() * util::kMillisPerSecond32;
  const int64_t mean = target.damage / std::max(data.attack_count(), 1);
  return mob::BurnedInfo{.character_id = user.character_id(),
                         .skill_id = skill_id,
                         .damage = util::ClampToInt32(std::max<int64_t>(
                             mean * data.dot() / util::kPercent32, 1)),
                         .interval = interval,
                         .end = now + std::chrono::milliseconds(duration),
                         .dot_animation = interval + duration,
                         .dot_count = duration / interval};
}

// The x% hit reduction near the attacker is passive, CUserLocal::SetDamaged
LONEMS_SKILL_BUFF(SkillId::kSwordmanIronBody,
                  {stat::CharacterTemporaryStat::kIndiePDD,
                   wz::SkillField::kIndiePdd})

LONEMS_SKILL_HANDLER(SkillId::kHeroMagicCrash) {
  CrashTargetMobs(user, skill, level, request);
}

LONEMS_SKILL_HANDLER(SkillId::kPaladinMagicCrash) {
  CrashTargetMobs(user, skill, level, request);
}

LONEMS_SKILL_HANDLER(SkillId::kDarkKnightMagicCrash) {
  CrashTargetMobs(user, skill, level, request);
}

LONEMS_SKILL_HANDLER(SkillId::kMichael3MagicCrash) {
  CrashTargetMobs(user, skill, level, request);
}

void TickSelfRecovery(user::User& user, const wz::SkillEntry& skill,
                      const int32_t level) {
  if (level <= 0 || user.dead()) {
    return;
  }
  const int64_t now_ms = util::NowSteadyMillis();
  if (now_ms < user.skills().skill_values().Get(skill.skill_id(),
                                                kSelfRecoveryReadyValue)) {
    return;
  }
  std::ignore =
      user.skills().SetSkillValue(skill.skill_id(), kSelfRecoveryReadyValue,
                                  now_ms + kSelfRecoveryInterval.count());
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const character::CharacterStat& stat = user.character_data().character_stat();
  if (const int32_t hp =
          std::min(data.hp(), user.stat().basic_stat().mhp - stat.hp);
      hp > 0) {
    user.stat().IncHp(hp);
  }
  if (const int32_t mp =
          std::min(data.mp(), user.stat().basic_stat().mmp - stat.mp);
      mp > 0) {
    user.stat().IncMp(mp);
  }
}

}  // namespace lonems::game::skill
