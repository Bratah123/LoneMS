#include "game/skill/skill_level.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "db/linked_skill_rows.h"
#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/constants/item/soul_weapon_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_growth.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/rune_stone/rune_stone.h"
#include "game/skill/item_skill/item_skill.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level_redirect.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/real_equip.h"
#include "game/stat/temporary_stat.h"
#include "util/find.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using character::CharacterData;
using character::SkillLevelValue;
using character::SkillRecord;
using job::Job;
using job::JobId;
using stat::CharacterTemporaryStat;

// A redirect target is never a redirect source, so the passes always finish
constexpr int32_t kMaxSkillLevelPasses = 3;

struct SkillRange {
  SkillId first;
  SkillId last;
};

[[nodiscard]] bool InRange(const int32_t skill_id, const SkillRange range) {
  return skill_id >= SkillIdValue(range.first) &&
         skill_id <= SkillIdValue(range.last);
}

[[nodiscard]] bool IsAnySkill(const int32_t skill_id,
                              const std::span<const SkillId> skills) {
  return std::ranges::contains(skills, static_cast<SkillId>(skill_id));
}

[[nodiscard]] bool IsAnyJob(const int32_t job,
                            const std::span<const Job> jobs) {
  return std::ranges::contains(jobs, job, JobId);
}

[[nodiscard]] bool IsBranchOrJunior(const int32_t job, const Job branch,
                                    const Job junior) {
  return job::IsJobBranch(job, branch) || job == JobId(junior);
}

// GetSkillLevel 0xCDA730 returns 1 for these get_novice_skill_from_race ids
constexpr auto kAlwaysOneNoviceSkills = std::to_array<SkillId>({
    SkillId::kNoviceBambooRain,
    SkillId::kNoviceInvincibility,
    SkillId::kNovicePowerExplosion,
    SkillId::kNoviceRageOfPharaoh,
    SkillId::kNoviceVisitorMeleeAttack,
    SkillId::kNoviceVisitorRangeAttack,
    SkillId::kUnknownNoviceSkill1092,
    SkillId::kUnknownNoviceSkill1094,
    SkillId::kUnknownNoviceSkill1095,
    SkillId::kUnknownCommonSkill1209,
});

// is_linked_skill_icon 0xC6EF70
constexpr auto kLinkedSkillIcons = std::to_array<SkillId>({
    SkillId::kNoviceLinkManager,
    SkillId::kNoblesseLinkManager,
    SkillId::kLegendLinkManager,
    SkillId::kEvanJrLinkManager,
    SkillId::kMercedesJrLinkManager,
    SkillId::kPhantomJrLinkManager,
    SkillId::kLuminousJrLinkManager,
    SkillId::kHiddenJrLinkManager,
    SkillId::kCitizenLinkManager,
    SkillId::kDSlayerJrLinkManager,
    SkillId::kResHybridJrLinkManager,
    SkillId::kHayatoJrLinkManager,
    SkillId::kKannaJrLinkManager,
    SkillId::kMichael0LinkManager,
    SkillId::kKaiserJrLinkManager,
    SkillId::kABursterJrLinkManager,
    SkillId::kZeroJrLinkManager,
    SkillId::kBeastTamerJrLinkManager,
});

// is_event_skill 0xC6B4A0
constexpr auto kEventSkills = std::to_array<SkillId>({
    SkillId::kCommonVirtueBlessing1034,
    SkillId::kCommonVirtueBlessing1035,
    SkillId::kCommonVirtueBlessing1036,
});

// is_commerci_vessel_skill 0xC6F570: the skills that read the vessel level
constexpr SkillRange kVoyageActionBarSkills{
    .first = SkillId::kCommon2FireCannon,
    .last = SkillId::kCommon2MagicArrowShower};

// What the chosen soul skill gains in mSkillRecordEx
constexpr int32_t kSoulSkillLevelBonus = 1;
// EQUIPITEM +1196, the skill levels an epic item (IsEpicItem 0x985EF0) gives
constexpr std::string_view kEpicSkillPath = "epic/Skill";
constexpr std::string_view kEpicSkillIdKey = "id";
constexpr std::string_view kEpicSkillLevelKey = "level";

// GetSkillLevel gives an Evan this skill at level 1
constexpr SkillId kEvanAlwaysOneSkill = SkillId::kEvanJrDragonFlight;
// is_nothave_common_doublejump_skill 0xC6D910
constexpr SkillId kAlwaysOneCommonSkill = SkillId::kCommonFlashJump;

// is_actionbar_skill 0x781B70 and is_actionbar_activate_skill 0x781B30
constexpr auto kActionBarSkills = std::to_array<SkillId>({
    SkillId::kUnknownCommonSkill1275,  SkillId::kUnknownCommonSkill1276,
    SkillId::kCommonTeleport,          SkillId::kCommonInvincibility,
    SkillId::kCommonDangerDodge,       SkillId::kCommonFlashJump,
    SkillId::kUnknownCommonSkill1387,  SkillId::kUnknownCommonSkill1389,
    SkillId::kUnknownCommonSkill1390,  SkillId::kUnknownCommonSkill1391,
    SkillId::kUnknownCommonSkill1392,  SkillId::kCommonHeavyStander,
    SkillId::kUnknownCommonSkill1416,  SkillId::kUnknownCommonSkill1417,
    SkillId::kUnknownCommonSkill1418,  SkillId::kUnknownCommonSkill1425,
    SkillId::kUnknownCommonSkill1426,  SkillId::kCommonMurgothRoar,
    SkillId::kCommon2FireCannon,       SkillId::kCommon2EmboldeningHornFlute,
    SkillId::kCommon2MagicArrowShower,
});

// is_ssfshooting_skill 0x6ACF70 and the other ids GetSkillLevel gives 1
constexpr auto kShootingSkills = std::to_array<SkillRange>({
    {.first = SkillId::kCommonAlliedAirship,
     .last = SkillId::kCommonAirshipLv5},
    {.first = SkillId::kCommonCygnusAirship1617,
     .last = SkillId::kCommonLotusAirship1628},
    {.first = SkillId::kUnknownCommonSkill1629,
     .last = SkillId::kUnknownCommonSkill1629},
    {.first = SkillId::kUnknownCommonSkill1408,
     .last = SkillId::kUnknownCommonSkill1408},
});

// is_wildhunter_summon_jaguar 0x583730, all read the first one's level
constexpr SkillRange kJaguarSkillRange{
    .first = SkillId::kWildHunterSummonJaguar1007,
    .last = SkillId::kWildHunterSummonJaguar1015};

// GetEuipmentSkillLevel 0xC77670 reads Ex2 only for these
constexpr auto kEquipmentLevelSkills = std::to_array<SkillRange>({
    {.first = SkillId::kCommonCrisisHRing,
     .last = SkillId::kCommonTowerBoostRing},
    {.first = SkillId::kCommonRingOfRestraint,
     .last = SkillId::kCommonRiskTakerRing},
});

// GetPassiveSkillLevelUpBonus 0xC77710 gives these no bonus
constexpr SkillRange kLuminousNoBonusSkills{
    .first = SkillId::kLuminousJrSunfire, .last = SkillId::kLuminousJrEclipse};
constexpr auto kNoPassiveBonusSkills = std::to_array<SkillId>({
    SkillId::kLuminousJrChangeLightDarkMode,
    SkillId::kFlameWizard2GreaterOrbitalFlame,
    SkillId::kFlameWizard3GrandOrbitalFlame,
    SkillId::kFlameWizard4FinalOrbitalFlame6,
});
// The thousands digits of a passive (0) and a hyper passive (9)
constexpr int32_t kPassiveThousandsDigit = 0;
constexpr int32_t kHyperPassiveThousandsDigit = 9;
// is_able_passive_skill_pvp_mode_level 0xC73E20: an even thousands digit
constexpr int32_t kPassiveSkillParity = 2;

// CChangeSkillIDMan::GetPoseFromSkillID 0xC6D3E0 poses
constexpr int32_t kFallingMoonPose = 1;
constexpr int32_t kRisingSunPose = 2;
// CChangeSkillIDMan::GetParentSkillID 0xC72C20: the id step to the other pose
constexpr int32_t kPoseSkillIdStep = 100;
constexpr auto kPoseJobs =
    std::to_array<Job>({Job::kSoulFighter, Job::kSoulFighter2,
                        Job::kSoulFighter3, Job::kSoulFighter4});

// The Mihile soul skills of is_skill_level_by_character_state 0xC72B10
constexpr SkillRange kSoulLevelSkills{.first = SkillId::kNoviceMihileSoul,
                                      .last = SkillId::kNoviceHawkeyeLightning};
// GetSkillLevelByCharacterState 0xCD72A0: (level - 35) / 15
constexpr int32_t kSoulLevelBase = 35;
constexpr int32_t kSoulLevelStep = 15;

// GetPureSkillLevel 0xCD6180 reads the other skill for this one
constexpr SkillId kPureLevelAlias = SkillId::kCaptainBroadside;
constexpr SkillId kPureLevelAliasTarget = SkillId::kCaptainRapidFire;

