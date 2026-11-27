#include "game/skill/skill.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/level.h"
#include "game/character/new_character.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field_state.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/skill/instance_table.h"
#include "game/skill/item_skill/item_skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using job::Job;
using job::JobId;
using job::JobRace;

// is_heros_will_skill 0xC69590 compares against exactly these ids
constexpr auto kHeroWillSkills = std::to_array<int32_t>(
    {1121011,  1221012,  1321010,  2121008,  2221008,  2321009,  3121009,
     3221008,  4121009,  4221008,  4341008,  5121008,  5221010,  5321006,
     5721002,  21121008, 22171004, 23121008, 24121009, 25121211, 27121010,
     32121008, 33121008, 35121008, 36121009, 41121004, 42121007, 61121015,
     61121220, 65121010, 110001512});

// The Skill.wz text of each: applies to any Explorer class within the party
constexpr auto kExplorerPartySkills = std::to_array<SkillId>({
    SkillId::kHeroEpicAdventure,
    SkillId::kPaladinEpicAdventure,
    SkillId::kDarkKnightEpicAdventure,
    SkillId::kArchmageFirePoisonEpicAdventure,
    SkillId::kArchmageThunderColdEpicAdventure,
    SkillId::kBishopEpicAdventure,
    SkillId::kBowMasterEpicAdventure,
    SkillId::kCrossbowMasterEpicAdventure,
    SkillId::kNightLordEpicAdventure,
    SkillId::kShadowerEpicAdventure,
    SkillId::kDual5EpicAdventure,
    SkillId::kViperEpicAdventure,
    SkillId::kCaptainEpicAdventure,
    SkillId::kCannonShooter4EpicAdventure,
    SkillId::kJett4EpicAdventure,
});

// The Skill.wz text of each: applies only to hero classes within the party
constexpr auto kHeroPartySkills = std::to_array<SkillId>({
    SkillId::kAran4HeroicMemories,
    SkillId::kEvan9HeroicMemories,
    SkillId::kMercedes4HeroicMemories,
    SkillId::kLuminous4HeroicMemories,
});

// The Skill.wz text of each: applies to any Resistance member of the party
constexpr auto kResistancePartySkills = std::to_array<SkillId>({
    SkillId::kDSlayer4ForLiberty,
    SkillId::kDAvenger4ForLiberty,
    SkillId::kBMage4ForLiberty,
    SkillId::kWildHunter4ForLiberty,
    SkillId::kMechanic4ForLiberty,
});

// 41121053 and 42121053: the party copy goes to Sengoku members only
constexpr auto kSengokuPartySkills = std::to_array<SkillId>({
    SkillId::kHayato4PrincessVow,
    SkillId::kKanna4PrincessVow,
});

// Glory of the Guardians' text: the party copy goes to Cygnus Knights only
constexpr auto kCygnusPartySkills = std::to_array<SkillId>({
    SkillId::kSoulFighter4GloryOfTheGuardians,
    SkillId::kFlameWizard4GloryOfTheGuardians,
    SkillId::kWindBreaker4GloryOfTheGuardians,
    SkillId::kNightWalker4GloryOfTheGuardians,
    SkillId::kStriker4GloryOfTheGuardians,
});

// DoActiveSkill 0x154D7C0 lets these past Seal and Stun beside Hero's Will
constexpr std::array kSealExemptSkills = {SkillId::kSniperPainKiller,
                                          SkillId::kCommonCleansingRing};

// is_able_notweapon_skill 0xC6E600 compares against these ids
constexpr auto kNotWeaponSkills =
    std::to_array<int32_t>({4321002, 80001242, 80001279, 80001332, 80001387,
                            80001408, 80001587, 80001629});
// is_able_notweapon_skill 0xC6E600 also takes every skill of this root
constexpr int32_t kNotWeaponSkillRoot = 9500;

// IsSkillVisible 0xCD6350 hides these from an is_dual_job_born character
constexpr std::array kThiefOnlyRogueSkills = {
    SkillId::kRogueNimbleBody, SkillId::kRogueHaste,
    SkillId::kRogueFlashJump1014, SkillId::kRogueDoubleStab,
    SkillId::kRogueLuckySeven};
// IsSkillVisible 0xCD6350 hides these from every other character
constexpr std::array kDualBladeOnlyRogueSkills = {SkillId::kRogueSideStep,
                                                  SkillId::kRogueFlashJump1011,
                                                  SkillId::kRogueBanditSlash};

constexpr uint64_t WeaponBit(const item::WeaponType type) {
  return uint64_t{1} << std::to_underlying(type);
}
constexpr uint64_t kWandOrStaff =
    WeaponBit(item::WeaponType::kWand) | WeaponBit(item::WeaponType::kStaff);
constexpr uint64_t kWarriorWeapons =
    WeaponBit(item::WeaponType::kOhSword) |
    WeaponBit(item::WeaponType::kOhAxe) | WeaponBit(item::WeaponType::kOhMace) |
    WeaponBit(item::WeaponType::kThSword) |
    WeaponBit(item::WeaponType::kThAxe) | WeaponBit(item::WeaponType::kThMace) |
    WeaponBit(item::WeaponType::kSpear) | WeaponBit(item::WeaponType::kPolearm);
constexpr uint64_t kGunBit = WeaponBit(item::WeaponType::kGun);
constexpr uint64_t kBowBit = WeaponBit(item::WeaponType::kBow);
constexpr uint64_t kThrowingGloveBit =
    WeaponBit(item::WeaponType::kThrowingGlove);
constexpr uint64_t kKnuckleBit = WeaponBit(item::WeaponType::kKnuckle);
constexpr uint64_t kPolearmBit = WeaponBit(item::WeaponType::kPolearm);
constexpr uint64_t kStaffBit = WeaponBit(item::WeaponType::kStaff);
constexpr uint64_t kKatanaBit = WeaponBit(item::WeaponType::kKatana);
constexpr uint64_t kFanBit = WeaponBit(item::WeaponType::kFan);
// A weapon type id past the mask's width is never a skill's weapon
constexpr int32_t kWeaponBitCount = 64;

// One id range IsCorrectWeaponType 0xCD9680 checks before the Skill.wz list
struct SkillWeaponRule {
  int32_t first;
  int32_t last;
  uint64_t weapons;
};
constexpr auto kSkillWeaponRules = std::to_array<SkillWeaponRule>({
    {.first = 1075, .last = 1075, .weapons = kWarriorWeapons},
    {.first = 1076, .last = 1076, .weapons = kWandOrStaff},
    {.first = 5081023, .last = 5081023, .weapons = kGunBit},
    {.first = 12101004, .last = 12101006, .weapons = kWandOrStaff},
    {.first = 12111005, .last = 12111006, .weapons = kWandOrStaff},
    {.first = 13101023, .last = 13101023, .weapons = kBowBit},
    {.first = 14101002, .last = 14101002, .weapons = kThrowingGloveBit},
    {.first = 14101022, .last = 14101022, .weapons = kThrowingGloveBit},
    {.first = 15101022, .last = 15101022, .weapons = kKnuckleBit},
    {.first = 21001003, .last = 21001003, .weapons = kPolearmBit},
    {.first = 22001001, .last = 22001001, .weapons = kWandOrStaff},
    {.first = 22101000, .last = 22101000, .weapons = kWandOrStaff},
    {.first = 22111000, .last = 22111000, .weapons = kWandOrStaff},
    {.first = 22121000, .last = 22121000, .weapons = kWandOrStaff},
    {.first = 22131000, .last = 22131002, .weapons = kWandOrStaff},
    {.first = 22141001, .last = 22141002, .weapons = kWandOrStaff},
    {.first = 22150004, .last = 22150004, .weapons = kWandOrStaff},
    {.first = 22151001, .last = 22151003, .weapons = kWandOrStaff},
    {.first = 22161001, .last = 22161003, .weapons = kWandOrStaff},
    {.first = 22171000, .last = 22171000, .weapons = kWandOrStaff},
    {.first = 22171002, .last = 22171003, .weapons = kWandOrStaff},
    {.first = 22181000, .last = 22181003, .weapons = kWandOrStaff},
    {.first = 32101005, .last = 32101005, .weapons = kStaffBit},
    {.first = 35101006, .last = 35101006, .weapons = kGunBit},
    {.first = 40021186, .last = 40021186, .weapons = kFanBit},
    {.first = 41101005, .last = 41101005, .weapons = kKatanaBit},
    {.first = 42001001, .last = 42001001, .weapons = kFanBit},
    {.first = 42101000, .last = 42101000, .weapons = kFanBit},
    {.first = 42101003, .last = 42101003, .weapons = kFanBit},
    {.first = 42111001, .last = 42111001, .weapons = kFanBit},
    {.first = 42120003, .last = 42120003, .weapons = kFanBit},
    {.first = 42121000, .last = 42121002, .weapons = kFanBit},
    {.first = 42121004, .last = 42121004, .weapons = kFanBit},
});

// The list entry, the skill that replaces it once learned, and its prop hyper
struct FinalAttackUpgrade {
  SkillId skill;
  SkillId upgrade;
  std::optional<SkillId> prop_hyper;
};
constexpr std::array kFinalAttackUpgrades = {
    FinalAttackUpgrade{.skill = SkillId::kMercedes2FinalAttackDualBowguns,
                       .upgrade = SkillId::kMercedes4AdvancedFinalAttack,
                       .prop_hyper = std::nullopt},
    FinalAttackUpgrade{
        .skill = SkillId::kFighterFinalAttack,
        .upgrade = SkillId::kHeroAdvancedFinalAttack,
        .prop_hyper = SkillId::kHeroAdvancedFinalAttackOpportunity},
    // 0x14F4370 compares 3120008 with 3100001, Skill.wz gives it no hyper
    FinalAttackUpgrade{.skill = SkillId::kHunterFinalAttackBow,
                       .upgrade = SkillId::kBowMasterAdvancedFinalAttack,
                       .prop_hyper = std::nullopt},
    // No client code names 21120012, Skill.wz gives it no hyper
    FinalAttackUpgrade{.skill = SkillId::kAran2FinalAttack,
                       .upgrade = SkillId::kAran4AdvancedFinalAttack,
                       .prop_hyper = std::nullopt},
    // Skill.wz lists only 33100009, is_final_attack_shoot 0xC6D341 both
    FinalAttackUpgrade{.skill = SkillId::kWildHunter2FinalAttack,
                       .upgrade = SkillId::kWildHunter4AdvancedFinalAttack,
                       .prop_hyper = std::nullopt},
    // No client code turns 51100002 into 51120002, LP 672 names the upgrade
    FinalAttackUpgrade{.skill = SkillId::kMichael2FinalAttack,
                       .upgrade = SkillId::kMichael4AdvancedFinalAttack,
                       .prop_hyper = std::nullopt},
    // 31220007 is its own final attack, and only 31220045 raises its prop
    FinalAttackUpgrade{.skill = SkillId::kDAvenger4InfernalExceed,
                       .upgrade = SkillId::kDAvenger4InfernalExceed,
                       .prop_hyper = SkillId::kDAvenger4ExceedOpportunity},
};

// get_final_attack_during_cooltime_skill 0xC6D370 / 0xC6D350 by job
struct CooltimeFinalAttack {
  job::Job job;
  SkillId cooltime_skill;
  SkillId final_attack;
};
constexpr std::array kCooltimeFinalAttacks = {
    CooltimeFinalAttack{
        .job = job::Job::kArchmageFirePoison,
        .cooltime_skill = SkillId::kArchmageFirePoisonMeteorShower1007,
        .final_attack = SkillId::kArchmageFirePoisonMeteorShower13},
    CooltimeFinalAttack{
        .job = job::Job::kArchmageThunderCold,
        .cooltime_skill = SkillId::kArchmageThunderColdBlizzard1007,
        .final_attack = SkillId::kArchmageThunderColdBlizzard14},
    CooltimeFinalAttack{.job = job::Job::kBMage4,
                        .cooltime_skill = SkillId::kBMage4DarkGenesis,
                        .final_attack = SkillId::kUnknownBMage4Skill1011},
};

// is_teleport_mastery_skill 0xC6B8F0. 0x1E9F9A2 is the sixth, 32111010
constexpr auto kTeleportMasterySkills = std::to_array<int32_t>({
    SkillIdValue(SkillId::kMageFirePoisonTeleportMastery),
    SkillIdValue(SkillId::kMageThunderColdTeleportMastery),
    SkillIdValue(SkillId::kPriestTeleportMastery),
    SkillIdValue(SkillId::kFlameWizard3TeleportMastery),
    SkillIdValue(SkillId::kEvan8TeleportMastery),
    32111010,
});

