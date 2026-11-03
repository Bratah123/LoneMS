#include <algorithm>
#include <array>
#include <cstdint>

#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/calc_damage/damage_branch.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

using skill::SkillId;
using stat::CharacterTemporaryStat;

namespace {

// get_jaguar_damage_dumy_skill, called by get_summoned_attack_damage 0xCDE9D0
SkillId GetJaguarDamageDummySkill(const SkillId id) {
  switch (id) {
    case SkillId::kWildHunter3SonicRoar1015:
      return SkillId::kWildHunter3SonicRoar16;
    case SkillId::kWildHunterSwipe1016:
      return SkillId::kWildHunterSwipe37;
    case SkillId::kWildHunter2DashNSlash1115:
    case SkillId::kWildHunter2DashNSlash1215:
      return SkillId::kWildHunter2DashNSlash16;
    case SkillId::kWildHunter4JaguarSoul:
      return SkillId::kWildHunter4ShockingCry;
    case SkillId::kWildHunter4JaguarRampage1255:
      return SkillId::kWildHunter4JaguarRampage56;
    case SkillId::kWildHunterSummonJaguar1007:
    case SkillId::kWildHunterSummonJaguar1008:
    case SkillId::kWildHunterSummonJaguar1009:
    case SkillId::kWildHunterSummonJaguar1010:
    case SkillId::kWildHunterSummonJaguar1011:
    case SkillId::kWildHunterSummonJaguar1012:
    case SkillId::kWildHunterSummonJaguar1013:
    case SkillId::kWildHunterSummonJaguar1014:
    case SkillId::kWildHunterSummonJaguar1015:
      return SkillId::kWildHunterSummonJaguar35;
    default:
      return id;
  }
}

}  // namespace

LONEMS_DAMAGE_BRANCH_SKILL(DamageBranchStep::kPSkillDamage, 0xD32279,
                           SkillId::kMechanic4GiantRobotSg88) {
  context.skill_damage = context.skill.data.y();
}

// is_jaguar_damage_dumy_skill 0xC6F520: damage is their dummy skill's
LONEMS_DAMAGE_BRANCH_SKILL(
    DamageBranchStep::kPSkillDamageChain, 0xD324FF,
    SkillId::kWildHunterSummonJaguar1007, SkillId::kWildHunterSummonJaguar1008,
    SkillId::kWildHunterSummonJaguar1009, SkillId::kWildHunterSummonJaguar1010,
    SkillId::kWildHunterSummonJaguar1011, SkillId::kWildHunterSummonJaguar1012,
    SkillId::kWildHunterSummonJaguar1013, SkillId::kWildHunterSummonJaguar1014,
    SkillId::kWildHunterSummonJaguar1015, SkillId::kWildHunterSwipe1016,
    SkillId::kWildHunterWildLure, SkillId::kWildHunter2DashNSlash1115,
    SkillId::kWildHunter2DashNSlash1215, SkillId::kWildHunter3SonicRoar1015,
    SkillId::kWildHunter4JaguarSoul, SkillId::kWildHunter4JaguarRampage1255) {
  const auto used = static_cast<SkillId>(context.skill.skill_id);
  const SkillId dummy = GetJaguarDamageDummySkill(used);
  if (dummy == used) {
    context.skill_damage = 0;
    return;
  }
  const wz::SkillEntry* entry =
      wz::SkillInfo::Get().GetSkill(skill::SkillIdValue(dummy));
  if (entry == nullptr) {
    constexpr int32_t kMissingDummyDamage = 100;
    context.skill_damage = kMissingDummyDamage;
    return;
  }
  const int32_t level = std::min(entry->max_level(), context.user.level);
  context.skill_damage = DamageBranchContext::LevelData(entry, level).damage();
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPCap, 0xD34140) {
  if (!job::IsDSlayerJob(context.user.job)) {
    return;
  }
  const LearnedSkill blue_blood = context.Skill(SkillId::kDSlayer4BlueBlood);
  if (blue_blood.learned()) {
    context.cap = static_cast<double>(DamageBranchContext::DamageOver(
                      blue_blood.entry, blue_blood.data())) +
                  context.cap;
  }
}

LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPShadowPartner, 0xD3430B) {
  if (context.TemporaryReason(CharacterTemporaryStat::kShadowPartner) ==
      skill::SkillIdValue(SkillId::kResHybrid3ManifestProjector)) {
    context.shadow_partner_rate =
        DamageBranchContext::LevelData(context.shadow_partner_entry,
                                       context.shadow_partner_level)
            .y();
  }
}

// is_jaguar_melee_attack_skill 0xC6E810: Rawr, Dash N Slash, Swipe, Sonic Roar
constexpr std::array<int32_t, 4> kJaguarBoostSkills = {
    33101002, skill::SkillIdValue(SkillId::kWildHunter2DashNSlash1215),
    33111006, 33121002};

// Jaguar Boost 33110000, String.wz only, on the Jaguar attacks
LONEMS_DAMAGE_BRANCH_ANY(DamageBranchStep::kPBeforeInstantDeath, 0xD3309F) {
  constexpr int32_t kJaguarBoostSkillId = 33110000;
  if (!std::ranges::contains(kJaguarBoostSkills, context.skill.skill_id)) {
    return;
  }
  const LearnedSkill boost = LearnedId(context.user, kJaguarBoostSkillId);
  if (boost.level > 0 && boost.entry != nullptr) {
    context.damage = static_cast<double>(util::AddWrapped(
                         LearnedData(boost).damage(), kPercentRate)) *
                     context.damage / kPercent;
  }
}

}  // namespace lonems::game::combat