// is_useable_notstealable_skill 0x6E7F80 also takes any root 9500 skill
constexpr auto kUseableNotStealableSkills = std::to_array<SkillId>({
    SkillId::kUnknownCannonShooter2Skill7,
    SkillId::kShadowerAssassinate1016,
    SkillId::kUnknownCaptainSkill23,
    SkillId::kCannonShooter3MonkeyWave8,
    SkillId::kUnknownCannonShooter3Skill11,
});
// The skill a steal is kept under, for an id that is never stolen itself
struct StealAlias {
  SkillId skill;
  SkillId stolen;
};
// CharacterData::GetStealSkillBySkill 0x6E8230
constexpr auto kStealSkillAliases = std::to_array<StealAlias>({
    {.skill = SkillId::kUnknownCannonShooter2Skill7,
     .stolen = SkillId::kCannonShooter2BarrelBomb},
    {.skill = SkillId::kShadowerAssassinate1016,
     .stolen = SkillId::kShadowerAssassinate1014},
    {.skill = SkillId::kUnknownCaptainSkill23,
     .stolen = SkillId::kCaptainBroadside},
    {.skill = SkillId::kUnknownEventSkill1000,
     .stolen = SkillId::kRangerArrowPlatter},
});
// CSkillInfo::GetSkillLevelBySteal 0xCDA350 maps the Monkey Waves as well
constexpr auto kStealLevelAliases = std::to_array<StealAlias>({
    {.skill = SkillId::kCannonShooter3MonkeyWave8,
     .stolen = SkillId::kCannonShooter3MonkeyWave1002},
    {.skill = SkillId::kUnknownCannonShooter3Skill11,
     .stolen = SkillId::kCannonShooter3MonkeyFury},
});

// get_linked_skill_levelup 0xC6F210
constexpr int32_t kLinkedSkillLevelupFirstLevel = 120;
constexpr int32_t kLinkedSkillLevelupSecondLevel = 210;
constexpr int32_t kLinkedSkillLevelupMax = 2;

// The (original, copy) pairs of 0xC6EC70 and 0xC6EE30
struct LinkedSkillPair {
  SkillId original;
  SkillId copy;
  uint16_t teaching_quest = 0;
};
constexpr auto kLinkedSkillPairs = std::to_array<LinkedSkillPair>({
    {.original = SkillId::kNovicePirateBlessing,
     .copy = SkillId::kCommonPirateBlessing,
     .teaching_quest = 6600},
    {.original = SkillId::kDSlayerJrFuryUnleashed,
     .copy = SkillId::kCommonFuryUnleashed,
     .teaching_quest = 6602},
    {.original = SkillId::kPhantomJrPhantomInstinct,
     .copy = SkillId::kCommonPhantomInstinct},
    {.original = SkillId::kHayatoJrKeenEdge,
     .copy = SkillId::kCommonKeenEdge,
     .teaching_quest = 57000},
    {.original = SkillId::kKannaJrElementalismLinkSkill,
     .copy = SkillId::kCommonElementalismRN,
     .teaching_quest = 57001},
    {.original = SkillId::kLuminousJrLightWash,
     .copy = SkillId::kCommonLightWash,
     .teaching_quest = 6608},
    {.original = SkillId::kKaiserJrIronWill,
     .copy = SkillId::kCommonIronWill,
     .teaching_quest = 6609},
    {.original = SkillId::kResHybridJrHybridLogic,
     .copy = SkillId::kCommonHybridLogic,
     .teaching_quest = 6611},
    {.original = SkillId::kDSlayerJrWildRage,
     .copy = SkillId::kCommonWildRage,
     .teaching_quest = 6612},
    {.original = SkillId::kNoblesseCygnusBlessingWarrior,
     .copy = SkillId::kCommonCygnusBlessingWarrior,
     .teaching_quest = 6613},
    {.original = SkillId::kNoblesseCygnusBlessingMagician,
     .copy = SkillId::kCommonCygnusBlessingMagician,
     .teaching_quest = 6613},
    {.original = SkillId::kNoblesseCygnusBlessingBowman,
     .copy = SkillId::kCommonCygnusBlessingBowman,
     .teaching_quest = 6613},
    {.original = SkillId::kNoblesseCygnusBlessingThief,
     .copy = SkillId::kCommonCygnusBlessingThief,
     .teaching_quest = 6613},
    {.original = SkillId::kNoblesseCygnusBlessingPirate,
     .copy = SkillId::kCommonCygnusBlessingPirate,
     .teaching_quest = 6613},
    {.original = SkillId::kZeroJrRhinneBlessing,
     .copy = SkillId::kCommonRhinneBlessing},
    {.original = SkillId::kHiddenJrCloseCall,
     .copy = SkillId::kCommonCloseCall,
     .teaching_quest = 6614},
    {.original = SkillId::kMercedesJrElvenBlessing,
     .copy = SkillId::kCommonElvenBlessing,
     .teaching_quest = 6601},
    {.original = SkillId::kMichael0KnightWatch,
     .copy = SkillId::kCommonKnightWatch,
     .teaching_quest = 6607},
    {.original = SkillId::kNoviceCoreAura, .copy = SkillId::kCommonCoreAura},
    {.original = SkillId::kABursterJrTermsAndConditions,
     .copy = SkillId::kCommonTermsAndConditions,
     .teaching_quest = 6610},
    {.original = SkillId::kBeastTamerJrFocusSpirit,
     .copy = SkillId::kCommon2FocusSpirit},
});

const LinkedSkillPair* FindOriginalLinkedSkill(const int32_t skill_id) {
  for (const LinkedSkillPair& pair : kLinkedSkillPairs) {
    if (SkillIdValue(pair.original) == skill_id) {
      return &pair;
    }
  }
  return nullptr;
}

// Zero's original counts the level of this record, less one
constexpr SkillId kZeroLinkOriginal = SkillId::kZeroJrRhinneBlessing;
constexpr SkillId kZeroLinkLevelSkill = SkillId::kUnknownZeroJrSkill280;
// The Cannoneer sub job of get_linked_race_effect_skill_for_job 0xC6F010
constexpr int32_t kCannonShooterSubJob = 2;
// is_job_valid_for_duplicated_skill 0x16CCA70: no Cygnus original to a Cygnus
constexpr int32_t kCygnusRace = 1;

// The Blessing of the Fairy and Empress's Blessing ids within a race root
constexpr int32_t kBlessingOfTheFairyIndex =
    SkillIdValue(SkillId::kNoviceBlessingOfTheFairy);
constexpr int32_t kEmpressBlessingIndex =
    SkillIdValue(SkillId::kNoviceEmpressBlessing);

// get_equipped_skill_item 0xC70580: the ring a novice skill id needs equipped
struct RingSkill {
  SkillId skill;
  int32_t item_id;
};
constexpr auto kRingSkills = std::to_array<RingSkill>({
    {.skill = SkillId::kNoviceArchangelicBlessing86, .item_id = 1112585},
    {.skill = SkillId::kNoviceArchangel1085, .item_id = 1112585},
    {.skill = SkillId::kNoviceDarkAngelicBlessing, .item_id = 1112586},
    {.skill = SkillId::kNoviceDarkAngel, .item_id = 1112586},
    {.skill = SkillId::kNoviceArchangelicBlessing91, .item_id = 1112594},
    {.skill = SkillId::kNoviceArchangel1090, .item_id = 1112594},
    {.skill = SkillId::kNoviceWhiteAngelicBlessing, .item_id = 1112663},
    {.skill = SkillId::kNoviceWhiteAngel, .item_id = 1112663},
    {.skill = SkillId::kCommonLightningGodBlessing86, .item_id = 1113020},
    {.skill = SkillId::kCommonLightningGodBlessing1262, .item_id = 1113020},
    {.skill = SkillId::kCommonWhiteAngelicBlessing, .item_id = 1112735},
    {.skill = SkillId::kCommonWhiteAngel, .item_id = 1112735},
    {.skill = SkillId::kCommon2LightningGodBlessing65, .item_id = 1113173},
    {.skill = SkillId::kCommon2LightningGodBlessing1178, .item_id = 1113173},
    {.skill = SkillId::kCommon2GoddessGuard1149, .item_id = 1112932},
    {.skill = SkillId::kCommon2GoddessGuard1150, .item_id = 1112932},
});
// get_equipped_skill_item 0xC70580 on the novice id: a ring per heaven skill
constexpr SkillRange kHeavenRingSkills{.first = SkillId::kCommon2SunHeaven,
                                       .last = SkillId::kCommon2WindHeaven};
constexpr int32_t kFirstHeavenRingItem = 1114232;
// get_onix_ring_item_by_Skill 0xC6B200 on the raw id: a ring per sylph skill
constexpr SkillRange kSylphRingSkills{.first = SkillId::kCommonElementalSylph,
                                      .last = SkillId::kCommonAngelSylph};
constexpr int32_t kFirstSylphRingItem = 1114200;

// CUserLocal::ValidateSkillBonus 0x14CF8F0: CTS CombatOrders never raises it
constexpr SkillId kCombatOrdersSkill = SkillId::kKnightCombatOrders;
// CUserLocal::ValidateSkillBonus 0x14CF8F0: passivePlus raises every passive
constexpr SkillId kPassiveLevelAbility =
    SkillId::kInnerAbilityPassiveSkillLevel1;

// A making skill record keeps its level in the top byte (HIBYTE in 0xCDA730)
constexpr uint32_t kMakingLevelShift = 24;

// is_able_passive_skill_pvp_mode_level 0xC73E20 modes and job level limits
constexpr int32_t kPvpModeLevelThirdJobLimit = 0;
constexpr int32_t kPvpModeLevelFourthJobLimit = 1;
constexpr int32_t kPvpModeLevelFirstJobLimit = 6;
constexpr int32_t kThirdJobLimitDetail = 3;
constexpr int32_t kThirdJobLimitDualDetail = 5;
constexpr int32_t kThirdJobLimitEvanDetail = 6;
constexpr int32_t kFourthJobLimitDetail = 4;
constexpr int32_t kFourthJobLimitDualDetail = 6;
constexpr int32_t kFourthJobLimitEvanDetail = 9;
constexpr int32_t kFirstJobLimitDetail = 1;
constexpr int32_t kSkillThousands = 1000;
constexpr int32_t kDigitBase = 10;