// CUserLocal::TryRegisterTeleport 0x14D2F22 tries these in this order
constexpr auto kTeleportMasteryLookupOrder = std::to_array<int32_t>({
    SkillIdValue(SkillId::kMageFirePoisonTeleportMastery),
    SkillIdValue(SkillId::kMageThunderColdTeleportMastery),
    SkillIdValue(SkillId::kPriestTeleportMastery),
    SkillIdValue(SkillId::kEvan8TeleportMastery),
    SkillIdValue(SkillId::kFlameWizard3TeleportMastery),
});

// is_distortion_field_skill 0xC6C690 lists it, Skill.wz has no entry
constexpr int32_t kUnknownDistortionFieldSkill33121012 = 33121012;

// is_affectedarea_repeat_attack 0xC71FA0, is_distortion_field_skill 0xC6C690
constexpr auto kAreaDotSkills = std::to_array<int32_t>({
    SkillIdValue(SkillId::kWizardFirePoisonIgnite),
    SkillIdValue(SkillId::kWizardThunderColdChillingStep),
    SkillIdValue(SkillId::kPhantom4RoseCarteFinale),
    SkillIdValue(SkillId::kPhantom4CarteRoseFinale),
    SkillIdValue(SkillId::kKaiser4InfernoBreathTile),
    SkillIdValue(SkillId::kKaiser4InfernoBreath1105),
    SkillIdValue(SkillId::kKaiser4InfernoBreath1222),
    SkillIdValue(SkillId::kZero4AdvancedEarthBreak),
    SkillIdValue(SkillId::kZero4MegaGroundbreakerElectricField),
    SkillIdValue(SkillId::kZero4SevereStormBreakShockField),
    SkillIdValue(SkillId::kBeastTamerMajesticTrumpet),
    SkillIdValue(SkillId::kBeastTamer2ThunderTrail),
    SkillIdValue(SkillId::kWildHunter3HuntingAssistantUnit),
    kUnknownDistortionFieldSkill33121012,
    SkillIdValue(SkillId::kWildHunter4DrillSalvo),
    SkillIdValue(SkillId::kMechanic4DistortionBomb),
});

// is_distortion_field_skill 0xC6C690 compares against exactly these ids
constexpr auto kDistortionFieldSkills = std::to_array<int32_t>({
    SkillIdValue(SkillId::kWildHunter3HuntingAssistantUnit),
    kUnknownDistortionFieldSkill33121012,
    SkillIdValue(SkillId::kWildHunter4DrillSalvo),
    SkillIdValue(SkillId::kMechanic4DistortionBomb),
});

constexpr std::array kSkillUsePointSkills = {
    SkillId::kPriestMysticDoor,      SkillId::kPriestHolyFountain,
    SkillId::kNightLordFrailtyCurse, SkillId::kShadowerSmokescreen,
    SkillId::kBeastTamer3EkaExpress, SkillId::kEvan8RecoveryAura,
    SkillId::kBMage4PartyShield,     SkillId::kMechanic2OpenPortalGx9,
    SkillId::kResHybrid4TemporalPod};

constexpr std::array kSkillUsePartyBitsSkills = {
    SkillId::kClericHeal, SkillId::kBishopAngelRay,
    SkillId::kBishopHeavenDoor1055, SkillId::kLuminous3RayOfRedemption,
    SkillId::kBeastTamer4MeowHeal, SkillId::kCommon2BlessingOfMercury};

constexpr std::array kSkillUseInnerTrailerSkills = {
    SkillId::kClericHeal, SkillId::kPriestDispel,
    SkillId::kBeastTamer4MeowCure, SkillId::kCommon2BlessingOfMercury};

constexpr std::array kSkillUseTickSkills = {
    SkillId::kArchmageThunderColdFreezingBreath};

constexpr std::array kPreparedSkills = {SkillId::kMageFirePoisonExplosion,
                                        SkillId::kDSlayer2ChaosLock};

// is_keydown_skill 0x6E7D20 compares against exactly these ids
constexpr auto kKeydownSkills = std::to_array<SkillId>({
    SkillId::kDragonKnightLaManchaSpear,
    SkillId::kArchmageThunderColdFreezingBreath,
    SkillId::kArchmageThunderColdLightningOrb,
    SkillId::kBishopBigBang,
    SkillId::kHunterCoveringFire,
    SkillId::kRangerArrowPlatter,
    SkillId::kBowMasterHurricane1020,
    SkillId::kDual5FinalCut,
    SkillId::kJettBlasterBarrage,
    SkillId::kJettTutorialSkill1010,
    SkillId::kCaptainRapidFire,
    SkillId::kCaptainBroadside,
    SkillId::kCannonShooter3MonkeyWave1002,
    SkillId::kJett2VoltBarrage,
    SkillId::kJett3FallingStars,
    SkillId::kJett4StarforceSalvo,
    SkillId::kJett4BackupBeatdown,
    SkillId::kSoulFighter4StyxCrossing1052,
    SkillId::kSoulFighter4StyxCrossing1055,
    SkillId::kFlameWizard4DragonBlaze1054,
    SkillId::kWindBreaker3SentientArrow,
    SkillId::kWindBreaker4SongOfHeaven,
    SkillId::kNightWalker3PoisonBomb,
    SkillId::kNightWalker4ShadowStitch,
    SkillId::kLuminousJrSpectralLight,
    SkillId::kMercedes4IshtarRing,
    SkillId::kPhantom4MilleAiguilles,
    SkillId::kPhantom4Tempest,
    SkillId::kHidden3SpiritFrenzy,
    SkillId::kHidden4SpiritIncarnation,
    SkillId::kLuminous2PressureVoid,
    SkillId::kLuminous3SpectralLight,
    SkillId::kResHybridJrBeamDance,
    SkillId::kDSlayerGrimScythe,
    SkillId::kDSlayer2SoulEater,
    SkillId::kDSlayer3CarrionBreath,
    SkillId::kDAvenger3VitalityVeil,
    SkillId::kBMage4TwisterSpin,
    SkillId::kWildHunter4WildArrowBlast1009,
    SkillId::kWildHunter4WildArrowBlast1114,
    SkillId::kWildHunter4WildArrowBlast1214,
    SkillId::kMechanic4HeavySalvoPlus,
    SkillId::kResHybrid2IonThrust,
    SkillId::kResHybrid4BeamDance,
    SkillId::kKanna4VanquisherCharm,
    SkillId::kABursterJrSoulBuster,
    SkillId::kABurster4SoulResonance,
    SkillId::kUnknownCommonSkill1389,
    SkillId::kUnknownCommonSkill1390,
    SkillId::kUnknownCommonSkill1391,
    SkillId::kUnknownCommonSkill1392,
    SkillId::kCommonAirshipLv1,
    SkillId::kUnknownCommonSkill1629,
    SkillId::kCommon2VanquisherCharm,
    SkillId::kEventFlyingBattleChairMount,
    SkillId::kZero3WheelWind,
    SkillId::kZero3AdvancedWheelWind,
    SkillId::kBeastTamerFishySlap,
    SkillId::kBeastTamer3FormationAttack,
    SkillId::kBeastTamer3TornadoFlight,
});
static_assert(std::ranges::is_sorted(kKeydownSkills));

