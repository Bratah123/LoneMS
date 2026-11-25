#include "game/skill/cygnus/flame_wizard/flame_wizard.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// UpdateAttackCollision 0x8A37D0 hits one mob at most twice per atom
constexpr int32_t kFlameOrbHitsPerMob = 2;
// The orb's mobs may stand this far past the cast's range from the owner
constexpr int32_t kFlameOrbHitSlack = 250;
// The launch angle by CP 617 direction: left, right, up, down
constexpr std::array<int32_t, 4> kFlameOrbAngle = {0, 180, 270, 90};
// 0x8A5424 launch speed: a side orb leaves up or down, so it stays slow
constexpr int32_t kFlameOrbSideFirstImpact = 5;
// SetDirection 0x8A2F90 pull to the arrive point, outweighing the launch
constexpr int32_t kFlameOrbSideSecondImpact = 21;
// An up or down orb leaves sideways and bends in over a wider arc
constexpr int32_t kFlameOrbVerticalFirstImpact = 11;
constexpr int32_t kFlameOrbVerticalSecondImpact = 13;
// 0x8AE9F3: ptStart offsets the owner's body center, so 0 starts on the body
constexpr int32_t kFlameOrbStartOffset = 0;
// An up or down orb flies two thirds of the cast's range
constexpr int32_t kFlameOrbVerticalDistanceNumerator = 2;
constexpr int32_t kFlameOrbVerticalDistanceDenominator = 3;
// CP 617 directions 2 and 3
constexpr uint16_t kFlameOrbFirstVertical = 2;
// The 12000022 SkillValues slot: the create time of the orb that sent LP 707
constexpr size_t kElementFlameOrbValue = 0;

void PlanFlameOrb(user::User& user, const wz::SkillEntry& skill,
                  const int32_t level, SkillEventData& event) {
  SkillEventData::FlameOrbRequest& orb = event.flame_orb_request;
  const FlameOrbTier* tier = FindFlameOrbTier(skill.skill_id());
  if (level <= 0 || orb.accepted || orb.plan == nullptr || tier == nullptr ||
      SkillIdValue(tier->cast) != skill.skill_id() ||
      GetFlameOrbSkill(user) != skill.skill_id() ||
      orb.direction >= kFlameOrbAngle.size()) {
    return;
  }
  const wz::SkillEntry* atom_skill =
      wz::SkillInfo::Get().GetSkill(SkillIdValue(tier->atom));
  if (atom_skill == nullptr) {
    return;
  }
  const wz::SkillLevelData cast = skill.GetLevelData(level);
  const wz::SkillLevelData atom = atom_skill->GetLevelData(level);
  const bool vertical = orb.direction >= kFlameOrbFirstVertical;
  combat::NonTargetForceAtomPlan& plan = *orb.plan;
  plan.skill_id = atom_skill->skill_id();
  plan.atom = combat::ForceAtomInfo{
      .key = 0,
      .inc = tier->art,
      .first_impact =
          vertical ? kFlameOrbVerticalFirstImpact : kFlameOrbSideFirstImpact,
      .second_impact =
          vertical ? kFlameOrbVerticalSecondImpact : kFlameOrbSideSecondImpact,
      .angle = kFlameOrbAngle[orb.direction],
      .start_delay = 0,
      .start_x = kFlameOrbStartOffset,
      .start_y = kFlameOrbStartOffset,
      .create_time = 0,
      .max_hit_count = atom.orb_count()};
  plan.arrive_distance = vertical ? cast.range() *
                                        kFlameOrbVerticalDistanceNumerator /
                                        kFlameOrbVerticalDistanceDenominator
                                  : cast.range();
  plan.max_mobs = atom.mob_count();
  plan.max_hits_per_mob = kFlameOrbHitsPerMob;
  plan.reach = cast.range() + kFlameOrbHitSlack;
  plan.max_live = static_cast<size_t>(std::max(cast.z(), 1));
  orb.accepted = plan.atom.max_hit_count > 0 && plan.max_mobs > 0;
}

// The elementals' buff has no client reader: IndieMAD x for the summon
void ApplyElementFlame(user::User& user, const wz::SkillEntry& skill,
                       const int32_t level) {
  if (user.summoned().FindSummoned(skill.skill_id()) == nullptr) {
    return;
  }
  static constexpr std::array<SkillStat, 1> kRows = {{
      {stat::CharacterTemporaryStat::kIndieMAD, wz::SkillField::kX},
  }};
  SetSkillStats(user, skill, level, kRows);
}

// The atom ids come only as CP 575 hits of an orb CP 617 paid for
[[nodiscard]] combat::AttackGate GateFlameOrbAtom(
    const combat::AttackRequest& request) {
  if (!request.non_target_force_atom) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "an orb atom outside CP 575"};
  }
  return {.result = combat::AttackGateResult::kAllow, .reason = {}};
}

[[nodiscard]] std::optional<std::string_view> CheckElementFlame(
    const user::User& user, const wz::SkillEntry& skill) {
  if (GetElementFlameSkill(user) != skill.skill_id()) {
    return std::string_view("not the highest learned elemental");
  }
  return std::nullopt;
}

void EndElementFlame(user::User& user, const wz::SkillEntry& skill) {
  if (user.summoned().FindSummoned(skill.skill_id()) == nullptr) {
    user.buffs().ResetTemporaryStat(skill.skill_id());
  }
}