// The roots and ranges of is_common_skill 0x4A1160 and the skill predicates
constexpr int32_t kFieldAttackObjRoot = 9500;
constexpr int32_t kGuildSkillRoot = 9100;
constexpr int32_t kCommonSkillRoot = 8000;
constexpr int32_t kCommon2SkillRoot = 8001;
constexpr int32_t kUnregisteredSkillTenMillions = 9;
constexpr int32_t kSkillTenMillionsDivisor = 10'000'000;
// GetSkillLevel skips the family gates for ids 10000-65000 and 1000-1005
constexpr int32_t kUngatedIdFirst = 10000;
constexpr int32_t kUngatedIdLast = 65000;
constexpr int32_t kUngatedNoviceFirst = 1000;
constexpr int32_t kUngatedNoviceLast = 1005;

// get_pvp_race_effect_skill_id 0xC70B60
constexpr int32_t kPvpRaceEffectSkillIndex = 93;

// get_pvp_job_effect_skill_id 0xC6B670 by get_job_category and job / 1000
constexpr size_t kPvpJobEffectRaces = 4;
constexpr std::array<std::array<int32_t, kPvpJobEffectRaces>, 5>
    kPvpJobEffectSkillsByCategory = {{
        {SkillIdValue(SkillId::kSwordmanGuardianArmor),
         SkillIdValue(SkillId::kSoulFighterGuardianArmor),
         SkillIdValue(SkillId::kAranGuardianArmor),
         SkillIdValue(SkillId::kDSlayerGuardianArmor)},
        {SkillIdValue(SkillId::kMagicianElementalWeakness),
         SkillIdValue(SkillId::kFlameWizardElementalWeakness),
         SkillIdValue(SkillId::kEvanElementalWeakness),
         SkillIdValue(SkillId::kBMageElementalWeakness)},
        {SkillIdValue(SkillId::kArcherNatureBalance),
         SkillIdValue(SkillId::kWindBreakerNatureBalance),
         SkillIdValue(SkillId::kMercedesNatureBalance),
         SkillIdValue(SkillId::kWildHunterNatureBalance)},
        {SkillIdValue(SkillId::kRogueMagicTheft),
         SkillIdValue(SkillId::kNightWalkerMagicTheft),
         SkillIdValue(SkillId::kUnknownPhantomSkill4), 0},
        {SkillIdValue(SkillId::kPirateFortuneFavor),
         SkillIdValue(SkillId::kStrikerFortuneFavor), 0,
         SkillIdValue(SkillId::kMechanicFortuneFavor)},
    }};
constexpr int32_t kPirateJobCategory = 5;
constexpr SkillId kCannonShooterPvpJobEffect =
    SkillId::kCannonShooterFortuneFavor;

// GetSkillLevel step: a level and where it came from, or another id to read
struct SkillLevelStep {
  int32_t level = 0;
  SkillLevelSource source = SkillLevelSource::kNone;
  int32_t redirect = 0;
};

[[nodiscard]] SkillLevelStep Level(const int32_t level,
                                   const SkillLevelSource source) {
  return {.level = level,
          .source = level > 0 ? source : SkillLevelSource::kNone,
          .redirect = 0};
}

[[nodiscard]] SkillLevelStep Redirect(const int32_t skill_id) {
  return {.level = 0, .source = SkillLevelSource::kNone, .redirect = skill_id};
}

[[nodiscard]] const SkillLevelValue* FindValue(
    const std::span<const SkillLevelValue> values, const int32_t skill_id) {
  return util::FindSorted(values, skill_id, &SkillLevelValue::skill_id);
}

void AddValue(std::vector<SkillLevelValue>& values, const int32_t skill_id,
              const int32_t value) {
  const auto found = std::ranges::lower_bound(values, skill_id, {},
                                              &SkillLevelValue::skill_id);
  if (found != values.end() && found->skill_id == skill_id) {
    found->value += value;
    return;
  }
  values.insert(found, SkillLevelValue{.skill_id = skill_id, .value = value});
}

// CUserLocal::ValidateEquipmentSkill 0x1497790 at 0x14978F3: max, from 0
void KeepHigherValue(std::vector<SkillLevelValue>& values,
                     const int32_t skill_id, const int32_t value) {
  const auto found = std::ranges::lower_bound(values, skill_id, {},
                                              &SkillLevelValue::skill_id);
  if (found != values.end() && found->skill_id == skill_id) {
    found->value = std::max(found->value, value);
    return;
  }
  if (value > 0) {
    values.insert(found, SkillLevelValue{.skill_id = skill_id, .value = value});
  }
}

void AddGrowthAbility(
    const wz::GrowthAbility* ability,
    std::array<const wz::GrowthAbility*, kMaxGrowthAbilities>& abilities,
    size_t& count) {
  if (ability != nullptr && count < abilities.size()) {
    abilities.at(count++) = ability;
  }
}

// ValidateEquipmentSkill 0x1497790 at 0x14979AC skips NonBPEquip arrays 2, 5
[[nodiscard]] bool IsSkippedFixLevelArray(const uint8_t array) {
  return array == 2 || array == 5;
}

// ValidateSkillBonus 0x14CF8F0 at 0x14D0660 skips NonBPEquip arrays 2, 5, 8
[[nodiscard]] bool IsSkippedGrowthArray(const uint8_t array) {
  return array == 2 || array == 5 || array == 8;
}

void AddDecentLevel(const std::optional<DecentSkill> decent,
                    const wz::ItemOptionLevelData* const data,
                    RealEquipSkillBonus& bonus) {
  if (!decent || data == nullptr) {
    return;
  }
  int32_t& level = bonus.decent_levels.at(std::to_underlying(*decent));
  level = std::max(level, data->level());
}

void AddEpicSkills(const wz::ItemTemplate& item, RealEquipSkillBonus& bonus) {
  if (item.epic_item() == 0) {
    return;
  }
  for (const wz::WzProperty skill : item.info().Resolve(kEpicSkillPath)) {
    if (bonus.epic_skill_count == bonus.epic_skills.size()) {
      return;
    }
    bonus.epic_skills.at(bonus.epic_skill_count++) = {
        .skill_id = skill.GetInt(kEpicSkillIdKey, 0),
        .level = skill.GetInt(kEpicSkillLevelKey, 0)};
  }
}

[[nodiscard]] bool IsCommonSkill(const int32_t skill_id) {
  const int32_t root = GetSkillRoot(skill_id);
  return root == kCommonSkillRoot || root == kCommon2SkillRoot;
}

[[nodiscard]] bool IsUnregisteredSkill(const int32_t skill_id) {
  return (skill_id <= 0 || GetSkillRoot(skill_id) != kFieldAttackObjRoot) &&
         skill_id / kSkillTenMillionsDivisor == kUnregisteredSkillTenMillions;
}

[[nodiscard]] bool IsGuildSkill(const int32_t skill_id) {
  return skill_id > 0 && GetSkillRoot(skill_id) == kGuildSkillRoot;
}

[[nodiscard]] bool IsFieldAttackObjSkill(const int32_t skill_id) {
  return skill_id > 0 && GetSkillRoot(skill_id) == kFieldAttackObjRoot;
}

[[nodiscard]] bool IsFamilyGated(const int32_t skill_id) {
  return !IsCommonSkill(skill_id) && !IsUnregisteredSkill(skill_id) &&
         (skill_id < kUngatedIdFirst || skill_id > kUngatedIdLast) &&
         (skill_id < kUngatedNoviceFirst || skill_id > kUngatedNoviceLast) &&
         !IsGuildSkill(skill_id) && !job::IsMakingSkill(skill_id) &&
         !IsFieldAttackObjSkill(skill_id);
}

// The family gate of GetSkillLevel: a skill of these roots needs the family
[[nodiscard]] bool PassesFamilyGate(const int32_t job, const int32_t root) {
  if (job::IsDSlayerJob(root) && !job::IsDSlayerJob(job)) {
    return root == JobId(Job::kDSlayerJr) && job::IsDAvengerJob(job);
  }
  if (job::IsDAvengerJob(root) && !job::IsDAvengerJob(job)) {
    return false;
  }
  if (job::IsMercedesJob(root) && !job::IsMercedesJob(job)) {
    return false;
  }
  if (job::IsCannonShooterJob(root) && !job::IsCannonShooterJob(job)) {
    return false;
  }
  return !job::IsPhantomJob(root) || job::IsPhantomJob(job);
}

[[nodiscard]] int32_t GetPvpRaceEffectSkillId(const int32_t job) {
  return (kSkillsPerRoot * GetNoviceSkillRoot(job)) + kPvpRaceEffectSkillIndex;
}

[[nodiscard]] int32_t GetPvpJobEffectSkillId(const int32_t job) {
  const int32_t category = job::GetJobCategory(job);
  const int32_t race = job / kJobsPerRace;
  if (category < 1 ||
      std::cmp_greater(category, kPvpJobEffectSkillsByCategory.size()) ||
      race < 0 || std::cmp_greater_equal(race, kPvpJobEffectRaces)) {
    return 0;
  }
  if (category == kPirateJobCategory && race == 0 &&
      job::IsCannonShooterJob(job)) {
    return SkillIdValue(kCannonShooterPvpJobEffect);
  }
  return kPvpJobEffectSkillsByCategory[static_cast<size_t>(category - 1)]
                                      [static_cast<size_t>(race)];
}

// CChangeSkillIDMan::GetPoseFromSkillID 0xC6D3E0
[[nodiscard]] int32_t GetPoseFromSkillId(const int32_t skill_id) {
  if (!IsAnyJob(GetSkillRoot(skill_id), kPoseJobs)) {
    return 0;
  }
  return skill_id % kSkillThousands / kPoseSkillIdStep;
}