// is_antirepeat_buff_skill 0xC6B9C0 compares against exactly these ids
constexpr auto kAntiRepeatBuffSkills = std::to_array<SkillId>({
    SkillId::kSwordmanIronBody,
    SkillId::kFighterRage,
    SkillId::kHeroMapleWarrior,
    SkillId::kHeroMagicCrash,
    SkillId::kHeroEpicAdventure,
    SkillId::kHeroCryValhalla,
    SkillId::kKnightHpRecovery,
    SkillId::kKnightThreaten,
    SkillId::kPaladinMapleWarrior,
    SkillId::kPaladinMagicCrash,
    SkillId::kPaladinSmiteShield,
    SkillId::kPaladinEpicAdventure,
    SkillId::kSpearmanIronWill,
    SkillId::kSpearmanHyperBody,
    SkillId::kDragonKnightCrossSurge,
    SkillId::kDarkKnightMapleWarrior,
    SkillId::kDarkKnightMagicCrash,
    SkillId::kDarkKnightSacrifice,
    SkillId::kDarkKnightEpicAdventure,
    SkillId::kWizardFirePoisonMeditation,
    SkillId::kArchmageFirePoisonMapleWarrior,
    SkillId::kArchmageFirePoisonEpicAdventure,
    SkillId::kArchmageFirePoisonInfernoAura,
    SkillId::kWizardThunderColdMeditation,
    SkillId::kArchmageThunderColdMapleWarrior,
    SkillId::kArchmageThunderColdEpicAdventure,
    SkillId::kClericBless,
    SkillId::kPriestDispel,
    SkillId::kPriestHolySymbol,
    SkillId::kBishopMapleWarrior,
    SkillId::kBishopAdvancedBlessing,
    SkillId::kBishopEpicAdventure,
    SkillId::kRangerRecklessHuntBow,
    SkillId::kBowMasterMapleWarrior,
    SkillId::kBowMasterSharpEyes,
    SkillId::kBowMasterEpicAdventure,
    SkillId::kSniperRecklessHuntCrossbow,
    SkillId::kCrossbowMasterMapleWarrior,
    SkillId::kCrossbowMasterEpicAdventure,
    SkillId::kRogueDarkSight,
    SkillId::kRogueHaste,
    SkillId::kNightLordMapleWarrior,
    SkillId::kNightLordDarkHarmony,
    SkillId::kNightLordEpicAdventure,
    SkillId::kShadowerMapleWarrior,
    SkillId::kShadowerEpicAdventure,
    SkillId::kDual1SelfHaste,
    SkillId::kDual5MapleWarrior,
    SkillId::kDual5Thorns,
    SkillId::kDual5EpicAdventure,
    SkillId::kInfighterDarkClarity,
    SkillId::kBuccaneerRollOfTheDice,
    SkillId::kViperDoubleDown,
    SkillId::kViperMapleWarrior,
    SkillId::kViperSpeedInfusion,
    SkillId::kViperCrossbones,
    SkillId::kViperEpicAdventure,
    SkillId::kViperStimulatingConversation,
    SkillId::kValkyrieRollOfTheDice,
    SkillId::kValkyrieCrossCutBlast,
    SkillId::kCaptainDoubleDown,
    SkillId::kCaptainMapleWarrior,
    SkillId::kCaptainJollyRoger,
    SkillId::kCaptainEpicAdventure,
    SkillId::kCaptainWhalerPotion,
    SkillId::kCannonShooter2MonkeyMagic,
    SkillId::kCannonShooter3BarrelRoulette,
    SkillId::kCannonShooter3LuckOfTheDie,
    SkillId::kCannonShooter4DoubleDown,
    SkillId::kCannonShooter4MegaMonkeyMagic,
    SkillId::kCannonShooter4MapleWarrior,
    SkillId::kCannonShooter4EpicAdventure,
    SkillId::kJett2BountyChaser,
    SkillId::kJett3SlipstreamSuit,
    SkillId::kJett4MapleWarrior,
    SkillId::kJett4EpicAdventure,
    SkillId::kJett4BionicMaximizer,
    SkillId::kSoulFighterHandOfLight,
    SkillId::kSoulFighterSoulElement,
    SkillId::kSoulFighter2FallingMoon,
    SkillId::kSoulFighter2DivineHand,
    SkillId::kSoulFighter3RisingSun,
    SkillId::kSoulFighter3TrueSight,
    SkillId::kSoulFighter3SoulOfTheGuardian,
    SkillId::kSoulFighter4CallOfCygnus,
    SkillId::kSoulFighter4EquinoxCycle,
    SkillId::kSoulFighter4GloryOfTheGuardians,
    SkillId::kSoulFighter4SoulForge,
    SkillId::kFlameWizard2Meditation,
    SkillId::kFlameWizard2Slow,
    SkillId::kFlameWizard4CallOfCygnus,
    SkillId::kFlameWizard4GloryOfTheGuardians,
    SkillId::kWindBreakerStormElemental,
    SkillId::kWindBreaker2SylvanAid,
    SkillId::kWindBreaker4CallOfCygnus,
    SkillId::kWindBreaker4TouchOfTheWind,
    SkillId::kWindBreaker4SharpEyes,
    SkillId::kWindBreaker4GloryOfTheGuardians,
    SkillId::kNightWalkerDarkSight1003,
    SkillId::kNightWalkerHaste1007,
    SkillId::kNightWalkerHaste1022,
    SkillId::kNightWalkerDarkSight1023,
    SkillId::kNightWalker4CallOfCygnus,
    SkillId::kNightWalker4GloryOfTheGuardians,
    SkillId::kStrikerLightningElemental,
    SkillId::kStriker3Seawall,
    SkillId::kStriker3Ironclad,
    SkillId::kStriker4CallOfCygnus,
    SkillId::kStriker4SpeedInfusion,
    SkillId::kStriker4GloryOfTheGuardians,
    SkillId::kPhantomJrJudgmentDraw1209,
    SkillId::kPhantomJrJudgmentDraw1210,
    SkillId::kAran3MahaBlessing,
    SkillId::kAran4MapleWarrior,
    SkillId::kAran4HeroicMemories,
    SkillId::kAran4UnlimitedCombo,
    SkillId::kEvan8OnyxShroud,
    SkillId::kEvan9MapleWarrior,
    SkillId::kEvan9HeroicMemories,
    SkillId::kEvan9FrenziedSoul,
    SkillId::kEvan10BlessingOfTheOnyx,
    SkillId::kMercedes3IgnisRoar,
    SkillId::kMercedes4AncientWarding,
    SkillId::kMercedes4MapleWarrior,
    SkillId::kMercedes4HeroicMemories,
    SkillId::kMercedes4ElvishBlessing,
    SkillId::kPhantom3BadLuckWard,
    SkillId::kPhantom4PriereDAria,
    SkillId::kPhantom4VolDAme,
    SkillId::kPhantom4MapleWarrior,
    SkillId::kPhantom4HeroicMemories,
    SkillId::kPhantom4FinalJudgmentDraw,
    SkillId::kHidden4MapleWarrior,
    SkillId::kHidden4HeroicMemories,
    SkillId::kLuminousManaWell,
    SkillId::kLuminous3DuskGuard,
    SkillId::kLuminous3PhoticMeditation,
    SkillId::kLuminous4ArcanePitch,
    SkillId::kLuminous4MapleWarrior,
    SkillId::kLuminous4HeroicMemories,
    SkillId::kLuminous4Equalize,
    SkillId::kDAvengerOverloadRelease,
    SkillId::kDSlayer3BlackHeartedStrength,
    SkillId::kDSlayer4DemonCry,
    SkillId::kDSlayer4MapleWarrior,
    SkillId::kDSlayer4DarkMetamorphosis,
    SkillId::kDSlayer4ForLiberty,
    SkillId::kDAvenger3WardEvil,
    SkillId::kDAvenger3DiabolicRecovery,
    SkillId::kDAvenger4OverwhelmingPower,
    SkillId::kDAvenger4MapleWarrior,
    SkillId::kDAvenger4ForLiberty,
    SkillId::kDAvenger4ForbiddenContract,
    SkillId::kBMage4MapleWarrior,
    SkillId::kBMage4ForLiberty,
    SkillId::kWildHunter4MapleWarrior,
    SkillId::kWildHunter4ForLiberty,
    SkillId::kMechanic3RollOfTheDice,
    SkillId::kMechanic4DoubleDown,
    SkillId::kMechanic4ForLiberty,
    SkillId::kResHybrid4MapleWarrior,
    SkillId::kResHybrid4EntanglingLash,
    SkillId::kResHybrid4AmaranthGenerator,
    SkillId::kUnknownHayatoJrSkill1186,
    SkillId::kHayato2MilitaryMight,
    SkillId::kHayato3BattoujutsuSoul,
    SkillId::kHayato4IronSkin,
    SkillId::kHayato4AkatsukiHero,
    SkillId::kHayato4PrincessVow,
    SkillId::kHayato4GodOfBlades,
    SkillId::kKanna4DawnWarriorMapleWarrior,
    SkillId::kKanna4PrincessVow,
    SkillId::kKanna4BlackheartedCurse,
    SkillId::kMichael2Rage,
    SkillId::kMichael3EnduringSpirit,
    SkillId::kMichael3MagicCrash,
    SkillId::kMichael4MapleWarrior,
    SkillId::kMichael4QueenOfTomorrow,
    SkillId::kMichael4SacredCube,
    SkillId::kKaiser2TempestBlades,
    SkillId::kKaiser3TempestBladesTransfiguration,
    SkillId::kKaiser3DragonSlashTransfiguration,
    SkillId::kKaiser3FinalForm,
    SkillId::kKaiser4AdvancedTempestBlades,
    SkillId::kKaiser4NovaWarrior,
    SkillId::kKaiser4AdvancedTempestBladesTransfiguration,
    SkillId::kABurster3DragonWhistle,
    SkillId::kABurster3SoulSeeker1100,
    SkillId::kABurster4StarGazer,
    SkillId::kABurster4NovaWarrior,
    SkillId::kABurster4FinalContract,
    SkillId::kABurster4PrettyExaltation,
    SkillId::kCommon2MilitaryMight,
    SkillId::kZeroJrRhinneProtection,
    SkillId::kBeastTamerJrMapleGuardian,
    SkillId::kBeastTamer4MeowCard,
    SkillId::kBeastTamer4MeowCure,
    SkillId::kBeastTamer4TeamRoar,
});
static_assert(std::ranges::is_sorted(kAntiRepeatBuffSkills));

// CUserLocal::DoActiveSkill 0x154B2B0 gives these to DoActiveSkill_StatChange
// 0x1547090 with flag 2, which makes it call FindParty 0x1531470
constexpr auto kPartyStatChangeSkills = std::to_array<SkillId>({
    SkillId::kFighterRage,
    SkillId::kHeroMapleWarrior,
    SkillId::kHeroEpicAdventure,
    SkillId::kKnightCombatOrders,
    SkillId::kPaladinMapleWarrior,
    SkillId::kPaladinGuardian,
    SkillId::kPaladinEpicAdventure,
    SkillId::kSpearmanIronWill,
    SkillId::kSpearmanHyperBody,
    SkillId::kDarkKnightMapleWarrior,
    SkillId::kDarkKnightEpicAdventure,
    SkillId::kWizardFirePoisonMeditation,
    SkillId::kArchmageFirePoisonMapleWarrior,
    SkillId::kArchmageFirePoisonEpicAdventure,
    SkillId::kWizardThunderColdMeditation,
    SkillId::kArchmageThunderColdMapleWarrior,
    SkillId::kArchmageThunderColdEpicAdventure,
    SkillId::kClericBless,
    SkillId::kPriestDispel,
    SkillId::kPriestHolySymbol,
    SkillId::kPriestHolyMagicShell,
    SkillId::kBishopMapleWarrior,
    SkillId::kBishopAdvancedBlessing,
    SkillId::kBishopResurrection,
    SkillId::kBishopEpicAdventure,
    SkillId::kBowMasterMapleWarrior,
    SkillId::kBowMasterSharpEyes,
    SkillId::kBowMasterEpicAdventure,
    SkillId::kCrossbowMasterMapleWarrior,
    SkillId::kCrossbowMasterSharpEyes,
    SkillId::kCrossbowMasterEpicAdventure,
    SkillId::kRogueHaste,
    SkillId::kNightLordMapleWarrior,
    SkillId::kNightLordEpicAdventure,
    SkillId::kShadowerMapleWarrior,
    SkillId::kShadowerEpicAdventure,
    SkillId::kDual5MapleWarrior,
    SkillId::kDual5EpicAdventure,
    SkillId::kViperMapleWarrior,
    SkillId::kViperSpeedInfusion,
    SkillId::kViperTimeLeap,
    SkillId::kViperEpicAdventure,
    SkillId::kCaptainMapleWarrior,
    SkillId::kCaptainEpicAdventure,
    SkillId::kCannonShooter2MonkeyMagic,
    SkillId::kCannonShooter4MegaMonkeyMagic,
    SkillId::kCannonShooter4MapleWarrior,
    SkillId::kCannonShooter4EpicAdventure,
    SkillId::kJett4MapleWarrior,
    SkillId::kJett4EpicAdventure,
    SkillId::kSoulFighter4CallOfCygnus,
    SkillId::kSoulFighter4GloryOfTheGuardians,
    SkillId::kFlameWizard2Meditation,
    SkillId::kFlameWizard4CallOfCygnus,
    SkillId::kFlameWizard4GloryOfTheGuardians,
    SkillId::kWindBreaker4CallOfCygnus,
    SkillId::kWindBreaker4SharpEyes,
    SkillId::kWindBreaker4GloryOfTheGuardians,
    SkillId::kNightWalkerHaste1007,
    SkillId::kNightWalkerHaste1022,
    SkillId::kNightWalker4CallOfCygnus,
    SkillId::kNightWalker4GloryOfTheGuardians,
    SkillId::kStriker4CallOfCygnus,
    SkillId::kStriker4SpeedInfusion,
    SkillId::kStriker4GloryOfTheGuardians,
    SkillId::kAran3MahaBlessing,
    SkillId::kAran4MapleWarrior,
    SkillId::kAran4ComboBarrier,
    SkillId::kAran4HeroicMemories,
    SkillId::kEvan5MagicShield,
    SkillId::kEvan7MagicResistance,
    SkillId::kEvan8OnyxShroud,
    SkillId::kEvan9MapleWarrior,
    SkillId::kEvan9HeroicMemories,
    SkillId::kEvan9FrenziedSoul,
    SkillId::kEvan10BlessingOfTheOnyx,
    SkillId::kEvan10SoulStone,
    SkillId::kMercedes4MapleWarrior,
    SkillId::kMercedes4HeroicMemories,
    SkillId::kPhantom4MapleWarrior,
    SkillId::kPhantom4HeroicMemories,
    SkillId::kHidden4MapleWarrior,
    SkillId::kHidden4HeroicMemories,
    SkillId::kLuminous3PhoticMeditation,
    SkillId::kLuminous4MapleWarrior,
    SkillId::kLuminous4HeroicMemories,
    SkillId::kDSlayer4MapleWarrior,
    SkillId::kDSlayer4ForLiberty,
    SkillId::kDAvenger4MapleWarrior,
    SkillId::kDAvenger4ForLiberty,
    SkillId::kBMage4MapleWarrior,
    SkillId::kBMage4ForLiberty,
    SkillId::kWildHunter2CallOfTheWild,
    SkillId::kWildHunter4SharpEyes,
    SkillId::kWildHunter4MapleWarrior,
    SkillId::kWildHunter4ForLiberty,
    SkillId::kMechanic4MapleWarrior,
    SkillId::kMechanic4ForLiberty,
    SkillId::kResHybrid4MapleWarrior,
    SkillId::kHayato4AkatsukiHero,
    SkillId::kHayato4PrincessVow,
    SkillId::kKanna4DawnWarriorMapleWarrior,
    SkillId::kKanna4PrincessVow,
    SkillId::kMichael2Rage,
    SkillId::kMichael4MapleWarrior,
    SkillId::kMichael4QueenOfTomorrow,
    SkillId::kKaiser4GrandArmor,
    SkillId::kKaiser4NovaWarrior,
    SkillId::kABurster4NovaWarrior,
    SkillId::kCommonAQueenlyFragrance,
    SkillId::kCommon2EmboldeningHornFlute,
    SkillId::kCommon2Vengeful,
    SkillId::kZeroJrRhinneProtection,
    SkillId::kBeastTamerJrMapleGuardian,
    SkillId::kBeastTamer3HawkFlock,
    SkillId::kBeastTamer3RazorBeak,
    SkillId::kBeastTamer3BirdEyeView,
    SkillId::kBeastTamer4MeowGoldCard,
    SkillId::kBeastTamer4MeowCard,
    SkillId::kBeastTamer4MeowCure,
    SkillId::kBeastTamer4MeowRevive,
    SkillId::kBeastTamer4TeamRoar,
});
static_assert(std::ranges::is_sorted(kPartyStatChangeSkills));

// CUserLocal::FindParty 0x1531470 picks dead members for these
constexpr auto kPartyReviveSkills = std::to_array<SkillId>({
    SkillId::kPaladinGuardian,
    SkillId::kBishopResurrection,
    SkillId::kGuildRiseMinions,
    SkillId::kBeastTamer4MeowRevive,
});
static_assert(std::ranges::is_sorted(kPartyReviveSkills));

