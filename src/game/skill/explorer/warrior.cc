#include "game/skill/explorer/warrior.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <span>
#include <tuple>

#include "game/field/field.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

constexpr int32_t kPercent = 100;
// DecodeTemporary 0xD297CF -> MobStat+512, which the client never reads
constexpr int32_t kMagicCrashValue = 1;

constexpr std::array kCrashedStats{
    mob::MobStatFlag::kPowerUp,  mob::MobStatFlag::kMagicUp,
    mob::MobStatFlag::kPGuardUp, mob::MobStatFlag::kMGuardUp,
    mob::MobStatFlag::kPImmune,  mob::MobStatFlag::kMImmune,
    mob::MobStatFlag::kPCounter, mob::MobStatFlag::kMCounter,
};

// ACC and EVA are a buff only above 0, as a debuff shares the same stat
[[nodiscard]] mob::MobStatFlags GetCrashedStats(const mob::Mob& mob) {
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
        field->rng()->NextInt(0, kPercent - 1) >= data.prop()) {
      continue;
    }
    std::ignore =
        field->ResetMobTemporaryStat(mob_id, GetCrashedStats(*mob), now);
    std::ignore = field->SetMobTemporaryStat(mob_id, std::span(&crash, 1), now);
  }
}

}  // namespace

void ApplyMapleWarrior(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level) {
  const stat::TemporaryStatEntry warrior = MakeSkillTemporaryStat(
      stat::CharacterTemporaryStat::kBasicStatUp, skill.GetLevelData(level).x(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&warrior, 1));
}

void ApplyEpicAdventure(user::User& user, const wz::SkillEntry& skill,
                        const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndieMaxDamageOver,
                             data.indie_max_damage_over(), skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

void CureMobDiseases(user::User& user) {
  while (true) {
    const auto entries = user.temporary_stats().entries();
    const auto disease = std::ranges::find_if(entries, mob::IsMobDiseaseEntry);
    if (disease == entries.end()) {
      return;
    }
    user.ResetTemporaryStat(disease->reason);
  }
}

// The x% hit reduction near the attacker is passive, CUserLocal::SetDamaged
LONEMS_SKILL_HANDLER(SkillId::kSwordmanIronBody) {
  const stat::TemporaryStatEntry pdd =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kIndiePDD,
                             skill.GetLevelData(level).indie_pdd(), skill,
                             level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&pdd, 1));
}

// DoActiveSkill_BoundJump 0x1548520 jumps on its own and sends only the cost
LONEMS_SKILL_HANDLER(SkillId::kSwordmanWarLeap) {}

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

}  // namespace lonems::game::skill