// CChangeSkillIDMan::GetParentSkillID 0xC72C20: invisible -> other pose's skill
[[nodiscard]] int32_t ChangePoseSkillId(const int32_t skill_id,
                                        const bool invisible) {
  const int32_t pose = GetPoseFromSkillId(skill_id);
  if (pose == kFallingMoonPose && invisible) {
    return skill_id + kPoseSkillIdStep;
  }
  if (pose == kRisingSunPose && invisible) {
    return skill_id - kPoseSkillIdStep;
  }
  return skill_id;
}

[[nodiscard]] int32_t GetRingItemId(const int32_t skill_id) {
  const int32_t novice = GetNoviceSkillFromRace(skill_id);
  for (const RingSkill& ring : kRingSkills) {
    if (novice == SkillIdValue(ring.skill)) {
      return ring.item_id;
    }
  }
  if (InRange(novice, kHeavenRingSkills)) {
    return kFirstHeavenRingItem + novice -
           SkillIdValue(kHeavenRingSkills.first);
  }
  if (InRange(skill_id, kSylphRingSkills)) {
    return kFirstSylphRingItem + skill_id -
           SkillIdValue(kSylphRingSkills.first);
  }
  return 0;
}

[[nodiscard]] const SkillLevelRedirect* FindRedirect(const int32_t skill_id) {
  const auto* const found = std::ranges::lower_bound(
      kSkillLevelRedirects, skill_id, {},
      [](const SkillLevelRedirect& row) { return SkillIdValue(row.skill); });
  return found != kSkillLevelRedirects.end() &&
                 SkillIdValue(found->skill) == skill_id
             ? &*found
             : nullptr;
}

// zatoi: the leading decimal number of a quest record, 0 without one
[[nodiscard]] int32_t ParseLeadingInt(const std::string_view text) {
  size_t index = 0;
  bool negative = false;
  if (index < text.size() && (text[index] == '-' || text[index] == '+')) {
    negative = text[index] == '-';
    ++index;
  }
  int64_t value = 0;
  for (; index < text.size() && text[index] >= '0' && text[index] <= '9';
       ++index) {
    value = std::min<int64_t>((value * kDigitBase) + (text[index] - '0'),
                              std::numeric_limits<int32_t>::max());
  }
  return static_cast<int32_t>(negative ? -value : value);
}

[[nodiscard]] bool IsSkillLevelByCharacterState(const int32_t skill_id) {
  return InRange(skill_id, kSoulLevelSkills) ||
         GetDuplicateOfOriginalSkill(skill_id) != 0 ||
         GetOriginalOfLinkedSkill(skill_id) != 0;
}

// CSkillInfo::GetSkillLevelByCharacterState 0xCD72A0, -1 for another skill
[[nodiscard]] int32_t GetSkillLevelByCharacterState(
    const CharacterData& character, const int32_t skill_id,
    const wz::SkillEntry** entry_out) {
  if (!IsSkillLevelByCharacterState(skill_id)) {
    return -1;
  }
  const character::CharacterStat& stat = character.character_stat();
  const SkillRecord* record = character.GetSkillRecord(skill_id);
  int32_t level = 0;
  if (InRange(skill_id, kSoulLevelSkills)) {
    if (record != nullptr && record->level != 0) {
      level =
          (static_cast<int32_t>(stat.level) - kSoulLevelBase) / kSoulLevelStep;
    }
  } else if (record != nullptr) {
    if (GetDuplicateOfOriginalSkill(skill_id) != 0) {
      if (skill_id == SkillIdValue(kZeroLinkOriginal)) {
        const SkillRecord* zero_level =
            character.GetSkillRecord(SkillIdValue(kZeroLinkLevelSkill));
        level =
            std::max((zero_level != nullptr ? zero_level->level : 0) - 1, 0);
      } else {
        level = GetLinkedSkillLevelup(stat.job, stat.sub_job, stat.level);
      }
    } else {
      const auto& level_ups = character.account_skills().linked_skill_level_ups;
      const auto found = std::ranges::find(
          level_ups, skill_id, &character::LinkedSkillLevelUp::skill_id);
      level = found != level_ups.end() ? found->level : 0;
    }
    ++level;
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry_out != nullptr) {
    *entry_out = entry;
  }
  if (entry == nullptr) {
    return 0;
  }
  return std::min(std::max(level, 0), entry->max_level());
}

[[nodiscard]] int32_t MapStealAlias(const int32_t skill_id,
                                    const std::span<const StealAlias> aliases) {
  for (const StealAlias& alias : aliases) {
    if (skill_id == SkillIdValue(alias.skill)) {
      return SkillIdValue(alias.stolen);
    }
  }
  return skill_id;
}

// CSkillInfo::GetSkillLevelBySteal 0xCDA350 with a5, a6 = 0, 0
[[nodiscard]] SkillLevelStep GetSkillLevelBySteal(
    const CharacterData& character, const int32_t skill_id,
    const wz::SkillEntry** entry_out) {
  const character::CharacterStat& stat = character.character_stat();
  if (!IsAblePassiveSkillPvpModeLevel(stat.pvp_mode_level, skill_id)) {
    return Level(0, SkillLevelSource::kNone);
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry_out != nullptr && *entry_out == nullptr) {
    *entry_out = entry;
  }
  if (entry == nullptr) {
    return Level(0, SkillLevelSource::kNone);
  }
  if (entry->fix_level() > 0) {
    if (entry->req_level() > static_cast<int32_t>(stat.level)) {
      return Level(0, SkillLevelSource::kNone);
    }
    for (const wz::SkillRequirement& requirement : entry->requirements()) {
      if (GetPureSkillLevel(character, requirement.skill_id) <
          requirement.level) {
        return Level(0, SkillLevelSource::kNone);
      }
    }
    if (IsSkillOfJobRoot(stat.job, skill_id) ||
        job::IsBeginnerJob(GetSkillRoot(skill_id))) {
      return Level(entry->fix_level(), SkillLevelSource::kFixLevel);
    }
  }
  const int32_t stolen = MapStealAlias(
      MapStealAlias(skill_id, kStealSkillAliases), kStealLevelAliases);
  const SkillRecord* memory =
      character.GetSkillRecord(GetStealSkillBySkill(character, stolen));
  if (memory == nullptr) {
    return Level(0, SkillLevelSource::kNone);
  }
  const SkillRecord* record = character.GetSkillRecord(stolen);
  const int32_t equipment = GetEquipmentSkillLevel(character, stolen);
  if (record == nullptr && equipment == 0) {
    return Level(0, SkillLevelSource::kNone);
  }
  int32_t level =
      std::min(std::max(record != nullptr ? record->level : 0, equipment),
               memory->level);
  if (level == 0) {
    return Level(0, SkillLevelSource::kNone);
  }
  const character::SkillLevelBonus& bonus = character.skill_level_bonus();
  if (const SkillLevelValue* ex = FindValue(bonus.record_ex, stolen);
      ex != nullptr) {
    level += ex->value;
  }
  const int32_t passive = GetPassiveSkillLevelUpBonus(character, stolen);
  level += passive + bonus.skill_level_bonus;
  const int32_t cap = entry->combat_orders()
                          ? passive + bonus.combat_orders + entry->max_level()
                          : entry->max_level();
  return Level(std::max(std::min(level, cap), 0), SkillLevelSource::kSteal);
}

// GetSkillLevel 0xCDCC36: the voyage vessel level, else 1
[[nodiscard]] SkillLevelStep GetActionBarSkillLevel(
    const CharacterData& character, const int32_t skill_id) {
  if (InRange(skill_id, kVoyageActionBarSkills)) {
    const character::VoyageVessel& vessel = character.ex().voyage_vessel;
    if (vessel.has_vessel != 0) {
      return Level(static_cast<int32_t>(vessel.level),
                   SkillLevelSource::kCharacterState);
    }
  }
  return Level(1, SkillLevelSource::kAlways);
}

constexpr uint16_t kSpecialLinkedIcon = 1U << 0;
constexpr uint16_t kSpecialEventSkill = 1U << 1;
constexpr uint16_t kSpecialCharState = 1U << 2;
constexpr uint16_t kSpecialAlwaysOneCommon = 1U << 3;
constexpr uint16_t kSpecialSylphRing = 1U << 4;
constexpr uint16_t kSpecialActionBar = 1U << 5;
constexpr uint16_t kSpecialShooting = 1U << 6;
constexpr uint16_t kSpecialSkillCast = 1U << 7;
constexpr uint16_t kSpecialExceed = 1U << 8;
constexpr uint16_t kSpecialRedirect = 1U << 9;

constexpr uint8_t kNoviceAlwaysOne = 1U << 0;
constexpr uint8_t kNoviceRing = 1U << 1;

struct SpecialSkillIndex {
  struct RawSlot {
    int32_t skill_id = 0;
    uint16_t flags = 0;
  };
  struct NoviceSlot {
    int32_t skill_id = 0;
    uint8_t flags = 0;
  };

  std::vector<RawSlot> raw_slots;
  size_t raw_mask = 0;
  std::array<NoviceSlot, 128> novice_slots{};
  static constexpr size_t kNoviceMask = 127;

  static size_t Hash(const int32_t id) {
    const uint32_t mixed = static_cast<uint32_t>(id) * 2654435761U;
    return static_cast<size_t>(mixed);
  }

  void InsertRaw(const int32_t id, const uint16_t flag) {
    size_t idx = Hash(id) & raw_mask;
    while (raw_slots[idx].skill_id != 0 && raw_slots[idx].skill_id != id) {
      idx = (idx + 1) & raw_mask;
    }
    raw_slots[idx].skill_id = id;
    raw_slots[idx].flags |= flag;
  }