// CUserLocal::DoActiveSkill 0x154B2B0 tests these at 0x154FD05 .. 0x1553A68
constexpr auto kFieldTransferSkills = std::to_array<SkillId>({
    SkillId::kNoviceReturnToSpaceship,
    SkillId::kNoviceMapleReturn,
    SkillId::kNoblesseImperialRecall,
    SkillId::kMercedesJrElvenBlessing,
    SkillId::kPhantomJrToTheSkies,
    SkillId::kCitizenSecretAssembly,
    SkillId::kResHybridJrPromessaEscape,
    SkillId::kABursterJrDayDreamer,
    SkillId::kCommonElvenBlessing,
    SkillId::kZeroJrTempleRecall,
    SkillId::kBeastTamerJrHomewardBound,
});
static_assert(std::ranges::is_sorted(kFieldTransferSkills));
// get_flashjump_skill_id 0xC71BB0 returns these, by job and vehicle
constexpr auto kFlashJumpSkills = std::to_array<SkillId>({
    SkillId::kSwordmanWarLeap,
    SkillId::kArcherDoubleJump8,
    SkillId::kRogueFlashJump1011,
    SkillId::kRogueFlashJump1014,
    SkillId::kJettSpaceWalk,
    SkillId::kGunslingerWings1011,
    SkillId::kNoblesseElementalShiftHighJump,
    SkillId::kFlameWizardFirewalk1027,
    SkillId::kUnknownMercedesJrSkill1181,
    SkillId::kAranCombatStep,
    SkillId::kMercedesGlideBlast,
    SkillId::kPhantomPhantomSwiftness,
    SkillId::kUnknownDSlayerJrSkill183,
    SkillId::kWildHunterDoubleJump,
    SkillId::kWildHunterGraviboots,
    SkillId::kResHybridPropulsionBurst,
    SkillId::kMichael1WeightlessHeart,
    SkillId::kKaiser1AirLift,
    SkillId::kABurster1FeatherHop,
    SkillId::kUnknownCommonSkill1143,
    SkillId::kCommonFlashJump,
    SkillId::kUnknownCommonSkill1416,
    SkillId::kBeastTamerJrGuardianLeap,
});
static_assert(std::ranges::is_sorted(kFlashJumpSkills));
// get_flashjump_skill_id 0xC71E0C: a novice root's ice knight double jump
constexpr int32_t kIceDoubleJumpSkillNumber = 1098;
// DoActiveSkill_FieldTransfer 0x1536F42: KMST FIELDOPT_PORTALSCROLLLIMIT
constexpr uint32_t kFieldOptPortalScrollLimit = 0x20;
// 0x1536F8F: KMST FIELDOPT_SPECIFICPORTALSCROLLLIMIT, for a named field
constexpr uint32_t kFieldOptSpecificPortalScrollLimit = 0x100;
// 0x1536F82: an x of 999999999 names no field and skips the 0x100 gate
constexpr int32_t kNoFieldTransferTarget = 999999999;

// get_novice_skill_point 0xC77820 adds the levels of these skills
constexpr auto kNoviceSkillPointSkills = std::to_array<SkillId>({
    SkillId::kNoviceThreeSnails,    SkillId::kNoviceRecovery,
    SkillId::kNoviceNimbleFeet,     SkillId::kNoblesseThreeSnails,
    SkillId::kNoblesseRecovery,     SkillId::kNoblesseNimbleFeet,
    SkillId::kLegendThreeSnails,    SkillId::kLegendRecovery,
    SkillId::kLegendAgileBody,      SkillId::kEvanJrThreeSnails,
    SkillId::kEvanJrRecover,        SkillId::kEvanJrNimbleFeet,
    SkillId::kCitizenCrystalThrow,  SkillId::kCitizenInfiltrate,
    SkillId::kCitizenPotionMastery, SkillId::kCitizenDeadlyCrits,
    SkillId::kMichael0ThreeSnails,  SkillId::kMichael0Recovery,
    SkillId::kMichael0NimbleFeet,
});
// get_novice_skill_point 0xC77BBA: level points stop at 10 for the resistance
constexpr int32_t kResistanceNoviceLevelCap = 10;
// get_novice_skill_point 0xC77BBA: and at 7 for everyone else
constexpr int32_t kNoviceLevelCap = 7;

// get_novice_skill_root 0x8BC8E0 checks these branches before job / 1000
struct NoviceSkillRoot {
  Job branch;
  Job root;
};
constexpr auto kNoviceSkillRoots = std::to_array<NoviceSkillRoot>({
    {.branch = Job::kEvan, .root = Job::kEvanJr},
    {.branch = Job::kMercedes, .root = Job::kMercedesJr},
    {.branch = Job::kPhantom, .root = Job::kPhantomJr},
    {.branch = Job::kDSlayer, .root = Job::kDSlayerJr},
    {.branch = Job::kMichael1, .root = Job::kMichael0},
    {.branch = Job::kLuminous, .root = Job::kLuminousJr},
    {.branch = Job::kABurster1, .root = Job::kABursterJr},
    {.branch = Job::kResHybrid, .root = Job::kResHybridJr},
    {.branch = Job::kHidden1, .root = Job::kHiddenJr},
    {.branch = Job::kHayato, .root = Job::kHayatoJr},
    {.branch = Job::kKanna, .root = Job::kKannaJr},
});

// get_novice_skill_from_race 0x4A1300 maps these two ids to Echo of Hero
constexpr auto kNoviceSkillFromRaceAliases = std::to_array<SkillId>({
    SkillId::kNoblesseHeroEcho,
    SkillId::kMichael0HeroEcho1215,
});
constexpr SkillId kNoviceSkillFromRaceAlias = SkillId::kNoviceEchoOfHero;
// get_novice_skill_from_race 0x4A1300 keeps the ids of these roots whole
constexpr auto kNoviceSkillFromRaceKeptRoots =
    std::to_array<int32_t>({8000, 8001});
// get_novice_skill_from_race 0x4A1300 keeps the ids in this range whole
constexpr SkillId kNoviceSkillFromRaceKeptFirst =
    SkillId::kBeastTamerJrModeCancel;
constexpr SkillId kNoviceSkillFromRaceKeptLast = SkillId::kBeastTamerJrCatMode;
// is_iceknight_skill 0xC70B80 compares the novice skill to these
constexpr auto kIceKnightNoviceSkills = std::to_array<SkillId>({
    SkillId::kNoviceFreezingAxe,
    SkillId::kNoviceIceSmash,
    SkillId::kNoviceIceTempest,
    SkillId::kNoviceIceChop,
    SkillId::kNoviceIceCurse,
    SkillId::kNoviceIceDoubleJump,
    SkillId::kNoviceIceKnight,
});
// is_pvp_race_effect_skill 0xC6B570 compares against exactly these ids
constexpr auto kPvpRaceEffectSkills = std::to_array<SkillId>({
    SkillId::kNoviceHiddenPotentialExplorer,
    SkillId::kNoblesseHiddenPotentialCygnusKnight,
    SkillId::kLegendHiddenPotentialHero,
    SkillId::kEvanJrHiddenPotentialHero,
    SkillId::kMercedesJrHiddenPotentialHero,
    SkillId::kPhantomJrHiddenPotentialHero,
    SkillId::kCitizenHiddenPotentialResistance,
    SkillId::kDSlayerJrHiddenPotentialResistance,
    SkillId::kBeastTamerJrHiddenPotentialHero,
});
// is_pvp_job_effect_skill 0xC6B5C0 compares against exactly these ids
constexpr auto kPvpJobEffectSkills = std::to_array<SkillId>({
    SkillId::kSwordmanGuardianArmor,    SkillId::kMagicianElementalWeakness,
    SkillId::kArcherNatureBalance,      SkillId::kRogueMagicTheft,
    SkillId::kPirateFortuneFavor,       SkillId::kCannonShooterFortuneFavor,
    SkillId::kSoulFighterGuardianArmor, SkillId::kFlameWizardElementalWeakness,
    SkillId::kWindBreakerNatureBalance, SkillId::kNightWalkerMagicTheft,
    SkillId::kStrikerFortuneFavor,      SkillId::kAranGuardianArmor,
    SkillId::kEvanElementalWeakness,    SkillId::kMercedesNatureBalance,
    SkillId::kUnknownPhantomSkill4,     SkillId::kDSlayerGuardianArmor,
    SkillId::kBMageElementalWeakness,   SkillId::kWildHunterNatureBalance,
    SkillId::kMechanicFortuneFavor,
});
static_assert(std::ranges::is_sorted(kPvpRaceEffectSkills));
static_assert(std::ranges::is_sorted(kPvpJobEffectSkills));
// GetSkillLevelUpState 0x16739A0 allows PvP effect skills at this mode level
constexpr uint8_t kPvpEffectSkillModeLevel = 6;

// check_skill_root 0xCD99E0: skill roots every job has
constexpr auto kCommonSkillRoots = std::to_array<int32_t>({8000, 8001});
// check_skill_root 0xCD99E0: roots every job has for a positive skill id
constexpr auto kCommonPositiveSkillRoots = std::to_array<int32_t>({9100, 9500});
// check_skill_root 0xCD99E0 compares the root's last digit to the job's
constexpr int32_t kSkillRootGradeModulo = 10;

using wz::SkillField;
using Cts = stat::CharacterTemporaryStat;

struct BuffField {
  SkillField field;
  Cts stat;
};
// The level data fields a plain stat buff sets, as DecodeForLocal places them
constexpr auto kBuffFields = std::to_array<BuffField>({
    {.field = SkillField::kPad, .stat = Cts::kPAD},
    {.field = SkillField::kPdd, .stat = Cts::kPDD},
    {.field = SkillField::kMad, .stat = Cts::kMAD},
    {.field = SkillField::kMdd, .stat = Cts::kMDD},
    {.field = SkillField::kAcc, .stat = Cts::kACC},
    {.field = SkillField::kEva, .stat = Cts::kEVA},
    {.field = SkillField::kSpeed, .stat = Cts::kSpeed},
    {.field = SkillField::kJump, .stat = Cts::kJump},
});
static_assert(kBuffFields.size() == kMaxBuffStats);
// Fields the generic path reads for cost, duration and range, not a stat
constexpr auto kBuffCostFields = std::to_array<SkillField>({
    SkillField::kMpCon,
    SkillField::kHpCon,
    SkillField::kTime,
    SkillField::kCooltime,
    SkillField::kLtX,
    SkillField::kLtY,
    SkillField::kRbX,
    SkillField::kRbY,
});

bool IsJob(const int32_t job, const Job value) { return job == JobId(value); }

bool IsBranchOrBeginner(const int32_t job, const Job branch,
                        const Job beginner) {
  return job::IsJobBranch(job, branch) || IsJob(job, beginner);
}

// get_novice_skill_point 0xC77820: jobs whose beginner skills cost nothing
bool HasNoNoviceSkillPoint(const int32_t job) {
  return IsBranchOrBeginner(job, Job::kMercedes, Job::kMercedesJr) ||
         IsBranchOrBeginner(job, Job::kDSlayer, Job::kDSlayerJr) ||
         IsBranchOrBeginner(job, Job::kPhantom, Job::kPhantomJr) ||
         IsBranchOrBeginner(job, Job::kLuminous, Job::kLuminousJr) ||
         job::IsKaiserJob(job) ||
         IsBranchOrBeginner(job, Job::kABurster1, Job::kABursterJr) ||
         job::IsXenonJob(job) || job::IsJobRace(job, JobRace::kCygnus) ||
         job::IsZeroJob(job) || job::IsJobRace(job, JobRace::kSengoku) ||
         job::IsBeastTamerJob(job) ||
         IsBranchOrBeginner(job, Job::kHidden1, Job::kHiddenJr);
}

// is_usable_hyperskill_job 0xC6F2A0: the job level it needs, Evan's apart
constexpr int32_t kHyperSkillJobLevel = 4;
constexpr int32_t kEvanHyperSkillJobLevel = 9;
// Skill.wz hyper 1 passive stat, 2 passive skill, 3 active
constexpr int32_t kHyperSkillTypes = 3;

