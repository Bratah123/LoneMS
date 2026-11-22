#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/constants/job/mechanic_constants.h"
#include "game/field/field.h"
#include "game/skill/resistance/mechanic/mechanic.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

constexpr int32_t kRocketBoosterSkill =
    SkillIdValue(SkillId::kMechanicRocketBooster);
// The SkillValues slot that holds the landing deadline in steady ms
constexpr size_t kRocketBoosterLandingValue = 0;
// DoActiveSkill_BoundJump 0x1548520: field +860 & 2 refuses every bound jump
constexpr uint32_t kBoundJumpFieldLimit = 0x2;
// DoActiveSkill_BoundJump 0x1548520: field +860 & 0x800000 refuses 35001006
constexpr uint32_t kRocketBoosterFieldLimit = 0x800000;

[[nodiscard]] bool HasRocketBoosterLanding(const user::User& user) {
  return util::NowSteadyMillis() <
         user.skills().skill_values().Get(kRocketBoosterSkill,
                                          kRocketBoosterLandingValue);
}

[[nodiscard]] std::optional<std::string_view> CheckRocketBoosterField(
    const user::User& user) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return std::string_view("no field");
  }
  const auto limit =
      static_cast<uint32_t>(field->field_template().field_limit());
  if ((limit & (kBoundJumpFieldLimit | kRocketBoosterFieldLimit)) != 0) {
    return std::string_view("the field forbids Rocket Booster");
  }
  return std::nullopt;
}

}  // namespace

bool IsRocketBoosterReady(const user::User& user, const int32_t skill_id) {
  return skill_id == kRocketBoosterSkill && !HasRocketBoosterLanding(user);
}

// DoActiveSkill_CombatStep moves on its own and sends only the cost
LONEMS_SKILL_HANDLER(SkillId::kCitizenMechanicDash) {}

LONEMS_SKILL_USE_GATE(kHumanoidMechMode) { return CheckMechanicModeCast(user); }

// The cast is not exclusive: the generic refusal's LP 44 changes nothing
LONEMS_SKILL_HANDLER(kHumanoidMechMode) { SetMechanicMode(user, skill, level); }

// HandleCtrlKeyDown 0x1505EF0 shoots it with no CheckConsumeForActiveSkill
LONEMS_ATTACK_GATE(kHumanoidMechMode) {
  if (!IsRidingMechanic(user)) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "a mech attack while not riding the mech"};
  }
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

LONEMS_SKILL_USE_GATE(SkillId::kMechanicRocketBooster) {
  return CheckRocketBoosterField(user);
}

// TryDoingRocketBoosterEnd 0x15492C0 sends the landing CP 105 after it
LONEMS_SKILL_HANDLER(SkillId::kMechanicRocketBooster) {
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kRocketBoosterLandingValue,
      util::NowSteadyMillis() + constants::kRocketBoosterLandingWindow.count());
}

// TryDoingRocketBooster 0x15491E0 flies even with its CP 229 dropped
LONEMS_ATTACK_GATE(SkillId::kMechanicRocketBooster) {
  if (HasRocketBoosterLanding(user)) {
    return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
  }
  if (const auto refused = CheckRocketBoosterField(user)) {
    return {.result = combat::AttackGateResult::kRefuse, .reason = *refused};
  }
  return {.result = combat::AttackGateResult::kAllow, .reason = {}};
}

LONEMS_ATTACK_HANDLER(SkillId::kMechanicRocketBooster) {
  user.skills().ClearSkillValues(kRocketBoosterSkill);
}

LONEMS_SKILL_EVENT(SkillId::kMechanicRocketBooster, SkillEvent::kDeath) {
  user.skills().ClearSkillValues(skill.skill_id());
}

}  // namespace lonems::game::skill