  void InsertNovice(const int32_t id, const uint8_t flag) {
    size_t idx = Hash(id) & kNoviceMask;
    while (novice_slots[idx].skill_id != 0 &&
           novice_slots[idx].skill_id != id) {
      idx = (idx + 1) & kNoviceMask;
    }
    novice_slots[idx].skill_id = id;
    novice_slots[idx].flags |= flag;
  }

  [[nodiscard]] uint16_t FindRaw(const int32_t id) const {
    if (id == 0) {
      return 0;
    }
    size_t idx = Hash(id) & raw_mask;
    while (raw_slots[idx].skill_id != 0) {
      if (raw_slots[idx].skill_id == id) {
        return raw_slots[idx].flags;
      }
      idx = (idx + 1) & raw_mask;
    }
    return 0;
  }

  [[nodiscard]] uint8_t FindNovice(const int32_t id) const {
    if (id == 0) {
      return 0;
    }
    size_t idx = Hash(id) & kNoviceMask;
    while (novice_slots[idx].skill_id != 0) {
      if (novice_slots[idx].skill_id == id) {
        return novice_slots[idx].flags;
      }
      idx = (idx + 1) & kNoviceMask;
    }
    return 0;
  }
};

const SpecialSkillIndex& GetSpecialSkillIndex() {
  static const SpecialSkillIndex index = [] {
    std::vector<std::pair<int32_t, uint16_t>> raw_entries;
    raw_entries.reserve(256);
    for (const SkillId id : kLinkedSkillIcons) {
      raw_entries.emplace_back(SkillIdValue(id), kSpecialLinkedIcon);
    }
    for (const SkillId id : kEventSkills) {
      raw_entries.emplace_back(SkillIdValue(id), kSpecialEventSkill);
    }
    for (int32_t id = SkillIdValue(kSoulLevelSkills.first);
         id <= SkillIdValue(kSoulLevelSkills.last); ++id) {
      raw_entries.emplace_back(id, kSpecialCharState);
    }
    for (const LinkedSkillPair& pair : kLinkedSkillPairs) {
      raw_entries.emplace_back(SkillIdValue(pair.original), kSpecialCharState);
      raw_entries.emplace_back(SkillIdValue(pair.copy), kSpecialCharState);
    }
    raw_entries.emplace_back(SkillIdValue(kAlwaysOneCommonSkill),
                             kSpecialAlwaysOneCommon);
    for (int32_t id = SkillIdValue(kSylphRingSkills.first);
         id <= SkillIdValue(kSylphRingSkills.last); ++id) {
      raw_entries.emplace_back(id, kSpecialSylphRing);
    }
    for (const SkillId id : kActionBarSkills) {
      raw_entries.emplace_back(SkillIdValue(id), kSpecialActionBar);
    }
    for (const SkillRange range : kShootingSkills) {
      for (int32_t id = SkillIdValue(range.first);
           id <= SkillIdValue(range.last); ++id) {
        raw_entries.emplace_back(id, kSpecialShooting);
      }
    }
    for (const wz::ItemTemplate& item : wz::ItemInfo::Get().items()) {
      if (item.skill_cast() > 0) {
        raw_entries.emplace_back(item.skill_cast(), kSpecialSkillCast);
      }
    }
    const wz::SkillInfo& skills = wz::SkillInfo::Get();
    for (const wz::SkillEntry& entry : skills.skills()) {
      const int32_t parent = skills.GetExceedSkillParent(entry.skill_id());
      if (parent != 0 && parent != entry.skill_id()) {
        raw_entries.emplace_back(entry.skill_id(), kSpecialExceed);
      }
    }
    for (const SkillLevelRedirect& row : kSkillLevelRedirects) {
      raw_entries.emplace_back(SkillIdValue(row.skill), kSpecialRedirect);
    }
    size_t table_size = 256;
    while (table_size < raw_entries.size() * 2 + 64) {
      table_size <<= 1;
    }
    SpecialSkillIndex out;
    out.raw_slots.resize(table_size);
    out.raw_mask = table_size - 1;
    for (const auto& [id, flag] : raw_entries) {
      if (id != 0) {
        out.InsertRaw(id, flag);
      }
    }
    for (const SkillId id : kAlwaysOneNoviceSkills) {
      out.InsertNovice(SkillIdValue(id), kNoviceAlwaysOne);
    }
    for (const RingSkill& ring : kRingSkills) {
      out.InsertNovice(SkillIdValue(ring.skill), kNoviceRing);
    }
    for (int32_t id = SkillIdValue(kHeavenRingSkills.first);
         id <= SkillIdValue(kHeavenRingSkills.last); ++id) {
      out.InsertNovice(id, kNoviceRing);
    }
    return out;
  }();
  return index;
}

// One pass of CSkillInfo::GetSkillLevel 0xCDA730 from the PvP mode check on
[[nodiscard]] SkillLevelStep GetSkillLevelStep(
    const CharacterData& character, const int32_t skill_id,
    const wz::SkillEntry** entry_out, const wz::SkillEntry* const entry_hint) {
  const character::CharacterStat& stat = character.character_stat();
  const int32_t job = stat.job;
  if (skill_id > 0 && job::IsPhantomJob(job) &&
      IsUseableStealedSkill(skill_id)) {
    return GetSkillLevelBySteal(character, skill_id, entry_out);
  }
  if (skill_id == 0 ||
      !IsAblePassiveSkillPvpModeLevel(stat.pvp_mode_level, skill_id)) {
    return Level(0, SkillLevelSource::kNone);
  }
  const auto resolve_entry = [entry_hint, skill_id] {
    return entry_hint != nullptr ? entry_hint
                                 : wz::SkillInfo::Get().GetSkill(skill_id);
  };
  const auto set_entry = [entry_out, &resolve_entry] {
    if (entry_out != nullptr) {
      *entry_out = resolve_entry();
    }
  };
  // 0xCDA7D6: the rune attack LP 702 cast, at level 1
  if (character.liberated_rune_skill_id() == skill_id &&
      rune_stone::IsRuneLiberateSkill(skill_id)) {
    set_entry();
    return Level(1, SkillLevelSource::kCharacterState);
  }
  const SpecialSkillIndex& special = GetSpecialSkillIndex();
  const uint8_t novice_flags =
      special.FindNovice(GetNoviceSkillFromRace(skill_id));
  if ((novice_flags & kNoviceAlwaysOne) != 0) {
    set_entry();
    return Level(1, SkillLevelSource::kAlways);
  }
  const uint16_t raw_flags = special.FindRaw(skill_id);
  if ((raw_flags & kSpecialLinkedIcon) != 0) {
    set_entry();
    return Level(job::IsBeginnerJob(job) ? 0 : 1, SkillLevelSource::kAlways);
  }
  if (IsFamilyGated(skill_id) &&
      !PassesFamilyGate(job, GetSkillRoot(skill_id))) {
    return Level(0, SkillLevelSource::kNone);
  }
  const int32_t race_effect = GetPvpRaceEffectSkillId(job);
  if ((race_effect != 0 && race_effect == skill_id) ||
      GetPvpJobEffectSkillId(job) == skill_id || IsIceKnightSkill(skill_id) ||
      (raw_flags & kSpecialEventSkill) != 0 ||
      (job::IsEvanJob(job) && skill_id == SkillIdValue(kEvanAlwaysOneSkill))) {
    set_entry();
    return Level(1, SkillLevelSource::kAlways);
  }
  if ((raw_flags & kSpecialCharState) != 0) {
    if (const int32_t state =
            GetSkillLevelByCharacterState(character, skill_id, entry_out);
        state >= 0) {
      return Level(state, SkillLevelSource::kCharacterState);
    }
  }
  if ((raw_flags & kSpecialAlwaysOneCommon) != 0) {
    set_entry();
    return Level(1, SkillLevelSource::kAlways);
  }
  if ((novice_flags & kNoviceRing) != 0 ||
      (raw_flags & kSpecialSylphRing) != 0) {
    if (const int32_t ring = GetRingItemId(skill_id); ring != 0) {
      set_entry();
      return Level(inventory::IsEquiped(character, ring) ? 1 : 0,
                   SkillLevelSource::kEquippedItem);
    }
  }
  const wz::SkillEntry* entry = resolve_entry();
  if (entry_out != nullptr && *entry_out == nullptr) {
    *entry_out = entry;
  }
  if (entry == nullptr) {
    return Level(0, SkillLevelSource::kNone);
  }
  if ((raw_flags & kSpecialActionBar) != 0) {
    return GetActionBarSkillLevel(character, skill_id);
  }
  if ((raw_flags & (kSpecialShooting | kSpecialSkillCast)) != 0) {
    return Level(1, SkillLevelSource::kAlways);
  }
  if ((raw_flags & kSpecialExceed) != 0) {
    if (const int32_t parent =
            wz::SkillInfo::Get().GetExceedSkillParent(skill_id);
        parent != 0 && parent != skill_id) {
      return Redirect(parent);
    }
  }
  if (entry->fix_level() > 0) {
    if (entry->req_level() > static_cast<int32_t>(stat.level)) {
      return Level(0, SkillLevelSource::kNone);
    }
    for (const wz::SkillRequirement& requirement : entry->requirements()) {
      if (GetPureSkillLevel(character, requirement.skill_id) <
          requirement.level) {
        return Level(0, SkillLevelSource::kNone);
      }
    }
    if (!IsSkillOfJobRoot(job, skill_id) &&
        !job::IsBeginnerJob(GetSkillRoot(skill_id))) {
      return Level(0, SkillLevelSource::kNone);
    }
    return Level(entry->fix_level(), SkillLevelSource::kFixLevel);
  }
  if (InRange(skill_id, kJaguarSkillRange) &&
      skill_id != SkillIdValue(kJaguarSkillRange.first)) {
    return Redirect(SkillIdValue(kJaguarSkillRange.first));
  }
  if ((raw_flags & kSpecialRedirect) != 0) {
    if (const SkillLevelRedirect* redirect = FindRedirect(skill_id);
        redirect != nullptr) {
      return Redirect(SkillIdValue(redirect->level_from));
    }
  }
  if (const int32_t pose = ChangePoseSkillId(skill_id, entry->invisible());
      pose != skill_id) {
    return Redirect(pose);
  }
  if (entry->growth_level_quest() != 0) {
    return Level(
        ParseLeadingInt(character.GetQuest(entry->growth_level_quest())),
        SkillLevelSource::kQuestRecord);
  }
  const SkillRecord* record = character.GetSkillRecord(skill_id);
  const int32_t equipment = GetEquipmentSkillLevel(character, skill_id);
  if (record == nullptr && equipment == 0) {
    return Level(0, SkillLevelSource::kNone);
  }
  const int32_t record_level = record != nullptr ? record->level : 0;
  int32_t level = std::max(record_level, equipment);
  const SkillLevelSource source = record != nullptr && record_level >= equipment
                                      ? SkillLevelSource::kRecord
                                      : SkillLevelSource::kEquipment;
  if (job::IsMakingSkill(skill_id)) {
    const auto making =
        static_cast<int32_t>(static_cast<uint32_t>(level) >> kMakingLevelShift);
    return Level(std::min(making, entry->max_level()), source);
  }
  if (level == 0) {
    return Level(0, SkillLevelSource::kNone);
  }
  const character::SkillLevelBonus& bonus = character.skill_level_bonus();
  if (const SkillLevelValue* ex = FindValue(bonus.record_ex, skill_id);
      ex != nullptr) {
    level += ex->value;
  }
  const int32_t passive = GetPassiveSkillLevelUpBonus(character, skill_id);
  level += passive + bonus.skill_level_bonus;
  const int32_t cap = entry->combat_orders()
                          ? passive + bonus.combat_orders + entry->max_level()
                          : entry->max_level();
  return Level(std::max(std::min(level, cap), 0), source);
}