// is_usable_hyperskill_job 0xC6F2A0, the jobs it tests by job / 100
constexpr auto kHyperSkillBranches = std::to_array<Job>({
    Job::kAran,
    Job::kEvan,
    Job::kMercedes,
    Job::kPhantom,
    Job::kHidden1,
    Job::kLuminous,
    Job::kDSlayer,
    Job::kBMage,
    Job::kWildHunter,
    Job::kMechanic,
    Job::kResHybrid,
    Job::kHayato,
    Job::kKanna,
    Job::kMichael1,
    Job::kBeastTamer,
});
// The jobs it tests by job / 10, the explorer 2nd to 4th jobs among them
constexpr auto kHyperSkillLines = std::to_array<Job>({
    Job::kFighter,
    Job::kPage,
    Job::kSpearman,
    Job::kWizardFirePoison,
    Job::kWizardThunderCold,
    Job::kCleric,
    Job::kHunter,
    Job::kCrossbowman,
    Job::kAssassin,
    Job::kThief,
    Job::kDual1,
    Job::kInfighter,
    Job::kGunslinger,
    Job::kCannonShooter2,
    Job::kJett2,
});
// The beginners it lists by id
constexpr auto kHyperSkillBeginners = std::to_array<Job>({
    Job::kLegend,
    Job::kEvanJr,
    Job::kMercedesJr,
    Job::kPhantomJr,
    Job::kLuminousJr,
    Job::kHiddenJr,
    Job::kCannonShooter,
    Job::kDSlayerJr,
    Job::kResHybridJr,
    Job::kHayatoJr,
    Job::kKannaJr,
    Job::kMichael0,
    Job::kJett,
    Job::kBeastTamerJr,
});

// SKILLENTRY+20, SKILLENTRY::IsFinalAttack 0xC6E930: never sends CP 145
constexpr int32_t kFinalAttackSkillType = 3;

// SendFinalAttackRequestPacket 0x141A903: the CTS whose n gates the entry
std::optional<Cts> GetFinalAttackGateStat(const int32_t skill_id) {
  if (skill_id == SkillIdValue(SkillId::kSoulFighter2FinalAttack)) {
    return Cts::kSoulMasterFinal;
  }
  if (skill_id == SkillIdValue(SkillId::kDual5BladeClone)) {
    return Cts::kWindBreakerFinal;
  }
  return std::nullopt;
}

// A non-hyper skill of a root some reqAmount skill sits in
struct ReqAmountEntry {
  int32_t root = 0;
  int32_t req_level = 0;
  int32_t skill_id = 0;
  bool invisible = false;
};

// GetSkillRootVisible 0xCD8C00 then ZSort 0xC7FA90 by req level, ties by id
const std::vector<ReqAmountEntry>& ReqAmountOrder() {
  static const std::vector<ReqAmountEntry> order = [] {
    const wz::SkillInfo& skills = wz::SkillInfo::Get();
    std::vector<int32_t> roots;
    for (const wz::SkillEntry& skill : skills.skills()) {
      if (skill.req_user_level().req_amount > 0) {
        roots.push_back(GetSkillRoot(skill.skill_id()));
      }
    }
    std::ranges::sort(roots);
    const auto [last, end] = std::ranges::unique(roots);
    roots.erase(last, end);
    std::vector<ReqAmountEntry> entries;
    for (const wz::SkillEntry& skill : skills.skills()) {
      const int32_t root = GetSkillRoot(skill.skill_id());
      if (skill.hyper() == 0 && std::ranges::binary_search(roots, root)) {
        entries.push_back({.root = root,
                           .req_level = skill.req_user_level().level,
                           .skill_id = skill.skill_id(),
                           .invisible = skill.invisible()});
      }
    }
    std::ranges::sort(entries, {}, [](const ReqAmountEntry& entry) {
      return std::tuple(entry.root, entry.req_level, entry.skill_id);
    });
    entries.shrink_to_fit();
    return entries;
  }();
  return order;
}

}  // namespace

bool IsKeydownSkill(const int32_t skill_id) {
  return std::ranges::binary_search(kKeydownSkills,
                                    static_cast<SkillId>(skill_id));
}

int32_t GetMaxGaugeTime(const int32_t skill_id) {
  // get_max_gauge_time 0x6E9CE0 for every other keydown skill
  constexpr int32_t kDefaultGaugeTime = 2000;
  constexpr int32_t kRuneGaugeTime = 10000;
  constexpr int32_t kFinalCutGaugeTime = 600;
  constexpr int32_t kLightningOrbGaugeTime = 8000;
  constexpr int32_t kShortGaugeTime = 1000;
  if (!IsKeydownSkill(skill_id)) {
    return 0;
  }
  const auto id = static_cast<SkillId>(skill_id);
  if (id >= SkillId::kUnknownCommonSkill1389 &&
      id <= SkillId::kUnknownCommonSkill1392) {
    return kRuneGaugeTime;
  }
  switch (id) {
    case SkillId::kDual5FinalCut:
      return kFinalCutGaugeTime;
    case SkillId::kArchmageThunderColdLightningOrb:
      return kLightningOrbGaugeTime;
    case SkillId::kBishopBigBang:
    case SkillId::kCannonShooter3MonkeyWave1002:
    case SkillId::kNightWalker3PoisonBomb:
      return kShortGaugeTime;
    default:
      return kDefaultGaugeTime;
  }
}

bool IsMarkOfNightLordSkill(const int32_t skill_id) {
  const auto id = static_cast<SkillId>(skill_id);
  return id == SkillId::kAssassinAssassinMark12 ||
         id == SkillId::kNightLordNightLordMark19;
}

bool IsAntiRepeatBuffSkill(const int32_t skill_id) {
  return std::ranges::binary_search(kAntiRepeatBuffSkills,
                                    static_cast<SkillId>(skill_id));
}

bool IsSetPoseSkill(const int32_t skill_id) {
  return skill_id == std::to_underlying(SkillId::kSoulFighter2FallingMoon) ||
         skill_id == std::to_underlying(SkillId::kSoulFighter3RisingSun);
}

int32_t GetPoseFromSkillID(const int32_t skill_id) {
  // 0xC6D439: the hundreds digit of the skill's last four
  constexpr int32_t kPoseDigitModulo = 1000;
  constexpr int32_t kPoseDigitDivisor = 100;
  constexpr int32_t kUnusablePose = -1;
  const int32_t job = skill_id / kSkillsPerRoot;
  if (job != job::JobId(job::Job::kSoulFighter) &&
      job != job::JobId(job::Job::kSoulFighter2) &&
      job != job::JobId(job::Job::kSoulFighter3) &&
      job != job::JobId(job::Job::kSoulFighter4)) {
    return std::to_underlying(Pose::kNone);
  }
  const int32_t pose = skill_id % kPoseDigitModulo / kPoseDigitDivisor;
  return pose > std::to_underlying(Pose::kRisingSun) ? kUnusablePose : pose;
}

bool IsSkillOnlyIfInPose(const int32_t skill_id) {
  const auto id = static_cast<SkillId>(skill_id);
  if ((id >= SkillId::kMechanic3HeavySalvo &&
       id <= SkillId::kMechanic3ApSalvo) ||
      (id >= SkillId::kMechanic4HeavySalvoPlus &&
       id <= SkillId::kMechanic4ApSalvoPlus1016)) {
    return true;
  }
  const int32_t pose = GetPoseFromSkillID(skill_id);
  return pose == std::to_underlying(Pose::kFallingMoon) ||
         pose == std::to_underlying(Pose::kRisingSun);
}

int32_t GetPoseSkillFromAttackSkill(const int32_t skill_id) {
  const int32_t pose = GetPoseFromSkillID(skill_id);
  if (pose == std::to_underlying(Pose::kFallingMoon)) {
    return SkillIdValue(SkillId::kSoulFighter2FallingMoon);
  }
  if (pose == std::to_underlying(Pose::kRisingSun)) {
    return SkillIdValue(SkillId::kSoulFighter3RisingSun);
  }
  return 0;
}

int32_t GetKeydownFullGaugeSkill(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kSoulFighter4StyxCrossing1052)
             ? SkillIdValue(SkillId::kSoulFighter4StyxCrossing1055)
             : 0;
}

bool IsPartyStatChangeSkill(const int32_t skill_id) {
  return IsPartyStatChangeAdminSkill(skill_id) ||
         std::ranges::binary_search(kPartyStatChangeSkills,
                                    static_cast<SkillId>(skill_id));
}

bool IsPartyReviveSkill(const int32_t skill_id) {
  return std::ranges::binary_search(kPartyReviveSkills,
                                    static_cast<SkillId>(skill_id));
}

bool IsTargetMobSkill(const int32_t skill_id) {
  switch (static_cast<SkillId>(skill_id)) {
    case SkillId::kHeroMagicCrash:
    case SkillId::kArchmageFirePoisonMegiddoFlame:
    case SkillId::kArchmageThunderColdFreezingBreath:
    case SkillId::kClericHeal:
    case SkillId::kPriestDispel:
    case SkillId::kKnightThreaten:
    case SkillId::kPaladinMagicCrash:
    case SkillId::kDarkKnightMagicCrash:
    case SkillId::kSoulFighter3TrueSight:
    case SkillId::kMichael3MagicCrash:
    case SkillId::kDSlayer2ChaosLock:
    case SkillId::kDAvenger4NetherShield:
    case SkillId::kPhantom4VolDAme:
    case SkillId::kHidden2GroundPoundShockwave:
    case SkillId::kHidden2FoxSpirits9:
    case SkillId::kHidden4FireFoxSpirits110:
    case SkillId::kABurster3SoulSeeker1100:
    case SkillId::kMechanic2HomingBeacon:
    case SkillId::kMechanic3AdvancedHomingBeacon:
    case SkillId::kResHybridPinpointSalvo:
    case SkillId::kBeastTamer4MeowCure:
    case SkillId::kCommon2BlessingOfMercury:
    case SkillId::kCommon2WrathOfSaturn:
      return true;
    default:
      return false;
  }
}

bool IsSkillUseWithoutConsume(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kBishopHeavenDoor1055) ||
         skill_id == SkillIdValue(SkillId::kLuminous3RayOfRedemption) ||
         skill_id == SkillIdValue(SkillId::kNightWalkerShadowBat) ||
         skill_id == SkillIdValue(SkillId::kViperPowerUnity1055) ||
         skill_id == SkillIdValue(SkillId::kHidden2GroundPoundShockwave) ||
         skill_id == SkillIdValue(SkillId::kUnknownKanna2Skill10);
}

bool IsFlashJumpSkill(const int32_t skill_id) {
  const int32_t root = GetSkillRoot(skill_id);
  if (skill_id % kSkillsPerRoot == kIceDoubleJumpSkillNumber &&
      GetNoviceSkillRoot(root) == root) {
    return true;
  }
  return std::ranges::binary_search(kFlashJumpSkills,
                                    static_cast<SkillId>(skill_id));
}

bool IsFieldTransferSkill(const int32_t skill_id) {
  return std::ranges::binary_search(kFieldTransferSkills,
                                    static_cast<SkillId>(skill_id));
}

std::string_view FieldTransferErrorName(const FieldTransferError error) {
  switch (error) {
    case FieldTransferError::kPortalScrollLimit:
      return "the field blocks portal scrolls";
    case FieldTransferError::kSpecificPortalScrollLimit:
      return "the field blocks scrolls to a named field";
    case FieldTransferError::kNoDestination:
      return "x names no field";
  }
  return "unknown";
}

std::expected<int32_t, FieldTransferError> PlanFieldTransfer(
    const int32_t field_limit, const wz::SkillLevelData& data) {
  const auto option = static_cast<uint32_t>(field_limit);
  if ((option & kFieldOptPortalScrollLimit) != 0) {
    return std::unexpected(FieldTransferError::kPortalScrollLimit);
  }
  const int32_t destination = data.x();
  if (destination != kNoFieldTransferTarget &&
      (option & kFieldOptSpecificPortalScrollLimit) != 0) {
    return std::unexpected(FieldTransferError::kSpecificPortalScrollLimit);
  }
  if (wz::FieldInfo::Get().GetField(destination) == nullptr) {
    return std::unexpected(FieldTransferError::kNoDestination);
  }
  return destination;
}

