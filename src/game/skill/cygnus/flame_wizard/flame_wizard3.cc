#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// ReviveOnce n, which IsSetReviveOnce 0x40CAD0 tests for nonzero
constexpr int32_t kReviveOnceArmed = 1;
// Cinder Maelstrom's mob may stand this far past its rect
constexpr int32_t kCinderMaelstromMobSlack = 50;
// The 12111023 SkillValues slot: 1 while the revive's 12111029 is unused
constexpr size_t kPhoenixRunTeleportValue = 0;
constexpr int64_t kPhoenixRunTeleportOpen = 1;

}  // namespace

// The client casts at the nearest mob in the rect and names it
LONEMS_SKILL_USE_GATE(SkillId::kFlameWizard3CinderMaelstrom) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.summon ||
      request.summon->target_mob_id == 0) {
    return std::string_view("no target mob");
  }
  const mob::Mob* mob = field->mob_pool().Find(request.summon->target_mob_id);
  if (mob == nullptr || mob->dead()) {
    return std::string_view("the target mob is not alive here");
  }
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillRect(skill.GetLevelData(level),
                           {.x = user.position().x, .y = user.position().y},
                           request.summon->position.left);
  if (rect && !rect->Contains({.x = mob->x(), .y = mob->y()},
                              kCinderMaelstromMobSlack)) {
    return std::string_view("the target mob is outside the skill rect");
  }
  return std::nullopt;
}

// CSummoned::TryDoingAttack 0xD55C80 attacks in place like 5321003
LONEMS_SUMMONED_TYPE(SkillId::kFlameWizard3CinderMaelstrom,
                     summoned::MoveAbility::kStop,
                     summoned::AssistType::kAttack);

LONEMS_SKILL_HANDLER(SkillId::kFlameWizard3PhoenixRun1023) {
  const stat::TemporaryStatEntry revive = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kReviveOnce, kReviveOnceArmed, skill, level,
      stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&revive, 1));
}

// Its text: a KO revives with y% of max HP, untouchable for x s
LONEMS_SKILL_EVENT(SkillId::kFlameWizard3PhoenixRun1023, SkillEvent::kHit) {
  if (!event.hit.lethal || event.hit.prevented || level <= 0 ||
      user.temporary_stats().GetReason(CharacterTemporaryStat::kReviveOnce) !=
          skill.skill_id()) {
    return;
  }
  event.hit.prevented = true;
  const wz::SkillLevelData data = skill.GetLevelData(level);
  user.ResetTemporaryStat(skill.skill_id());
  const auto hp = static_cast<int32_t>(std::max<int64_t>(
      int64_t{user.basic_stat().mhp} * data.y() / util::kPercent, 1));
  user.IncHp(hp - user.character_data().character_stat().hp);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry guard =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNotDamaged,
                             kNotDamagedActive, skill, level, now);
  guard.duration_ms = data.x() * util::kMillisPerSecond32;
  guard.expire = now + std::chrono::milliseconds(guard.duration_ms);
  std::ignore = user.SetSkillValue(skill.skill_id(), kPhoenixRunTeleportValue,
                                   kPhoenixRunTeleportOpen);
  user.SetTemporaryStat(std::span(&guard, 1));
  util::LogInfo("[Skill] {} Phoenix Run saved a lethal hit of {}",
                user.character_id(), event.hit.damage);
}

// OnTemporaryStatChanged_FlameWizard 0x1412FD0 casts it on the revive's LP 45
LONEMS_SKILL_USE_GATE(SkillId::kFlameWizard3PhoenixRun1029) {
  const int32_t phoenix = SkillIdValue(SkillId::kFlameWizard3PhoenixRun1023);
  if (user.temporary_stats().GetReason(CharacterTemporaryStat::kNotDamaged) !=
          phoenix ||
      user.skill_values().Get(phoenix, kPhoenixRunTeleportValue) !=
          kPhoenixRunTeleportOpen) {
    return std::string_view("no Phoenix Run revive to jump from");
  }
  return std::nullopt;
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizard3PhoenixRun1029) {
  user.ClearSkillValues(SkillIdValue(SkillId::kFlameWizard3PhoenixRun1023));
}

}  // namespace lonems::game::skill