[[nodiscard]] bool HasRecord(const std::span<const SkillRecord> records,
                             const int32_t skill_id) {
  return std::ranges::contains(records, skill_id, &SkillRecord::skill_id);
}

// String.wz: one level per `step` levels of the best character, up to max
[[nodiscard]] bool AddBlessing(const std::span<const SkillRecord> own_records,
                               const int32_t skill_id,
                               const db::AccountCharacter* best,
                               const int32_t step,
                               std::vector<SkillRecord>& records) {
  if (best == nullptr || HasRecord(own_records, skill_id)) {
    return false;
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry == nullptr) {
    return false;
  }
  const int32_t level =
      std::min(static_cast<int32_t>(best->level) / step, entry->max_level());
  if (level <= 0) {
    return false;
  }
  records.push_back(SkillRecord{.skill_id = skill_id,
                                .level = level,
                                .master_level = 0,
                                .date_expire = 0});
  return true;
}

[[nodiscard]] bool IsEmpressBlessingGiver(
    const db::AccountCharacter& character) {
  return character.job / kJobsPerRace == kCygnusRace ||
         job::IsMichaelJob(character.job);
}

}  // namespace

bool IsSkillOfJobRoot(const int32_t job, const int32_t skill_id) {
  if (job::IsPhantomJob(job) && combat::IsStealableSkill(skill_id)) {
    return true;
  }
  return job::IsMakingSkill(skill_id) || CheckSkillRoot(job, skill_id);
}

bool IsRingSkill(const int32_t skill_id) {
  return GetRingItemId(skill_id) != 0;
}

std::string_view SkillLevelSourceName(const SkillLevelSource source) {
  switch (source) {
    case SkillLevelSource::kNone:
      return "none";
    case SkillLevelSource::kRecord:
      return "record";
    case SkillLevelSource::kEquipment:
      return "equipment";
    case SkillLevelSource::kCharacterState:
      return "character state";
    case SkillLevelSource::kAlways:
      return "always";
    case SkillLevelSource::kFixLevel:
      return "fix level";
    case SkillLevelSource::kQuestRecord:
      return "quest record";
    case SkillLevelSource::kEquippedItem:
      return "equipped item";
    case SkillLevelSource::kSteal:
      return "steal";
    case SkillLevelSource::kUnported:
      return "unported";
  }
  return "unknown";
}

SkillLevel GetSkillLevel(const CharacterData& character, const int32_t skill_id,
                         const wz::SkillEntry* const entry) {
  SkillLevel result;
  int32_t current = skill_id;
  for (int32_t pass = 0; pass < kMaxSkillLevelPasses; ++pass) {
    const SkillLevelStep step = GetSkillLevelStep(
        character, current, pass == 0 ? &result.entry : nullptr,
        pass == 0 ? entry : nullptr);
    if (step.redirect == 0) {
      result.level = step.level;
      result.source = step.source;
      return result;
    }
    current = step.redirect;
  }
  return result;
}

SkillLevel GetSkillLevel(const CharacterData& character,
                         const int32_t skill_id) {
  return GetSkillLevel(character, skill_id, nullptr);
}

bool IsUseableNotStealableSkill(const int32_t skill_id) {
  return IsFieldAttackObjSkill(skill_id) ||
         IsAnySkill(skill_id, kUseableNotStealableSkills);
}

bool IsUseableStealedSkill(const int32_t skill_id) {
  return IsUseableNotStealableSkill(skill_id) ||
         combat::IsStealableSkill(skill_id);
}

// The client walks a hash map, the server the Impeccable Memory order
int32_t GetStealSkillBySkill(const CharacterData& character,
                             const int32_t skill_id) {
  if (!IsUseableStealedSkill(skill_id)) {
    return 0;
  }
  const int32_t stolen = MapStealAlias(skill_id, kStealSkillAliases);
  for (const character::StealSkill& steal : character.records().steal_skills) {
    if (steal.stolen_skill_id == stolen) {
      return steal.skill_id;
    }
  }
  return 0;
}

int32_t GetPureSkillLevel(const CharacterData& character, int32_t skill_id) {
  if (skill_id == SkillIdValue(kPureLevelAlias)) {
    skill_id = SkillIdValue(kPureLevelAliasTarget);
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry == nullptr) {
    return 0;
  }
  if (entry->fix_level() <= 0) {
    const SkillRecord* record = character.GetSkillRecord(skill_id);
    const int32_t equipment = GetEquipmentSkillLevel(character, skill_id);
    if (record == nullptr && equipment == 0) {
      return 0;
    }
    return std::min(std::max(record != nullptr ? record->level : 0, equipment),
                    entry->max_level());
  }
  if (entry->req_level() >
      static_cast<int32_t>(character.character_stat().level)) {
    return 0;
  }
  for (const wz::SkillRequirement& requirement : entry->requirements()) {
    if (GetPureSkillLevel(character, requirement.skill_id) <
        requirement.level) {
      return 0;
    }
  }
  return entry->fix_level();
}

bool IsAblePassiveSkillPvpModeLevel(const int32_t pvp_mode_level,
                                    const int32_t skill_id) {
  const bool passive = skill_id > kSkillsPerRoot &&
                       (skill_id / kSkillThousands) % kPassiveSkillParity == 0;
  if (!passive) {
    return true;
  }
  const int32_t root = GetSkillRoot(skill_id);
  const int32_t detail = job::GetJobLevelDetail(root);
  if (pvp_mode_level == kPvpModeLevelThirdJobLimit) {
    if (job::IsDualJob(root)) {
      return detail < kThirdJobLimitDualDetail;
    }
    return detail < (job::IsEvanJob(root) ? kThirdJobLimitEvanDetail
                                          : kThirdJobLimitDetail);
  }
  if (pvp_mode_level == kPvpModeLevelFourthJobLimit) {
    if (job::IsDualJob(root)) {
      return detail < kFourthJobLimitDualDetail;
    }
    return detail < (job::IsEvanJob(root) ? kFourthJobLimitEvanDetail
                                          : kFourthJobLimitDetail);
  }
  if (pvp_mode_level == kPvpModeLevelFirstJobLimit &&
      !IsIceKnightSkill(skill_id)) {
    return detail < kFirstJobLimitDetail;
  }
  return true;
}

int32_t GetPassiveSkillLevelUpBonus(const CharacterData& character,
                                    const int32_t skill_id) {
  int32_t bonus = 0;
  for (const SkillLevelValue& value : character.skill_level_bonus().passive) {
    if (value.skill_id != skill_id) {
      bonus += value.value;
    }
  }
  if (bonus <= 0) {
    return bonus;
  }
  const int32_t thousands = skill_id / kSkillThousands % kDigitBase;
  if (InRange(skill_id, kLuminousNoBonusSkills) ||
      IsAnySkill(skill_id, kNoPassiveBonusSkills) ||
      (thousands != kPassiveThousandsDigit &&
       thousands != kHyperPassiveThousandsDigit) ||
      job::IsBeginnerJob(GetSkillRoot(skill_id))) {
    return 0;
  }
  return bonus;
}

bool IsEquipmentSkill(const int32_t skill_id) {
  return std::ranges::any_of(
      kEquipmentLevelSkills,
      [skill_id](const SkillRange r) { return InRange(skill_id, r); });
}

int32_t GetEquipmentSkillLevel(const CharacterData& character,
                               const int32_t skill_id) {
  if (!IsEquipmentSkill(skill_id)) {
    return 0;
  }
  const SkillLevelValue* value =
      FindValue(character.skill_level_bonus().record_ex2, skill_id);
  return value != nullptr ? value->value : 0;
}