bool IsInPartySkillRange(const wz::SkillLevelData& data,
                         const field::FieldPoint caster,
                         const bool caster_facing_left,
                         const field::FieldPoint member) {
  int32_t left = data.lt_x();
  int32_t right = data.rb_x();
  const int32_t top = data.lt_y();
  const int32_t bottom = data.rb_y();
  if (left >= right || top >= bottom) {
    return false;
  }
  if (!caster_facing_left) {
    left = -data.rb_x();
    right = -data.lt_x();
  }
  constexpr int32_t kSlackX = constants::kPartySkillRangeSlackX;
  constexpr int32_t kSlackY = constants::kPartySkillRangeSlackY;
  return member.x >= caster.x + left - kSlackX &&
         member.x < caster.x + right + kSlackX &&
         member.y >= caster.y + top - kSlackY &&
         member.y < caster.y + bottom + kSlackY;
}

int32_t GetNoviceSkillRoot(const int32_t job) {
  for (const NoviceSkillRoot& entry : kNoviceSkillRoots) {
    if (IsBranchOrBeginner(job, entry.branch, entry.root)) {
      return JobId(entry.root);
    }
  }
  return kJobsPerRace * (job / kJobsPerRace);
}

int32_t GetNoviceSkillAsRace(const int32_t skill_id, const int32_t job) {
  return skill_id + (kSkillsPerRoot * GetNoviceSkillRoot(job));
}

int32_t GetNoviceSkillFromRace(const int32_t skill_id) {
  if (std::ranges::contains(kNoviceSkillFromRaceAliases,
                            static_cast<SkillId>(skill_id))) {
    return SkillIdValue(kNoviceSkillFromRaceAlias);
  }
  const int32_t root = GetSkillRoot(skill_id);
  if (std::ranges::contains(kNoviceSkillFromRaceKeptRoots, root) ||
      (skill_id >= SkillIdValue(kNoviceSkillFromRaceKeptFirst) &&
       skill_id <= SkillIdValue(kNoviceSkillFromRaceKeptLast))) {
    return skill_id;
  }
  if (!job::IsBeginnerJob(root)) {
    return skill_id;
  }
  return skill_id - (root * kSkillsPerRoot);
}

bool IsIceKnightSkill(const int32_t skill_id) {
  return std::ranges::contains(
      kIceKnightNoviceSkills,
      static_cast<SkillId>(GetNoviceSkillFromRace(skill_id)));
}

bool IsPvpEffectSkill(const int32_t skill_id) {
  const auto id = static_cast<SkillId>(skill_id);
  return std::ranges::binary_search(kPvpRaceEffectSkills, id) ||
         std::ranges::binary_search(kPvpJobEffectSkills, id);
}

int32_t GetNeedLevel(const wz::ReqUserLevel& req, const int32_t skill_level) {
  if (req.next_level == 0.0F) {
    return skill_level <= 1 ? req.level : 0;
  }
  if (req.level == 0) {
    return 0;
  }
  return static_cast<int32_t>(
      (static_cast<double>(skill_level - 1) * req.next_level) + req.level);
}

bool CheckSkillRoot(const int32_t job, const int32_t skill_id) {
  const int32_t root = GetSkillRoot(skill_id);
  if (std::ranges::contains(kCommonSkillRoots, root) ||
      (skill_id > 0 &&
       std::ranges::contains(kCommonPositiveSkillRoots, root))) {
    return true;
  }
  if (root == JobId(Job::kCannonShooter)) {
    return job::IsCannonShooterJob(job);
  }
  if (root == JobId(Job::kZeroJr)) {
    return job::IsZeroJob(job);
  }
  if (root == JobId(Job::kJett)) {
    return job::IsJettJob(job);
  }
  if (root == JobId(Job::kHayatoJr)) {
    return IsBranchOrBeginner(job, Job::kHayato, Job::kHayatoJr);
  }
  if (root == JobId(Job::kKannaJr)) {
    return IsBranchOrBeginner(job, Job::kKanna, Job::kKannaJr);
  }
  if (job::IsCannonShooterJob(job) && root == JobId(Job::kPirate)) {
    return false;
  }
  if (root % 100 != 0) {
    return root / kSkillRootGradeModulo == job / kSkillRootGradeModulo &&
           job % kSkillRootGradeModulo >= root % kSkillRootGradeModulo;
  }
  return root / 100 == job / 100;
}

bool IsJobBookSkill(const int32_t job, const wz::SkillEntry& skill) {
  const int32_t root = GetSkillRoot(skill.skill_id());
  if (skill.max_level() <= 0 || skill.invisible() ||
      std::ranges::contains(kCommonSkillRoots, root) ||
      std::ranges::contains(kCommonPositiveSkillRoots, root)) {
    return false;
  }
  // check_skill_root 0xCD99E0 matches root 3101 only at 3101 itself
  const bool avenger_first_job =
      job::IsDAvengerJob(job) && root == JobId(Job::kDAvenger);
  return root == GetNoviceSkillRoot(job) || avenger_first_job ||
         CheckSkillRoot(job, skill.skill_id());
}

bool IsSkillVisible(const int32_t job, const int32_t sub_job,
                    const int32_t skill_id) {
  const auto id = static_cast<SkillId>(skill_id);
  if (job::IsDualJobBorn(job, sub_job)) {
    return !std::ranges::contains(kThiefOnlyRogueSkills, id);
  }
  return !std::ranges::contains(kDualBladeOnlyRogueSkills, id);
}

int32_t GetNoviceSkillPoint(const character::CharacterData& character) {
  const character::CharacterStat& stat = character.character_stat();
  if (HasNoNoviceSkillPoint(stat.job)) {
    return 0;
  }
  int32_t spent = 0;
  for (const SkillId id : kNoviceSkillPointSkills) {
    if (const character::SkillRecord* record =
            character.GetSkillRecord(SkillIdValue(id));
        record != nullptr) {
      spent += record->level;
    }
  }
  const int32_t cap = job::IsJobRace(stat.job, JobRace::kResistance)
                          ? kResistanceNoviceLevelCap
                          : kNoviceLevelCap;
  return std::min<int32_t>(stat.level, cap) - spent - 1;
}

uint8_t GetSkillSpBook(const int32_t job, const wz::SkillEntry& skill) {
  if (!job::IsExtendSpJob(job)) {
    return character::GetSpBook(job);
  }
  const int32_t root = GetSkillRoot(skill.skill_id());
  if (job::IsZeroJob(job) && !job::IsBeginnerJob(root)) {
    return static_cast<uint8_t>(constants::kZeroAlphaSpBook +
                                skill.zero_category_index());
  }
  return character::GetSpBook(root);
}

std::string_view SkillUpErrorName(const SkillUpError error) {
  switch (error) {
    case SkillUpError::kUnknownSkill:
      return "unknown skill";
    case SkillUpError::kBadCount:
      return "bad count";
    case SkillUpError::kHyperSkill:
      return "hyper skill";
    case SkillUpError::kInvisible:
      return "invisible skill not learned";
    case SkillUpError::kHiddenForSubJob:
      return "a skill IsSkillVisible hides from the sub job";
    case SkillUpError::kWrongJob:
      return "wrong job";
    case SkillUpError::kNotLearnable:
      return "a skill the client never levels up";
    case SkillUpError::kPvpSkill:
      return "a PvP effect skill outside its PvP mode";
    case SkillUpError::kLevelTooLow:
      return "character level too low";
    case SkillUpError::kRequiredSkill:
      return "required skill missing";
    case SkillUpError::kRequiredAmount:
      return "too few levels in the skills before it (reqAmount)";
    case SkillUpError::kMasterLevel:
      return "over master level";
    case SkillUpError::kMaxLevel:
      return "over max level";
    case SkillUpError::kNotEnoughSp:
      return "not enough SP";
  }
  return "unknown";
}

stat::TemporaryStatEntry MakeSkillTemporaryStat(
    const stat::CharacterTemporaryStat temporary_stat, const int32_t value,
    const wz::SkillEntry& skill, const int32_t level,
    const stat::TemporaryStatClock::time_point now) {
  const int64_t seconds = skill.GetLevelData(level).time();
  const int32_t duration_ms =
      util::ClampToInt32(seconds * util::kMillisPerSecond32);
  stat::TemporaryStatEntry entry{
      .stat = temporary_stat,
      .value = value,
      .reason = skill.skill_id(),
      .duration_ms = duration_ms,
      .expire = now + std::chrono::milliseconds(duration_ms),
      .start = now,
      .extra = stat::GetResetTemporaryStatExtra(temporary_stat)};
  // GetDotHealHPUnits 0x40CA60 pays x minus the seconds left, one per second
  if (temporary_stat == stat::CharacterTemporaryStat::kDotHealHPPerSecond) {
    entry.extra[stat::kDotHealUnitsExtra] = util::ClampToInt32(seconds);
  }
  return entry;
}

std::optional<BuffPlan> PlanGenericBuff(
    const wz::SkillEntry& skill, const int32_t level,
    const stat::TemporaryStatClock::time_point now) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  BuffPlan plan;
  // is_event_vehicle_skill 0xC77BE0: a vehicleID skill mounts that vehicle
  const int32_t vehicle =
      skill.vehicle_id() != 0 ? skill.vehicle_id() : skill.taming_mob();
  if (data.valid() && vehicle != 0) {
    plan.stats[plan.count++] = stat::MakeTwoStateTemporaryStat(
        Cts::kRideVehicle, vehicle, skill.skill_id(), kRideVehicleNoExpire,
        now);
    return plan;
  }
  if (!data.valid() || skill.passive() || data.time() <= 0) {
    return std::nullopt;
  }
  for (size_t index = 0; index < wz::kSkillFieldCount; ++index) {
    const auto field = static_cast<SkillField>(index);
    if (!skill.Has(field) || std::ranges::contains(kBuffCostFields, field)) {
      continue;
    }
    const auto* const found =
        std::ranges::find(kBuffFields, field, &BuffField::field);
    if (found == kBuffFields.end()) {
      return std::nullopt;
    }
    if (data.Get(field) == 0) {
      continue;
    }
    plan.stats[plan.count++] =
        MakeSkillTemporaryStat(found->stat, data.Get(field), skill, level, now);
  }
  if (plan.count == 0) {
    return std::nullopt;
  }
  return plan;
}

int32_t ReqAmountSum(const character::CharacterData& character,
                     const wz::SkillEntry& skill) {
  const std::vector<ReqAmountEntry>& order = ReqAmountOrder();
  const auto [first, last] = std::ranges::equal_range(
      order, GetSkillRoot(skill.skill_id()), {}, &ReqAmountEntry::root);
  int32_t sum = 0;
  for (const ReqAmountEntry& entry : std::ranges::subrange(first, last)) {
    // CSkillInfo::IsSkillVisible 0xCD6350 drops an invisible skill not held
    if (entry.invisible &&
        character.GetSkillRecord(entry.skill_id) == nullptr) {
      continue;
    }
    if (entry.skill_id == skill.skill_id()) {
      break;
    }
    sum += GetPureSkillLevel(character, entry.skill_id);
  }
  return sum;
}

