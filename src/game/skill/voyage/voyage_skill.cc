#include "game/skill/voyage/voyage_skill.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/combat.h"
#include "game/combat/damage_replay.h"
#include "game/constants/instance/commerce_constants.h"
#include "game/field/field.h"
#include "game/field/voyage/voyage.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/commerce_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

std::optional<std::string_view> RefuseVoyageSkill(
    const std::optional<field::VoyageSkillContext>& voyage,
    const int32_t skill_id) {
  if (!voyage) {
    return "not in a voyage";
  }
  const wz::CommerceActionBar* bar =
      wz::CommerceInfo::Get().FindActionBar(voyage->action_bar);
  if (bar == nullptr || !bar->HasSkill(skill_id)) {
    return "not on the voyage action bar";
  }
  return std::nullopt;
}

combat::AttackGate VoyageAttackGate(const user::User& user,
                                    const int32_t skill_id) {
  if (const std::optional<std::string_view> refusal =
          RefuseVoyageSkill(field::GetVoyageSkillContext(user), skill_id)) {
    return {.result = combat::AttackGateResult::kRefuse, .reason = *refusal};
  }
  return {};
}

int32_t VoyageCooltime(const user::User& user, const wz::SkillEntry& skill,
                       const int32_t level) {
  const std::optional<field::VoyageSkillContext> voyage =
      field::GetVoyageSkillContext(user);
  const int32_t seconds =
      skill.GetLevelData(voyage ? voyage->skill_level : level).cooltime();
  return voyage ? std::max(seconds - voyage->cooltime_down, 0) : seconds;
}

void SetVoyageDamageInput(const user::User& user, const SkillId skill_id,
                          combat::AttackReplayInput& input) {
  if (input.request == nullptr ||
      input.request->skill_id != SkillIdValue(skill_id)) {
    return;
  }
  const std::optional<field::VoyageSkillContext> voyage =
      field::GetVoyageSkillContext(user);
  const wz::SkillEntry* skill =
      wz::SkillInfo::Get().GetSkill(SkillIdValue(skill_id));
  if (!voyage || skill == nullptr) {
    return;
  }
  input.voyage = combat::VoyageSkillDamageInput{
      .skill_id = SkillIdValue(skill_id),
      .field_type = voyage->field_type,
      .vessel_pad = voyage->vessel_pad,
      .power_up = voyage->power_up,
      .skill_damage = skill->GetLevelData(voyage->skill_level).damage(),
      .character_level = user.character_data().character_stat().level};
}

}  // namespace

int32_t GetVoyageTargetUp(const user::User& user, const int32_t skill_id) {
  if (skill_id != SkillIdValue(SkillId::kCommon2FireCannon)) {
    return 0;
  }
  const std::optional<field::VoyageSkillContext> voyage =
      field::GetVoyageSkillContext(user);
  return voyage ? voyage->target_up : 0;
}

LONEMS_ATTACK_GATE(SkillId::kCommon2FireCannon) {
  return VoyageAttackGate(user, request.skill_id);
}

LONEMS_ATTACK_GATE(SkillId::kCommon2MagicArrowShower) {
  return VoyageAttackGate(user, request.skill_id);
}

LONEMS_SKILL_USE_GATE(SkillId::kCommon2EmboldeningHornFlute) {
  return RefuseVoyageSkill(field::GetVoyageSkillContext(user),
                           skill.skill_id());
}

LONEMS_SKILL_COOLTIME(SkillId::kCommon2FireCannon) {
  return VoyageCooltime(user, skill, level);
}

LONEMS_SKILL_COOLTIME(SkillId::kCommon2EmboldeningHornFlute) {
  return VoyageCooltime(user, skill, level);
}

LONEMS_SKILL_COOLTIME(SkillId::kCommon2MagicArrowShower) {
  return VoyageCooltime(user, skill, level);
}

LONEMS_REPLAY_VARIANTS(SkillId::kCommon2FireCannon) {
  SetVoyageDamageInput(user, SkillId::kCommon2FireCannon, input);
}

LONEMS_REPLAY_VARIANTS(SkillId::kCommon2MagicArrowShower) {
  SetVoyageDamageInput(user, SkillId::kCommon2MagicArrowShower, input);
}

// UserSkills::ApplyPartySkill copies both stats to the members in range
LONEMS_SKILL_HANDLER(SkillId::kCommon2EmboldeningHornFlute) {
  const std::optional<field::VoyageSkillContext> voyage =
      field::GetVoyageSkillContext(user);
  const int32_t horn_level = voyage ? voyage->skill_level : level;
  const wz::SkillLevelData data = skill.GetLevelData(horn_level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEPAD, data.epad(), skill,
                             horn_level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEMAD, data.emad(), skill,
                             horn_level, now),
  };
  user.buffs().SetTemporaryStat(entries);
}

}  // namespace lonems::game::skill