int32_t GetBundleItemMaxPerSlot(const CharacterData& character,
                                const int32_t item_id) {
  // 0xCE2266 / 0xCE22D6: stars 207xxxx and bullets 233xxxx take a mastery
  constexpr int32_t kBundleCategoryDivisor = 10000;
  constexpr int32_t kThrowingStarCategory = 207;
  constexpr int32_t kGunBulletCategory = 233;
  // 0xCE2297: job / 1000 == 1 is a Cygnus job, which takes 14100023 instead
  constexpr int32_t kCygnusRaceDivisor = 1000;
  constexpr int32_t kCygnusRace = 1;
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr) {
    return 0;
  }
  const int32_t slot_max = item::GetSlotMax(*item);
  const int32_t category = item_id / kBundleCategoryDivisor;
  SkillId mastery = SkillId::kGunslingerGunMastery;
  if (category == kThrowingStarCategory) {
    mastery = character.character_stat().job / kCygnusRaceDivisor == kCygnusRace
                  ? SkillId::kNightWalker2ThrowingMastery
                  : SkillId::kAssassinClawMastery;
  } else if (category != kGunBulletCategory) {
    return slot_max;
  }
  const SkillLevel level = GetSkillLevel(character, SkillIdValue(mastery));
  if (level.level <= 0 || level.entry == nullptr) {
    return slot_max;
  }
  // SKILLLEVELDATA::_ZtlSecureGet_nY 0x4C7A20 reads the level data's y (+684)
  return slot_max + level.entry->GetLevelData(level.level).y();
}

bool IsSkillRecordMeanSkillLevel(const int32_t skill_id) {
  return !job::IsMakingSkill(skill_id) && !job::IsMakingSkillRecipe(skill_id) &&
         GetDuplicateOfOriginalSkill(skill_id) == 0 &&
         GetOriginalOfLinkedSkill(skill_id) == 0;
}

int32_t GetOriginalOfLinkedSkill(const int32_t skill_id) {
  for (const LinkedSkillPair& pair : kLinkedSkillPairs) {
    if (SkillIdValue(pair.copy) == skill_id) {
      return SkillIdValue(pair.original);
    }
  }
  return 0;
}

int32_t GetDuplicateOfOriginalSkill(const int32_t skill_id) {
  const LinkedSkillPair* pair = FindOriginalLinkedSkill(skill_id);
  return pair != nullptr ? SkillIdValue(pair->copy) : 0;
}

uint16_t GetLinkSkillTeachingQuest(const int32_t original) {
  const LinkedSkillPair* pair = FindOriginalLinkedSkill(original);
  return pair != nullptr ? pair->teaching_quest : 0;
}

int32_t GetSkillRecordValue(const CharacterData& character,
                            const SkillRecord& record) {
  const LinkedSkillPair* pair = FindOriginalLinkedSkill(record.skill_id);
  if (record.level <= 0 || pair == nullptr) {
    return record.level;
  }
  if (character.character_stat().level < kLinkSkillTeachingLevel) {
    return 0;
  }
  const uint16_t quest = pair->teaching_quest;
  if (quest != 0 &&
      !std::ranges::binary_search(character.quest_complete(), quest, {},
                                  &character::QuestComplete::quest_id)) {
    return 0;
  }
  return record.level;
}

int32_t GetLinkedRaceEffectSkillForJob(const int32_t job,
                                       const int32_t sub_job) {
  if (job / kJobsPerRace == 0 && sub_job == kCannonShooterSubJob) {
    return SkillIdValue(SkillId::kNovicePirateBlessing);
  }
  struct JobOriginal {
    bool matches;
    SkillId original;
  };
  const auto originals = std::to_array<JobOriginal>({
      {.matches = job::IsMercedesJob(job),
       .original = SkillId::kMercedesJrElvenBlessing},
      {.matches =
           IsAnyJob(job, std::to_array<Job>({Job::kDSlayer, Job::kDSlayer2,
                                             Job::kDSlayer3, Job::kDSlayer4})),
       .original = SkillId::kDSlayerJrFuryUnleashed},
      {.matches = job::IsDAvengerJob(job),
       .original = SkillId::kDSlayerJrWildRage},
      {.matches = job::IsPhantomJob(job),
       .original = SkillId::kPhantomJrPhantomInstinct},
      {.matches = job::IsMichaelJob(job),
       .original = SkillId::kMichael0KnightWatch},
      {.matches = IsBranchOrJunior(job, Job::kLuminous, Job::kLuminousJr),
       .original = SkillId::kLuminousJrLightWash},
      {.matches = job::IsKaiserJob(job),
       .original = SkillId::kKaiserJrIronWill},
      {.matches = job::IsAngelicBursterJob(job),
       .original = SkillId::kABursterJrTermsAndConditions},
      {.matches = job::IsXenonJob(job),
       .original = SkillId::kResHybridJrHybridLogic},
      {.matches = IsAnyJob(job, kPoseJobs),
       .original = SkillId::kNoblesseCygnusBlessingWarrior},
      {.matches = job::IsFlameWizardJob(job),
       .original = SkillId::kNoblesseCygnusBlessingMagician},
      {.matches = IsAnyJob(
           job, std::to_array<Job>({Job::kWindBreaker, Job::kWindBreaker2,
                                    Job::kWindBreaker3, Job::kWindBreaker4})),
       .original = SkillId::kNoblesseCygnusBlessingBowman},
      {.matches = IsAnyJob(
           job, std::to_array<Job>({Job::kNightWalker, Job::kNightWalker2,
                                    Job::kNightWalker3, Job::kNightWalker4})),
       .original = SkillId::kNoblesseCygnusBlessingThief},
      {.matches =
           IsAnyJob(job, std::to_array<Job>({Job::kStriker, Job::kStriker2,
                                             Job::kStriker3, Job::kStriker4})),
       .original = SkillId::kNoblesseCygnusBlessingPirate},
      {.matches = job::IsZeroJob(job),
       .original = SkillId::kZeroJrRhinneBlessing},
      {.matches = IsBranchOrJunior(job, Job::kHidden1, Job::kHiddenJr),
       .original = SkillId::kHiddenJrCloseCall},
      {.matches = job::IsBeastTamerJob(job),
       .original = SkillId::kBeastTamerJrFocusSpirit},
      {.matches = job::IsJobLine(job, Job::kJett2) || job == JobId(Job::kJett),
       .original = SkillId::kNoviceCoreAura},
      {.matches = job::IsKannaJob(job),
       .original = SkillId::kKannaJrElementalismLinkSkill},
      {.matches = IsBranchOrJunior(job, Job::kHayato, Job::kHayatoJr),
       .original = SkillId::kHayatoJrKeenEdge},
  });
  for (const JobOriginal& entry : originals) {
    if (entry.matches) {
      return SkillIdValue(entry.original);
    }
  }
  return -1;
}

int32_t GetLinkedSkillLevelup(const int32_t job, const int32_t sub_job,
                              const int32_t level) {
  if (GetLinkedRaceEffectSkillForJob(job, sub_job) <= 0 ||
      level < kLinkedSkillLevelupFirstLevel) {
    return 0;
  }
  return level < kLinkedSkillLevelupSecondLevel ? 1 : kLinkedSkillLevelupMax;
}

void SetSonOfLinkedSkillRequest::Decode(net::InPacket& packet) {
  original_skill_id = static_cast<int32_t>(packet.Decode4());
  target_character_id = packet.Decode4();
}

int32_t GetMissingOriginalLinkedSkill(const CharacterData& character) {
  const character::CharacterStat& stat = character.character_stat();
  const int32_t original =
      GetLinkedRaceEffectSkillForJob(stat.job, stat.sub_job);
  if (original <= 0 || HasRecord(character.skill_records(), original)) {
    return 0;
  }
  return original;
}

RequestSkillLevel ResolveRequestSkillLevel(const CharacterData& character,
                                           const int32_t skill_id,
                                           const int32_t sent,
                                           const int64_t now_millis) {
  RequestSkillLevel result;
  result.server = GetSkillLevel(character, skill_id);
  const SkillLevel& server = result.server;
  result.sent = sent == kNoSentSkillLevel ? server.level : sent;
  if (server.entry == nullptr || server.source == SkillLevelSource::kNone) {
    return result;
  }
  if (server.source == SkillLevelSource::kRecord) {
    const SkillRecord* record = character.GetSkillRecord(skill_id);
    if (record != nullptr && record->date_expire != 0 &&
        record->date_expire <= now_millis) {
      return result;
    }
  }
  if (sent == kNoSentSkillLevel) {
    result.level = server.source == SkillLevelSource::kUnported
                       ? std::max(server.level, 1)
                       : server.level;
    return result;
  }
  if (sent <= 0) {
    return result;
  }
  result.mismatch = sent != server.level;
  if (sent <= server.level) {
    result.level = sent;
  } else if (server.source == SkillLevelSource::kUnported) {
    const wz::SkillEntry& entry = *server.entry;
    const int32_t cap = entry.combat_orders()
                            ? GetPassiveSkillLevelUpBonus(character, skill_id) +
                                  character.skill_level_bonus().combat_orders +
                                  entry.max_level()
                            : entry.max_level();
    result.level = std::min(sent, cap);
  } else {
    result.level = server.level;
  }
  return result;
}

bool IsLinkTargetAllowed(const int32_t target_job, const int32_t target_sub_job,
                         const int32_t copy_skill_id) {
  const int32_t own_original =
      GetLinkedRaceEffectSkillForJob(target_job, target_sub_job);
  if (own_original > 0 &&
      copy_skill_id == GetDuplicateOfOriginalSkill(own_original)) {
    return false;
  }
  return GetOriginalOfLinkedSkill(copy_skill_id) / kSkillsPerRoot /
                 kJobsPerRace !=
             kCygnusRace ||
         target_job / kJobsPerRace != kCygnusRace;
}