std::expected<SkillUpPlan, SkillUpError> PlanSkillUp(
    const character::CharacterData& character, const wz::SkillEntry& skill,
    const int32_t count) {
  const character::CharacterStat& stat = character.character_stat();
  const int32_t skill_id = skill.skill_id();
  if (count < 1 || count > skill.max_level()) {
    return std::unexpected(SkillUpError::kBadCount);
  }
  if (stat.pvp_mode_level != kPvpEffectSkillModeLevel &&
      IsPvpEffectSkill(skill_id)) {
    return std::unexpected(SkillUpError::kPvpSkill);
  }
  if (IsIceKnightSkill(skill_id) ||
      skill_id == SkillIdValue(SkillId::kEvanJrDragonFlight) ||
      skill.growth_info() || skill.disable() || skill.fix_level() > 0) {
    return std::unexpected(SkillUpError::kNotLearnable);
  }
  if (skill.hyper() != 0) {
    return std::unexpected(SkillUpError::kHyperSkill);
  }
  const int32_t root = GetSkillRoot(skill_id);
  const bool novice = job::IsBeginnerJob(root);
  if (novice ? root != GetNoviceSkillRoot(stat.job)
             : !CheckSkillRoot(stat.job, skill_id)) {
    return std::unexpected(SkillUpError::kWrongJob);
  }
  if (!IsSkillVisible(stat.job, stat.sub_job, skill_id)) {
    return std::unexpected(SkillUpError::kHiddenForSubJob);
  }
  const character::SkillRecord* current = character.GetSkillRecord(skill_id);
  if (skill.invisible() && current == nullptr) {
    return std::unexpected(SkillUpError::kInvisible);
  }
  const character::SkillRecord record =
      current != nullptr ? *current
                         : character::SkillRecord{.skill_id = skill_id,
                                                  .level = 0,
                                                  .master_level = 0,
                                                  .date_expire = 0};
  const int32_t target = record.level + count;
  if (target > skill.max_level()) {
    return std::unexpected(SkillUpError::kMaxLevel);
  }
  if (skill_id == SkillIdValue(SkillId::kResHybrid4MultilateralVi) &&
      stat.level < skill.req_level()) {
    return std::unexpected(SkillUpError::kLevelTooLow);
  }
  for (int32_t level = record.level + 1; level <= target; ++level) {
    if (stat.level < GetNeedLevel(skill.req_user_level(), level)) {
      return std::unexpected(SkillUpError::kLevelTooLow);
    }
  }
  for (const wz::SkillRequirement& requirement : skill.requirements()) {
    const character::SkillRecord* required =
        character.GetSkillRecord(requirement.skill_id);
    if (required == nullptr || required->level < requirement.level) {
      return std::unexpected(SkillUpError::kRequiredSkill);
    }
  }
  if (const int32_t req_amount = skill.req_user_level().req_amount;
      req_amount > 0 && ReqAmountSum(character, skill) < req_amount) {
    return std::unexpected(SkillUpError::kRequiredAmount);
  }
  if (job::IsSkillNeedMasterLevel(skill_id) && target > record.master_level) {
    return std::unexpected(SkillUpError::kMasterLevel);
  }
  SkillUpPlan plan{
      .record = record, .novice = novice, .sp_book = 0, .sp_cost = count};
  if (novice) {
    if (GetNoviceSkillPoint(character) < count) {
      return std::unexpected(SkillUpError::kNotEnoughSp);
    }
  } else {
    plan.sp_book = GetSkillSpBook(stat.job, skill);
    if (character::GetSp(stat, plan.sp_book) < count) {
      return std::unexpected(SkillUpError::kNotEnoughSp);
    }
  }
  plan.record.level = target;
  return plan;
}

std::optional<character::SkillRecord> PlanSkillLearnItem(
    const character::CharacterData& character, const SkillLearnItem& book) {
  const character::CharacterStat& stat = character.character_stat();
  for (const int32_t skill_id : book.skill_ids) {
    const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
    const character::SkillRecord* record = character.GetSkillRecord(skill_id);
    if (skill == nullptr || record == nullptr ||
        job::IsBeginnerJob(GetSkillRoot(skill_id)) ||
        !CheckSkillRoot(stat.job, skill_id) ||
        !IsSkillVisible(stat.job, stat.sub_job, skill_id) ||
        !job::IsSkillNeedMasterLevel(skill_id) ||
        record->level < book.req_skill_level ||
        record->master_level >= book.master_level ||
        skill->max_level() < book.master_level) {
      continue;
    }
    character::SkillRecord raised = *record;
    raised.master_level = book.master_level;
    return raised;
  }
  return std::nullopt;
}

bool IsUsableHyperSkillJob(const int32_t job) {
  const int32_t job_level = job::GetJobLevel(job);
  const bool evan =
      job::IsJobBranch(job, Job::kEvan) || IsJob(job, Job::kEvanJr);
  if ((evan && job_level < kEvanHyperSkillJobLevel) ||
      job_level < kHyperSkillJobLevel) {
    return false;
  }
  const auto in_branch = [job](const Job branch) {
    return job::IsJobBranch(job, branch);
  };
  const auto in_line = [job](const Job line) {
    return job::IsJobLine(job, line);
  };
  const auto is_job = [job](const Job value) { return IsJob(job, value); };
  return job::IsJobRace(job, JobRace::kCygnus) ||
         job::IsJobRace(job, JobRace::kDragonborn) ||
         std::ranges::any_of(kHyperSkillBranches, in_branch) ||
         std::ranges::any_of(kHyperSkillLines, in_line) ||
         std::ranges::any_of(kHyperSkillBeginners, is_job);
}

int32_t GetHyperSkillPoint(const character::CharacterData& character,
                           const int32_t hyper_type) {
  if (hyper_type < 1 || hyper_type > kHyperSkillTypes) {
    return 0;
  }
  const character::CharacterStat& stat = character.character_stat();
  const int32_t character_level = stat.level;
  if (!IsUsableHyperSkillJob(stat.job) ||
      character_level < kHyperSkillStartLevel) {
    return 0;
  }
  const std::string_view table =
      job::IsBeastTamerJob(stat.job) ? kHyperShamanTable : kHyperTable;
  int32_t granted = 0;
  for (int32_t level = kHyperSkillStartLevel; level <= character_level;
       level += kHyperSkillLevelInterval) {
    granted += GetInstanceTable(table, level / kHyperSkillLevelInterval,
                                hyper_type - 1)
                   .value;
  }
  if (granted == 0) {
    return 0;
  }
  int32_t spent = 0;
  // Inferred: the points spent are the pure levels, with no item bonus
  for (const character::SkillRecord& record : character.skill_records()) {
    const wz::SkillEntry* entry =
        wz::SkillInfo::Get().GetSkill(record.skill_id);
    if (entry != nullptr && entry->hyper() == hyper_type) {
      spent += GetPureSkillLevel(character, record.skill_id);
    }
  }
  return std::max(granted - spent, 0);
}

std::expected<SkillUpPlan, SkillUpError> PlanHyperSkillUp(
    const character::CharacterData& character, const wz::SkillEntry& skill) {
  const character::CharacterStat& stat = character.character_stat();
  const int32_t skill_id = skill.skill_id();
  if (skill.hyper() < 1 || skill.hyper() > kHyperSkillTypes) {
    return std::unexpected(SkillUpError::kNotLearnable);
  }
  if (!CheckSkillRoot(stat.job, skill_id)) {
    return std::unexpected(SkillUpError::kWrongJob);
  }
  if (stat.level < skill.req_level()) {
    return std::unexpected(SkillUpError::kLevelTooLow);
  }
  const character::SkillRecord* current = character.GetSkillRecord(skill_id);
  character::SkillRecord record =
      current != nullptr ? *current
                         : character::SkillRecord{.skill_id = skill_id,
                                                  .level = 0,
                                                  .master_level = 0,
                                                  .date_expire = 0};
  if (record.level + 1 > skill.max_level()) {
    return std::unexpected(SkillUpError::kMaxLevel);
  }
  for (const wz::SkillRequirement& requirement : skill.requirements()) {
    const character::SkillRecord* required =
        character.GetSkillRecord(requirement.skill_id);
    if (required == nullptr || required->level < requirement.level) {
      return std::unexpected(SkillUpError::kRequiredSkill);
    }
  }
  if (GetHyperSkillPoint(character, skill.hyper()) < 1) {
    return std::unexpected(SkillUpError::kNotEnoughSp);
  }
  record.level += 1;
  record.master_level = std::max(record.master_level, skill.max_level());
  return SkillUpPlan{
      .record = record, .novice = false, .sp_book = 0, .sp_cost = 0};
}

namespace {

constexpr auto kLastHyperSkillResetCount =
    static_cast<int32_t>(constants::kHyperSkillResetCosts.size()) - 1;

// The reset count as GetCurrentHyperSkillResetCost 0x16893C0 clamps it
int32_t GetHyperSkillResetCount(const character::CharacterData& character) {
  return std::clamp(util::ParseLeadingInt32(character.GetQuest(
                        constants::kHyperSkillResetCountQuestRecord)),
                    0, kLastHyperSkillResetCount);
}

}  // namespace

int32_t GetCurrentHyperSkillResetCost(
    const character::CharacterData& character) {
  return constants::kHyperSkillResetCosts[static_cast<size_t>(
      GetHyperSkillResetCount(character))];
}

std::expected<HyperSkillResetPlan, std::string_view> PlanHyperSkillReset(
    const character::CharacterData& character) {
  HyperSkillResetPlan plan;
  for (const character::SkillRecord& record : character.skill_records()) {
    const wz::SkillEntry* entry =
        wz::SkillInfo::Get().GetSkill(record.skill_id);
    if (entry == nullptr || entry->hyper() < 1 ||
        entry->hyper() > kHyperSkillTypes || record.level <= 0) {
      continue;
    }
    character::SkillRecord reset = record;
    reset.level = 0;
    plan.records.push_back(reset);
  }
  if (plan.records.empty()) {
    return std::unexpected("no hyper skill point is spent");
  }
  plan.cost = GetCurrentHyperSkillResetCost(character);
  plan.reset_count = std::min(GetHyperSkillResetCount(character) + 1,
                              kLastHyperSkillResetCount);
  if (character.character_stat().money < plan.cost) {
    return std::unexpected("not enough mesos");
  }
  return plan;
}

std::string_view FinalAttackErrorName(const FinalAttackError error) {
  switch (error) {
    case FinalAttackError::kUnknownSkill:
      return "source skill unknown or not learned";
    case FinalAttackError::kFinalAttackSource:
      return "the source is itself a final attack";
    case FinalAttackError::kNoFinalAttack:
      return "no final attack of the source is learned";
    case FinalAttackError::kFinalAttackStatOff:
      return "the temporary stat that enables the final attack is not set";
    case FinalAttackError::kSourceMissed:
      return "the source hit nothing and the final attack needs a hit";
    case FinalAttackError::kWrongWeapon:
      return "the equipped weapon is not in the final attack's list";
    case FinalAttackError::kNoProc:
      return "the prop roll failed";
    case FinalAttackError::kAutoAddAttack:
      return "the final attack is the source's auto add attack";
  }
  return "unknown";
}

std::expected<FinalAttackGrant, FinalAttackError> PlanFinalAttack(
    const character::CharacterData& character,
    const stat::TemporaryStats& temporary, const FinalAttackRequest& request,
    const bool source_hit, const int64_t now_millis, util::Rng& rng) {
  const RequestSkillLevel source_level = ResolveRequestSkillLevel(
      character, request.skill_id, kNoSentSkillLevel, now_millis);
  const wz::SkillEntry* source = source_level.server.entry;
  if (source_level.refused() || source == nullptr) {
    return std::unexpected(FinalAttackError::kUnknownSkill);
  }
  if (source->skill_type() == kFinalAttackSkillType) {
    return std::unexpected(FinalAttackError::kFinalAttackSource);
  }
  // TryDoingFinalAttack 0x1548ECE: the sending form's look, Lapis -10 for Beta
  const bool lapis = job::IsZeroJob(character.character_stat().job) &&
                     character.zero_info().is_beta != (request.zero_sub != 0);
  const int32_t weapon_type = std::to_underlying(GetWornWeaponType(
      character, lapis ? item::BodyPart::kShield : item::BodyPart::kWeapon));
  FinalAttackError error = FinalAttackError::kNoFinalAttack;
  for (const wz::FinalAttack& final_attack : source->final_attacks()) {
    const RequestSkillLevel final_level = ResolveRequestSkillLevel(
        character, final_attack.skill_id, kNoSentSkillLevel, now_millis);
    const wz::SkillEntry* skill = final_level.server.entry;
    int32_t level = final_level.level;
    if (final_level.refused() || skill == nullptr) {
      continue;
    }
    // The client fires an auto add attack itself, so LP 672 would add a second
    if (source->add_attack_is_auto() &&
        final_attack.skill_id == source->add_attack_skill()) {
      error = FinalAttackError::kAutoAddAttack;
      continue;
    }
    // Chaos Lock 31101002 lists Physical Training 31100005, which deals none
    if (!skill->Has(wz::SkillField::kDamage) &&
        !skill->Has(wz::SkillField::kFixDamage) &&
        skill->skill_type() != kFinalAttackSkillType) {
      continue;
    }
    int32_t final_skill_id = final_attack.skill_id;
    int32_t prop_bonus = 0;
    for (const FinalAttackUpgrade& upgrade : kFinalAttackUpgrades) {
      const SkillLevel learned =
          GetSkillLevel(character, SkillIdValue(upgrade.upgrade));
      if (SkillIdValue(upgrade.skill) != final_skill_id ||
          learned.entry == nullptr || learned.level <= 0) {
        continue;
      }
      final_skill_id = SkillIdValue(upgrade.upgrade);
      skill = learned.entry;
      level = learned.level;
      if (!upgrade.prop_hyper) {
        break;
      }
      if (const SkillLevel hyper =
              GetSkillLevel(character, SkillIdValue(*upgrade.prop_hyper));
          hyper.entry != nullptr && hyper.level > 0) {
        prop_bonus = hyper.entry->GetLevelData(hyper.level).prop();
      }
      break;
    }
    // 0x141A915 / 0x141A930: with that n at 0 the client sends nothing
    if (const std::optional<Cts> gate =
            GetFinalAttackGateStat(final_attack.skill_id);
        gate && temporary.GetValue(*gate) == 0) {
      return std::unexpected(FinalAttackError::kFinalAttackStatOff);
    }
    if (final_attack.only_on_attack && !source_hit) {
      error = FinalAttackError::kSourceMissed;
      continue;
    }
    // The client fires any weapon type LP 672 names, the list is the WZ rule
    if (!final_attack.weapon_types.empty() &&
        !std::ranges::contains(final_attack.weapon_types, weapon_type)) {
      error = FinalAttackError::kWrongWeapon;
      continue;
    }
    // TryDoingFinalAttack 0x1548FD6 sends 4341054 only with a katara
    if (final_attack.skill_id == SkillIdValue(SkillId::kDual5BladeClone) &&
        !combat::IsEquipedDualDagger(character)) {
      error = FinalAttackError::kWrongWeapon;
      continue;
    }
    const wz::SkillLevelData data = skill->GetLevelData(level);
    // Silent Rampage's x, which no client code reads, raises the server roll
    prop_bonus += temporary.GetValue(Cts::kFinalAttackProp);
    // A final attack without Skill.wz prop always follows
    const int32_t prop = skill->Has(wz::SkillField::kProp)
                             ? data.prop() + prop_bonus
                             : util::kPercent32;
    if (rng.NextInt(1, util::kPercent32) > prop) {
      return std::unexpected(FinalAttackError::kNoProc);
    }
    const auto max_delay =
        static_cast<int32_t>(constants::kMaxFinalAttackDelay.count());
    return FinalAttackGrant{
        .source_skill_id = request.skill_id,
        .skill_id = final_skill_id,
        .level = level,
        .weapon_type = weapon_type,
        .delay = std::clamp(
            final_attack.delay != -1 ? final_attack.delay : request.delay, 0,
            max_delay),
        .target = request.target,
        .point = request.point};
  }
  return std::unexpected(error);
}

