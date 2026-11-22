#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/attack_handler.h"
#include "game/constants/job/luminous_constants.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/heroes/luminous/luminous.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/time.h"

namespace lonems::game::skill {

LONEMS_SKILL_HANDLER(SkillId::kLuminous3ShadowShell) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry shell =
      MakeSkillTemporaryStat(stat::CharacterTemporaryStat::kAntiMagicShell,
                             constants::kShadowShellBlocks, skill, level, now);
  HoldUntilToggledOff(shell, now);
  user.buffs().SetTemporaryStat(std::span(&shell, 1));
}

LONEMS_SKILL_COOLTIME(SkillId::kLuminous3ShadowShell) { return 0; }

// DoActiveSkill_StatChange 0x1547090 refuses while AntiMagicShell n is positive
LONEMS_SKILL_USE_GATE(SkillId::kLuminous3ShadowShell) {
  if (user.buffs().temporary_stats().GetValue(
          stat::CharacterTemporaryStat::kAntiMagicShell) > 0) {
    return "Shadow Shell is already active";
  }
  return std::nullopt;
}

LONEMS_SKILL_EVENT(SkillId::kLuminous3ShadowShell,
                   SkillEvent::kDiseaseIncoming) {
  const stat::TemporaryStatEntry* held = user.buffs().temporary_stats().Get(
      stat::CharacterTemporaryStat::kAntiMagicShell);
  if (held == nullptr || held->reason != skill.skill_id() || held->value <= 0) {
    return;
  }
  event.disease_incoming.prevented = true;
  stat::TemporaryStatEntry shell = *held;
  --shell.value;
  if (shell.value > 0) {
    user.buffs().SetTemporaryStat(std::span(&shell, 1));
    return;
  }
  user.buffs().ResetTemporaryStat(skill.skill_id());
  user.skills().SetSkillCooltime(skill.skill_id(),
                                 skill.GetLevelData(level).cooltime(),
                                 std::chrono::steady_clock::now());
}

LONEMS_SKILL_BUFF(SkillId::kLuminous3DuskGuard,
                  {stat::CharacterTemporaryStat::kIndiePDD,
                   wz::SkillField::kIndiePdd},
                  {stat::CharacterTemporaryStat::kIndieMDD,
                   wz::SkillField::kIndieMdd})

LONEMS_SKILL_BUFF(SkillId::kLuminous3PhoticMeditation,
                  {stat::CharacterTemporaryStat::kEMAD, wz::SkillField::kEmad})

// TryDoingMagicAttack 0x15035C6 sends its CP 229 heal after this attack
LONEMS_ATTACK_HANDLER(SkillId::kLuminous3RayOfRedemption) {
  GrantAttackPermit(user, request.skill_id, std::chrono::steady_clock::now());
}

LONEMS_SKILL_USE_GATE(SkillId::kLuminous3RayOfRedemption) {
  const int64_t granted =
      user.skills().skill_values().Get(skill.skill_id(), kAttackPermitValue);
  const int64_t elapsed = util::NowSteadyMillis() - granted;
  if (granted <= 0 || elapsed < 0 ||
      elapsed > constants::kRayOfRedemptionHealWindow.count()) {
    return std::string_view("no Ray of Redemption attack just before");
  }
  return std::nullopt;
}

LONEMS_SKILL_HANDLER(SkillId::kLuminous3RayOfRedemption) {
  user.skills().ClearSkillValues(skill.skill_id());
  user.skills().ApplyPartyHeal(
      skill, level, request.affected_member_bits.value_or(kNoPartyMemberBits),
      skill.GetLevelData(level).hp());
}

LONEMS_SKILL_COOLTIME(SkillId::kLuminous3DeathScythe) {
  return LuminousAttackCooltime(user, skill, level);
}

}  // namespace lonems::game::skill