character::AccountSkills MakeAccountSkills(
    const character::CharacterStat& stat,
    const std::span<const SkillRecord> own_records,
    const std::span<const db::AccountCharacter> account_characters,
    const std::span<const db::LinkedSkill> links) {
  character::AccountSkills out;
  for (const db::LinkedSkill& link : links) {
    const auto owner = std::ranges::find(
        account_characters, link.owner_character_id, &db::AccountCharacter::id);
    const int32_t copy = GetDuplicateOfOriginalSkill(link.original_skill_id);
    if (owner == account_characters.end() || copy == 0 ||
        HasRecord(own_records, copy) || HasRecord(out.records, copy)) {
      continue;
    }
    const int32_t level_up =
        link.original_skill_id == SkillIdValue(kZeroLinkOriginal)
            ? std::max(owner->zero_link_record - 1, 0)
            : GetLinkedSkillLevelup(owner->job, owner->sub_job, owner->level);
    // The client only tests the copy's record for presence
    out.records.push_back(SkillRecord{.skill_id = copy,
                                      .level = static_cast<int32_t>(owner->id),
                                      .master_level = 0,
                                      .date_expire = 0});
    out.linked_skill_level_ups.push_back(character::LinkedSkillLevelUp{
        .skill_id = copy, .level = static_cast<int16_t>(level_up)});
  }
  const db::AccountCharacter* best = nullptr;
  const db::AccountCharacter* best_cygnus = nullptr;
  for (const db::AccountCharacter& other : account_characters) {
    if (best == nullptr || other.level > best->level) {
      best = &other;
    }
    if (IsEmpressBlessingGiver(other) &&
        (best_cygnus == nullptr || other.level > best_cygnus->level)) {
      best_cygnus = &other;
    }
  }
  // SecondaryStat::SetFrom 0xD1F470 applies only the higher of the two levels
  const int32_t root = GetNoviceSkillRoot(stat.job) * kSkillsPerRoot;
  if (AddBlessing(own_records, root + kBlessingOfTheFairyIndex, best,
                  constants::kBlessingOfTheFairyLevelStep, out.records)) {
    out.linked_character = best->name;
  }
  if (AddBlessing(own_records, root + kEmpressBlessingIndex, best_cygnus,
                  constants::kEmpressBlessingLevelStep, out.records)) {
    out.top_cygnus_character = best_cygnus->name;
  }
  std::ranges::sort(out.records, {}, &SkillRecord::skill_id);
  std::ranges::sort(out.linked_skill_level_ups, {},
                    &character::LinkedSkillLevelUp::skill_id);
  return out;
}

RealEquipSkillBonus GetRealEquipSkillBonus(
    const stat::EquippedItems& real_equip) {
  const auto all_skill = [](const wz::ItemOptionLevelData* data) {
    return data != nullptr ? data->inc_allskill() : 0;
  };
  RealEquipSkillBonus bonus;
  for (const stat::EquippedItem& worn : real_equip.view()) {
    if (worn.cash || worn.equip == nullptr || worn.item == nullptr ||
        worn.part < inventory::kFirstEquipedPart ||
        worn.part > inventory::kLastEquipedPart) {
      continue;
    }
    const item::ItemSlotEquipOpt& option = worn.equip->option;
    if (worn.part == std::to_underlying(item::BodyPart::kWeapon) &&
        option.soul_option != 0) {
      const wz::ItemSkillOption* soul =
          wz::ItemOptionInfo::Get().GetItemSkillOption(option.soul_option_id);
      bonus.soul_skill = soul != nullptr ? soul->skill_id : 0;
    }
    const stat::EquippedItemOptions& options = worn.options;
    if (worn.equip->IsReleased() || worn.equip->IsAdditionalReleased()) {
      bonus.all_skill += all_skill(options.soul);
      for (size_t line = options.first_line; line < options.last_line; ++line) {
        bonus.all_skill += all_skill(options.lines[line]);
        AddDecentLevel(
            GetPotentialDecentSkill(worn.equip->GetPotentialOption(line)),
            options.lines[line], bonus);
      }
    }
    for (size_t socket = 0; socket < options.sockets.size(); ++socket) {
      const wz::ItemOptionLevelData* data = options.sockets.at(socket);
      bonus.all_skill += all_skill(data);
      AddDecentLevel(
          GetNebuliteDecentSkill(worn.equip->option.sockets.at(socket)), data,
          bonus);
    }
    AddGrowthAbility(item::GetLevelAbilityInfo(*worn.equip),
                     bonus.growth_abilities, bonus.growth_ability_count);
    AddGrowthAbility(item::GetFixLevelAbilityInfo(*worn.equip),
                     bonus.fix_level_abilities, bonus.fix_level_ability_count);
    AddEpicSkills(*worn.item, bonus);
  }
  for (const stat::NonBpEquippedItem& non_bp : real_equip.non_bp()) {
    if (!non_bp.real || non_bp.worn.equip == nullptr) {
      continue;
    }
    if (!IsSkippedGrowthArray(non_bp.array)) {
      AddGrowthAbility(item::GetLevelAbilityInfo(*non_bp.worn.equip),
                       bonus.growth_abilities, bonus.growth_ability_count);
      if (non_bp.worn.item != nullptr) {
        AddEpicSkills(*non_bp.worn.item, bonus);
      }
    }
    if (!IsSkippedFixLevelArray(non_bp.array)) {
      AddGrowthAbility(item::GetFixLevelAbilityInfo(*non_bp.worn.equip),
                       bonus.fix_level_abilities,
                       bonus.fix_level_ability_count);
    }
  }
  return bonus;
}

// CUserLocal::ValidateEquipmentSkill 0x1497790
void ValidateEquipmentSkill(const RealEquipSkillBonus& real_equip,
                            character::SkillLevelBonus& bonus) {
  bonus.record_ex2.clear();
  for (const wz::GrowthAbility* ability :
       real_equip.fix_level_abilities_view()) {
    for (const wz::GrowthSkill& skill : ability->equipment_skills) {
      KeepHigherValue(bonus.record_ex2, skill.skill_id, skill.level);
    }
  }
}

void BuildSkillLevelBonus(const CharacterData& character,
                          const RealEquipSkillBonus& real_equip,
                          const stat::EquippedSetItems& sets,
                          const stat::TemporaryStats& temporary,
                          character::SkillLevelBonus& out) {
  out.Clear();
  // Item, set and Combat Orders bonuses share one learned gate, so one pass
  const int32_t learned_bonus =
      real_equip.all_skill + stat::GetSetItemAllSkillBonus(sets);
  const int32_t combat_orders =
      temporary.GetValue(CharacterTemporaryStat::kCombatOrders);
  const int32_t combat_orders_bonus = std::max(combat_orders, 0);
  if (learned_bonus != 0 || combat_orders_bonus != 0) {
    for (const std::span<const SkillRecord> records :
         {character.skill_records(), character.account_skill_records()}) {
      for (const SkillRecord& record : records) {
        const int32_t skill_id = record.skill_id;
        if (!IsSkillRecordMeanSkillLevel(skill_id) ||
            job::IsBeginnerJob(GetSkillRoot(skill_id))) {
          continue;
        }
        const SkillLevel level = GetSkillLevel(character, skill_id);
        if (level.level == 0 || level.entry == nullptr) {
          continue;
        }
        const int32_t value =
            learned_bonus + (skill_id != SkillIdValue(kCombatOrdersSkill)
                                 ? combat_orders_bonus
                                 : 0);
        if (value != 0) {
          AddValue(out.record_ex, skill_id, value);
        }
      }
    }
  }
  const int32_t soul = real_equip.soul_skill;
  if (soul != 0 &&
      (ParseLeadingInt(character.GetQuestEx(
           constants::kSoulSkillQuest, constants::kSoulSkillKey)) == soul ||
       ParseLeadingInt(character.GetQuestEx(constants::kSoulSkillQuest,
                                            constants::kSoulSkillSecondKey)) ==
           soul) &&
      character.GetSkillRecord(soul) != nullptr &&
      GetSkillLevel(character, soul).level > 0) {
    AddValue(out.record_ex, soul, kSoulSkillLevelBonus);
  }
  // CUserLocal::ValidateSkillBonus 0x14CF8F0: epic levels with no learned check
  for (const EpicItemSkill& epic : real_equip.epic_skills_view()) {
    AddValue(out.record_ex, epic.skill_id, epic.level);
  }
  // ValidateSkillBonus 0x14CF8F0 at 0x14D0129: growth Skill rows the same way
  for (const wz::GrowthAbility* ability : real_equip.growth_abilities_view()) {
    for (const wz::GrowthSkill& skill : ability->skills) {
      AddValue(out.record_ex, skill.skill_id, skill.level);
    }
  }
  ValidateEquipmentSkill(real_equip, out);
  out.combat_orders = combat_orders;
  out.skill_level_bonus =
      temporary.GetValue(CharacterTemporaryStat::kIndieAllSkill);
  const wz::SkillEntry* ability =
      wz::SkillInfo::Get().GetSkill(SkillIdValue(kPassiveLevelAbility));
  if (ability == nullptr) {
    return;
  }
  for (const character::CharacterPotentialSkill& potential :
       character.records().character_potential_skills) {
    if (potential.skill_id != SkillIdValue(kPassiveLevelAbility)) {
      continue;
    }
    int32_t level = std::min(static_cast<int32_t>(potential.skill_level),
                             ability->max_level());
    if (level < 1 || level > ability->level_count()) {
      level = 1;
    }
    AddValue(out.passive, SkillIdValue(kPassiveLevelAbility),
             ability->GetLevelData(level).passive_plus());
  }
}

}  // namespace lonems::game::skill