bool IsFinalAttackUpgrade(const int32_t skill_id) {
  return std::ranges::any_of(kFinalAttackUpgrades,
                             [skill_id](const FinalAttackUpgrade& upgrade) {
                               return SkillIdValue(upgrade.upgrade) == skill_id;
                             });
}

bool IsFinalAttackDuringCooltimeSkill(const int32_t skill_id) {
  return std::ranges::any_of(
      kCooltimeFinalAttacks, [skill_id](const CooltimeFinalAttack& entry) {
        return SkillIdValue(entry.final_attack) == skill_id;
      });
}

int32_t GetFinalAttackDuringCooltimeSkill(const int32_t job) {
  for (const CooltimeFinalAttack& entry : kCooltimeFinalAttacks) {
    if (job == job::JobId(entry.job)) {
      return SkillIdValue(entry.cooltime_skill);
    }
  }
  return 0;
}

int32_t GetCooltimeFinalAttack(const int32_t cooltime_skill_id) {
  for (const CooltimeFinalAttack& entry : kCooltimeFinalAttacks) {
    if (SkillIdValue(entry.cooltime_skill) == cooltime_skill_id) {
      return SkillIdValue(entry.final_attack);
    }
  }
  return 0;
}

std::expected<FinalAttackGrant, FinalAttackError> PlanCooltimeFinalAttack(
    const character::CharacterData& character,
    const FinalAttackRequest& request, const bool source_hit, util::Rng& rng) {
  const int32_t final_skill_id =
      GetCooltimeFinalAttack(request.cooltime_skill_id);
  if (final_skill_id == 0 ||
      GetFinalAttackDuringCooltimeSkill(character.character_stat().job) !=
          request.cooltime_skill_id) {
    return std::unexpected(FinalAttackError::kNoFinalAttack);
  }
  const SkillLevel cooltime =
      GetSkillLevel(character, request.cooltime_skill_id);
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(final_skill_id);
  if (cooltime.entry == nullptr || cooltime.level <= 0 || skill == nullptr) {
    return std::unexpected(FinalAttackError::kUnknownSkill);
  }
  if (!source_hit) {
    return std::unexpected(FinalAttackError::kSourceMissed);
  }
  const int32_t level = std::min(cooltime.level, skill->max_level());
  if (rng.NextInt(1, util::kPercent32) > skill->GetLevelData(level).prop()) {
    return std::unexpected(FinalAttackError::kNoProc);
  }
  const auto max_delay =
      static_cast<int32_t>(constants::kMaxFinalAttackDelay.count());
  return FinalAttackGrant{.source_skill_id = request.cooltime_skill_id,
                          .skill_id = final_skill_id,
                          .level = level,
                          .weapon_type = std::to_underlying(GetWornWeaponType(
                              character, item::BodyPart::kWeapon)),
                          .delay = std::clamp(request.delay, 0, max_delay),
                          .target = request.target,
                          .point = request.point};
}

bool IsHeroWillSkill(const int32_t skill_id) {
  return std::ranges::contains(kHeroWillSkills, skill_id);
}

bool IsSealExemptSkill(const int32_t skill_id) {
  return IsHeroWillSkill(skill_id) ||
         std::ranges::contains(kSealExemptSkills,
                               static_cast<SkillId>(skill_id));
}

bool IsSealOnlyExemptSkill(const int32_t skill_id) {
  return skill_id == SkillIdValue(SkillId::kPriestDispel);
}

bool IsTeleportMasterySkill(const int32_t skill_id) {
  return std::ranges::contains(kTeleportMasterySkills, skill_id);
}

std::span<const int32_t> GetTeleportMasteryLookupOrder() {
  return kTeleportMasteryLookupOrder;
}

bool IsAreaDotSkill(const int32_t skill_id) {
  return std::ranges::contains(kAreaDotSkills, skill_id);
}

int32_t GetAreaDotAttackSkill(const int32_t area_skill_id) {
  struct AreaDotAttack {
    SkillId area;
    SkillId attack;
  };
  static constexpr auto kAreaDotAttacks = std::to_array<AreaDotAttack>({
      {.area = SkillId::kKaiser4InfernoBreath1105,
       .attack = SkillId::kKaiser4InfernoBreathTile},
      {.area = SkillId::kKaiser4InfernoBreath1222,
       .attack = SkillId::kKaiser4InfernoBreathTile},
      {.area = SkillId::kPhantom4CarteRoseFinale,
       .attack = SkillId::kPhantom4RoseCarteFinale},
      {.area = SkillId::kZero4AdvancedEarthBreak,
       .attack = SkillId::kZero4MegaGroundbreakerElectricField},
  });
  for (const AreaDotAttack& swap : kAreaDotAttacks) {
    if (SkillIdValue(swap.area) == area_skill_id) {
      return SkillIdValue(swap.attack);
    }
  }
  return area_skill_id;
}

bool IsDistortionFieldSkill(const int32_t skill_id) {
  return std::ranges::contains(kDistortionFieldSkills, skill_id);
}

bool HasSkillUsePoint(const int32_t skill_id) {
  return std::ranges::contains(kSkillUsePointSkills,
                               static_cast<SkillId>(skill_id)) ||
         GetDecentSkill(skill_id) == DecentSkill::kMysticDoor;
}

bool HasSkillUsePartyBits(const int32_t skill_id) {
  return std::ranges::contains(kSkillUsePartyBitsSkills,
                               static_cast<SkillId>(skill_id));
}

bool HasSkillUseInnerTrailer(const int32_t skill_id) {
  return std::ranges::contains(kSkillUseInnerTrailerSkills,
                               static_cast<SkillId>(skill_id));
}

bool IsSkillUseTickSkill(const int32_t skill_id) {
  return std::ranges::contains(kSkillUseTickSkills,
                               static_cast<SkillId>(skill_id));
}

bool IsPreparedSkill(const int32_t skill_id) {
  return std::ranges::contains(kPreparedSkills, static_cast<SkillId>(skill_id));
}

bool IsCorrectWeaponType(const wz::SkillEntry& skill, const int32_t weapon_type,
                         const int32_t sub_weapon_type) {
  const int32_t skill_id = skill.skill_id();
  if (weapon_type == std::to_underlying(item::WeaponType::kCane) &&
      combat::IsStealableSkill(skill_id)) {
    return sub_weapon_type ==
           std::to_underlying(item::WeaponType::kMagicArrowAndCarte);
  }
  if (std::ranges::contains(kNotWeaponSkills, skill_id) ||
      (skill_id > 0 && GetSkillRoot(skill_id) == kNotWeaponSkillRoot)) {
    return true;
  }
  for (const SkillWeaponRule& rule : kSkillWeaponRules) {
    if (skill_id >= rule.first && skill_id <= rule.last) {
      return weapon_type >= 0 && weapon_type < kWeaponBitCount &&
             (rule.weapons & (uint64_t{1} << weapon_type)) != 0;
    }
  }
  const bool listed = std::ranges::contains(skill.weapons(), weapon_type);
  if (skill.sub_weapon() != 0) {
    return listed && sub_weapon_type == skill.sub_weapon();
  }
  return skill.weapons().empty() || listed;
}

bool IsEquippedCorrectWeaponForSkill(const character::CharacterData& character,
                                     const wz::SkillEntry& skill) {
  const auto weapon =
      std::to_underlying(GetWornWeaponType(character, item::BodyPart::kWeapon));
  const auto sub_weapon =
      std::to_underlying(GetWornWeaponType(character, item::BodyPart::kShield));
  const int32_t job = character.character_stat().job;
  // The a3 flag of 0x1530950 checks Zero's other weapon, never traced
  if (job::IsZeroJob(job)) {
    return IsCorrectWeaponType(skill, weapon, 0) ||
           IsCorrectWeaponType(skill, sub_weapon, 0);
  }
  const bool phantom =
      job::IsJobBranch(job, Job::kPhantom) || job == JobId(Job::kPhantomJr);
  if (weapon == std::to_underlying(item::WeaponType::kCane) && !phantom) {
    return false;
  }
  return IsCorrectWeaponType(skill, weapon, sub_weapon);
}

item::WeaponType GetWornWeaponType(const character::CharacterData& character,
                                   const item::BodyPart part) {
  const item::ItemSlot* worn = character.GetEquippedItem(part, false);
  return worn == nullptr ? item::WeaponType::kNone
                         : character::GetWeaponType(item::Base(*worn).item_id);
}

bool CanReceivePartySkill(const int32_t skill_id, const int32_t member_job) {
  const auto id = static_cast<SkillId>(skill_id);
  if (std::ranges::contains(kHeroPartySkills, id)) {
    return job::IsJobRace(member_job, JobRace::kThird);
  }
  if (std::ranges::contains(kResistancePartySkills, id)) {
    return job::IsJobRace(member_job, JobRace::kResistance);
  }
  if (std::ranges::contains(kSengokuPartySkills, id)) {
    return job::IsJobRace(member_job, JobRace::kSengoku);
  }
  if (std::ranges::contains(kCygnusPartySkills, id)) {
    return job::IsJobRace(member_job, JobRace::kCygnus);
  }
  return !std::ranges::contains(kExplorerPartySkills, id) ||
         job::IsJobRace(member_job, JobRace::kNormal);
}

int32_t GetPotionHpRate(const character::CharacterData& character) {
  constexpr int32_t kFullRate = 100;
  if (!job::IsDAvengerJob(character.character_stat().job)) {
    return kFullRate;
  }
  // Hyper Potion Mastery 30010231 x: no client code reads it
  const SkillLevel mastery = GetSkillLevel(
      character, SkillIdValue(SkillId::kDSlayerJrHyperPotionMastery));
  if (mastery.entry == nullptr || mastery.level <= 0) {
    return kFullRate;
  }
  return kFullRate +
         std::max(mastery.entry->GetLevelData(mastery.level).x(), 0);
}

bool HasFinalAttackPoint(const int32_t source_skill_id) {
  return source_skill_id == SkillIdValue(SkillId::kZero1AirRiot);
}

bool HasFinalAttackGrantPoint(const int32_t final_skill_id) {
  return final_skill_id == SkillIdValue(SkillId::kZero1AirRiotShockWave);
}

}  // namespace lonems::game::skill