// CWvsContext::OnFlameWizardFlameWalkEffect 0x1663B30 draws it for others
void SendFlameWalkEffect(const user::User& user) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  field->user_pool().Broadcast(
      net::packets::user_remote::FlameWizardFlameWalkEffect(
          user.character_id()),
      &user);
}

}  // namespace

const FlameOrbTier* FindFlameOrbTier(const int32_t skill_id) {
  for (const FlameOrbTier& tier : kFlameOrbTiers) {
    if (SkillIdValue(tier.cast) == skill_id ||
        SkillIdValue(tier.atom) == skill_id) {
      return &tier;
    }
  }
  return nullptr;
}

int32_t GetFlameOrbSkill(const user::User& user) {
  for (const FlameOrbTier& tier : std::views::reverse(kFlameOrbTiers)) {
    if (user.skills().GetLearnedSkill(SkillIdValue(tier.cast)).learned()) {
      return SkillIdValue(tier.cast);
    }
  }
  return 0;
}

int32_t GetElementFlameSkill(const user::User& user) {
  for (const SkillId skill : std::views::reverse(kElementFlameSkills)) {
    if (user.skills().GetLearnedSkill(SkillIdValue(skill)).learned()) {
      return SkillIdValue(skill);
    }
  }
  return 0;
}

const summoned::Summoned* FindFlameSpirit(const user::User& user) {
  for (const SkillId spirit : kFlameSpiritSkills) {
    if (const summoned::Summoned* summoned =
            user.summoned().FindSummoned(SkillIdValue(spirit))) {
      return summoned;
    }
  }
  return nullptr;
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizardOrbitalFlame1020,
                   SkillEvent::kFlameOrbRequest) {
  PlanFlameOrb(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizard2GreaterOrbitalFlame,
                   SkillEvent::kFlameOrbRequest) {
  PlanFlameOrb(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizard3GrandOrbitalFlame,
                   SkillEvent::kFlameOrbRequest) {
  PlanFlameOrb(user, skill, level, event);
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizard4FinalOrbitalFlame6,
                   SkillEvent::kFlameOrbRequest) {
  PlanFlameOrb(user, skill, level, event);
}

// OnFlameWizardElementFlameSummon 0x149E180 casts the elemental when absent
LONEMS_SKILL_EVENT(SkillId::kFlameWizardFlameElemental,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& resolved = event.attack_resolved;
  if (resolved.request == nullptr || !resolved.request->non_target_force_atom ||
      resolved.result == nullptr || resolved.result->target_count == 0) {
    return;
  }
  const int32_t elemental = GetElementFlameSkill(user);
  const uint32_t create_time = resolved.request->force_atom_create_time;
  if (elemental == 0 || user.summoned().FindSummoned(elemental) != nullptr ||
      user.skills().skill_values().Get(skill.skill_id(),
                                       kElementFlameOrbValue) == create_time) {
    return;
  }
  std::ignore = user.skills().SetSkillValue(skill.skill_id(),
                                            kElementFlameOrbValue, create_time);
  user.socket().SendPacket(net::packets::user::FlameWizardElementFlameSummon());
}

LONEMS_ATTACK_GATE(SkillId::kFlameWizardOrbitalFlame26) {
  return GateFlameOrbAtom(request);
}

LONEMS_ATTACK_GATE(SkillId::kUnknownFlameWizard2Skill28) {
  return GateFlameOrbAtom(request);
}

LONEMS_ATTACK_GATE(SkillId::kUnknownFlameWizard3Skill28) {
  return GateFlameOrbAtom(request);
}

LONEMS_ATTACK_GATE(SkillId::kFlameWizard4FinalOrbitalFlame10) {
  return GateFlameOrbAtom(request);
}

LONEMS_SKILL_USE_GATE(SkillId::kFlameWizardFlameElemental) {
  return CheckElementFlame(user, skill);
}

LONEMS_SKILL_USE_GATE(SkillId::kFlameWizard2GreaterFlameElemental) {
  return CheckElementFlame(user, skill);
}

LONEMS_SKILL_USE_GATE(SkillId::kFlameWizard3GrandFlameElemental) {
  return CheckElementFlame(user, skill);
}

LONEMS_SKILL_USE_GATE(SkillId::kFlameWizard4FinalFlameElemental) {
  return CheckElementFlame(user, skill);
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizardFlameElemental) {
  ApplyElementFlame(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizard2GreaterFlameElemental) {
  ApplyElementFlame(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizard3GrandFlameElemental) {
  ApplyElementFlame(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizard4FinalFlameElemental) {
  ApplyElementFlame(user, skill, level);
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizardFlameElemental,
                   SkillEvent::kSummonedRemoved) {
  EndElementFlame(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizard2GreaterFlameElemental,
                   SkillEvent::kSummonedRemoved) {
  EndElementFlame(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizard3GrandFlameElemental,
                   SkillEvent::kSummonedRemoved) {
  EndElementFlame(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kFlameWizard4FinalFlameElemental,
                   SkillEvent::kSummonedRemoved) {
  EndElementFlame(user, skill);
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizardFirewalk1027) {
  SendFlameWalkEffect(user);
}

LONEMS_SKILL_HANDLER(SkillId::kFlameWizardFirewalk1028) {
  SendFlameWalkEffect(user);
}

}  // namespace lonems::game::skill
