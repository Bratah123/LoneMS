#include <chrono>
#include <cstddef>
#include <cstdint>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/demon_constants.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/demon/demon.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using combat::AttackGate;
using combat::AttackGateResult;

// DoActiveAddAttackAfterSkill 0x1557A76: type 1 melees with no cost check
constexpr int32_t kAddAttackTypeMeleeNoConsume = 1;
// The SkillValues of 31000004: the lash hit allowed next, and until when
constexpr size_t kLashNextValue = 0;
constexpr size_t kLashDeadlineValue = 1;
constexpr int32_t kDemonLash = SkillIdValue(SkillId::kDSlayerDemonLash);

[[nodiscard]] int64_t SteadyMillis(
    const std::chrono::steady_clock::time_point now) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             now.time_since_epoch())
      .count();
}

// CAddAttackAfterSkill::SetAddSkill 0x4A7470 after the accepted lash hit
void OpenLashFollowUp(user::User& user, const int32_t skill_id) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry == nullptr ||
      entry->add_attack_type() != kAddAttackTypeMeleeNoConsume ||
      entry->add_attack_skill() <= 0 ||
      !IsDemonLashSkill(entry->add_attack_skill())) {
    user.ClearSkillValues(kDemonLash);
    return;
  }
  std::ignore =
      user.SetSkillValue(kDemonLash, kLashNextValue, entry->add_attack_skill());
  std::ignore = user.SetSkillValue(
      kDemonLash, kLashDeadlineValue,
      util::NowSteadyMillis() + constants::kDemonLashFollowUpWindow.count());
}

[[nodiscard]] AttackGate TakeLashFollowUp(
    user::User& user, const int32_t skill_id,
    const std::chrono::steady_clock::time_point now) {
  const int64_t allowed = user.skill_values().Get(kDemonLash, kLashNextValue);
  const int64_t deadline =
      user.skill_values().Get(kDemonLash, kLashDeadlineValue);
  user.ClearSkillValues(kDemonLash);
  if (allowed != skill_id) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "Demon Lash hit not after the one before"};
  }
  if (SteadyMillis(now) > deadline) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "Demon Lash hit after its window"};
  }
  return AttackGate{.result = AttackGateResult::kAllowFree, .reason = {}};
}

}  // namespace

// DoActiveSkill_WeaponBooster 0x1552084 for one-handed axes and blunts
LONEMS_SKILL_HANDLER(SkillId::kDSlayerBattlePact) {
  ApplyWeaponBooster(user, skill, level);
}

LONEMS_ATTACK_HANDLER(SkillId::kDSlayerDemonLash) {
  OpenLashFollowUp(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kUnknownDSlayerSkill1006) {
  return TakeLashFollowUp(user, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kUnknownDSlayerSkill1006) {
  OpenLashFollowUp(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kUnknownDSlayerSkill1007) {
  return TakeLashFollowUp(user, request.skill_id, now);
}

LONEMS_ATTACK_HANDLER(SkillId::kUnknownDSlayerSkill1007) {
  OpenLashFollowUp(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kUnknownDSlayerSkill1008) {
  return TakeLashFollowUp(user, request.skill_id, now);
}

}  // namespace lonems::game::skill
