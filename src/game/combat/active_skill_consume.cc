#include "game/combat/active_skill_consume.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/combat/calc_damage/calc_damage_pvm.h"
#include "game/combat/combat.h"
#include "game/constants/job/demon_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/job/job.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

using Cts = stat::CharacterTemporaryStat;
using job::Job;
using skill::SkillId;
using skill::SkillIdValue;

// is_upgrade_skill 0xC6E190
constexpr auto kUpgradeSkills = std::to_array<SkillId>({
    SkillId::kViperDoubleDown,
    SkillId::kGunslingerTripleFire,
    SkillId::kValkyrieAllAboard15,
    SkillId::kCaptainDoubleDown,
    SkillId::kCannonShooter4DoubleDown,
    SkillId::kCannonShooter4MegaMonkeyMagic,
    SkillId::kJett2VoltBarrage,
    SkillId::kJett3SpacialShift,
    SkillId::kUnknownJett3Skill23,
    SkillId::kWindBreaker4EmeraldDust,
    SkillId::kWindBreaker4AlbatrossMax,
    SkillId::kStriker4Typhoon,
    SkillId::kMercedes4StaggeringStrikes,
    SkillId::kPhantom4CarteNoir,
    SkillId::kBMage2GrimContract,
    SkillId::kBMage3GrimContractIi,
    SkillId::kBMage4GrimContractIii,
    SkillId::kMechanic3AdvancedHomingBeacon,
    SkillId::kMechanic4EnhancedSupportUnit,
    SkillId::kMechanic4DoubleDown,
    SkillId::kKaiser4AdvancedTempestBlades,
    SkillId::kKaiser4FinalForm,
    SkillId::kKaiser4DragonSlashTransfiguration,
    SkillId::kZero1AirRiot,
    SkillId::kZero2AdvancedThrowingWeapon,
    SkillId::kZero2AdvancedSpinCutter,
    SkillId::kZero3AdvancedWheelWind,
    SkillId::kZero3GrandRollingCross,
    SkillId::kZero3AdvancedRollingAssault,
    SkillId::kZero4AdvancedEarthBreak,
    SkillId::kZero4AdvancedStormBreak,
    SkillId::kBeastTamer2AdvancedThunderDash,
    SkillId::kBeastTamer4MeowGoldCard,
});
static_assert(std::ranges::is_sorted(kUpgradeSkills));

// is_command_skill 0xC6E430 with the four id tests it ends with
constexpr auto kCommandSkills = std::to_array<SkillId>({
    SkillId::kDual3FlyingAssaulter,
    SkillId::kJettStarlineOne,
    SkillId::kUnknownJett2Skill1012,
    SkillId::kLegendTutorialSkill14,
    SkillId::kLegendTutorialSkill15,
    SkillId::kLegendTutorialSkill16,
    SkillId::kAranDoubleSwing,
    SkillId::kAranComboSmash,
    SkillId::kUnknownAranSkill6,
    SkillId::kAran2TripleSwing,
    SkillId::kAran2FinalCharge2,
    SkillId::kAran2ComboFenrir,
    SkillId::kAran3FinalToss3,
    SkillId::kAran3RollingSpin6,
    SkillId::kAran3HiddenFullSwingDoubleSwing,
    SkillId::kAran3HiddenFullSwingTripleSwing,
    SkillId::kAran3ComboJudgment,
    SkillId::kUnknownAran3Skill15,
    SkillId::kAran4FinalBlow5,
    SkillId::kAran4ComboTempest,
    SkillId::kAran4HiddenOverSwingDoubleSwing,
    SkillId::kAran4HiddenOverSwingTripleSwing,
    SkillId::kUnknownAran4Skill15,
    SkillId::kAran4BeyondBlade,
    SkillId::kMercedes2PartingShot,
    SkillId::kMercedes3AerialBarrage,
    SkillId::kMercedes3GustDive,
    SkillId::kMercedes4RollingMoonsault,
    SkillId::kUnknownDSlayerJrSkill166,
    SkillId::kDSlayerDemonLash,
    SkillId::kUnknownDSlayer4Skill1010,
    SkillId::kUnknownHayatoJrSkill1183,
    SkillId::kUnknownHayatoJrSkill1184,
    SkillId::kUnknownHayatoJrSkill1185,
    SkillId::kUnknownKannaJrSkill1183,
    SkillId::kUnknownKannaJrSkill1184,
    SkillId::kUnknownKannaJrSkill1185,
    SkillId::kHayatoSanrenzan,
    SkillId::kHayatoSurgingBlade,
    SkillId::kUnknownHayatoSkill1004,
    SkillId::kUnknownHayatoSkill1005,
    SkillId::kUnknownHayatoSkill1006,
    SkillId::kUnknownHayatoSkill1007,
    SkillId::kUnknownHayatoSkill1008,
    SkillId::kHayato2JinSanrenzan,
    SkillId::kUnknownHayato2Skill1008,
    SkillId::kUnknownHayato2Skill1009,
    SkillId::kHayato3FuuSanrenzan,
    SkillId::kUnknownHayato3Skill1011,
    SkillId::kUnknownHayato3Skill1012,
    SkillId::kHayato4RaiSanrenzan,
    SkillId::kUnknownHayato4Skill1011,
    SkillId::kUnknownHayato4Skill1012,
    SkillId::kKannaShikigamiHaunting,
    SkillId::kUnknownKannaSkill1005,
    SkillId::kUnknownKannaSkill1006,
    SkillId::kKanna3TenguStrike,
    SkillId::kUnknownKanna3Skill1011,
    SkillId::kCommon2RaiSanrenzan,
    SkillId::kUnknownCommon2Skill1037,
    SkillId::kUnknownCommon2Skill1038,
    SkillId::kCommon2SurgingBlade,
    SkillId::kUnknownCommon2Skill1048,
    SkillId::kCommon2TenguStrike,
    SkillId::kCommon2ShikigamiHaunting,
    SkillId::kUnknownCommon2Skill1066,
    SkillId::kUnknownCommon2Skill1067,
    SkillId::kCommon2GunpowderBlossomLink,
    SkillId::kCommon2GunpowderBlossomLink2hit,
    SkillId::kCommon2GunpowderBlossomLink3hit,
    SkillId::kBeastTamerPawSwipe,
    SkillId::kBeastTamer2LeopardPaw,
    SkillId::kBeastTamer3FormationAttack,
    SkillId::kBeastTamer4FriendLauncher,
});
static_assert(std::ranges::is_sorted(kCommandSkills));

// is_dodge_skill 0xC6B960
constexpr auto kDodgeSkills = std::to_array<SkillId>({
    SkillId::kRangerEvasionBoost,
    SkillId::kSniperEvasionBoost,
    SkillId::kDual4ShadowMeld,
    SkillId::kWindBreaker3SecondWind,
    SkillId::kWildHunter3Flurry,
});
static_assert(std::ranges::is_sorted(kDodgeSkills));

// is_passive_skill_implemented_like_active_skill 0xC72020 ids past its 4 tests
constexpr auto kPassiveLikeActiveSkills = std::to_array<SkillId>({
    SkillId::kHeroRagingBlow17,
    SkillId::kArcherDoubleJump8,
    SkillId::kArcherDoubleJump9,
    SkillId::kArcherDoubleJump10,
    SkillId::kUnknownJett3Skill24,
    SkillId::kUnknownJett3Skill25,
    SkillId::kUnknownJett3Skill26,
    SkillId::kNoblesseElementalShiftHighJump,
    SkillId::kFlameWizardFlameElemental,
    SkillId::kFlameWizardFirewalk1027,
    SkillId::kFlameWizardFirewalk1028,
    SkillId::kFlameWizard2GreaterOrbitalFlame,
    SkillId::kFlameWizard2GreaterFlameElemental,
    SkillId::kFlameWizard3GrandOrbitalFlame,
    SkillId::kFlameWizard3GrandFlameElemental,
    SkillId::kFlameWizard3PhoenixRun1029,
    SkillId::kFlameWizard4FinalOrbitalFlame6,
    SkillId::kFlameWizard4FinalFlameElemental,
    SkillId::kFlameWizard4FlameBarrier12,
    SkillId::kFlameWizard4FiresOfCreation13,
    SkillId::kFlameWizard4FiresOfCreation14,
    SkillId::kNightWalker3DarknessAscending,
    SkillId::kEvanJrDragonFlight,
    SkillId::kHiddenJrCloseCall,
    SkillId::kHidden1SwiftStrike2ndHit,
    SkillId::kHidden1FlashFist2ndHit,
    SkillId::kHidden1SwiftStrike,
    SkillId::kHidden1FlashFist,
    SkillId::kHidden2GroundPound2ndHit,
    SkillId::kHidden2GroundPoundShockwave,
    SkillId::kHidden2GroundPound,
    SkillId::kHidden3ShockwavePunch2ndHit,
    SkillId::kHidden3ShockwavePunch3rdHit,
    SkillId::kHidden3ShockwavePunch,
    SkillId::kHidden4BombPunch2ndHit,
    SkillId::kHidden4BombPunch3rdHit,
    SkillId::kHidden4BombPunch4thHit,
    SkillId::kHidden4BombPunch,
    SkillId::kHidden4SpiritClaw,
    SkillId::kHidden4DeathMark,
    SkillId::kHidden4SoulSplitter,
    SkillId::kLuminous2BlackBlessing,
    SkillId::kUnknownDSlayerJrSkill183,
    SkillId::kUnknownDSlayerJrSkill184,
    SkillId::kUnknownDSlayerJrSkill186,
    SkillId::kBMage3DarkShock20,
    SkillId::kKaiser3TempestBladesTransfiguration,
    SkillId::kKaiser3DragonSlashTransfiguration,
    SkillId::kCommonCloseCall,
    SkillId::kZeroJrPiercingThrust,
    SkillId::kZeroJrShadowStrike,
    SkillId::kZero1AirRaid,
    SkillId::kZero1PiercingThrust,
    SkillId::kZero1ShadowStrike,
    SkillId::kZero1ShadowStrikeBlade,
    SkillId::kZero2ThrowingWeapon,
    SkillId::kZero2SpinCutter,
    SkillId::kZero2AdvancedSpinCutterSpiritSword,
    SkillId::kZero3WheelWind,
    SkillId::kZero3GrandRollingCrossBlade,
    SkillId::kZero3RollingAssault,
    SkillId::kZero3AdvancedRollingAssaultBlade,
    SkillId::kZero4FallingStar,
    SkillId::kZero4FallingStarShockWave,
    SkillId::kZero4EarthBreak,
    SkillId::kZero4WindStriker,
    SkillId::kZero4StormBreak,
    SkillId::kBeastTamerPawSwipe2,
    SkillId::kBeastTamerPawSwipe3,
    SkillId::kBeastTamerFuriousStrikes,
    SkillId::kUnknownBeastTamer2Skill1,
    SkillId::kBeastTamer2LeopardPounce,
    SkillId::kBeastTamer2LeopardRoar,
    SkillId::kBeastTamer3EkaGlider,
    SkillId::kBeastTamer3VerticalDraft,
});
static_assert(std::ranges::is_sorted(kPassiveLikeActiveSkills));

// is_forceatom_create_skill 0xC6B3F0 with its two rocket tests
constexpr auto kForceAtomCreateSkills = std::to_array<SkillId>({
    SkillId::kArchmageFirePoisonMegiddoFlame,
    SkillId::kThiefMasterMesoExplosion,
    SkillId::kFlameWizardOrbitalFlame1020,
    SkillId::kFlameWizard2GreaterOrbitalFlame,
    SkillId::kFlameWizard3GrandOrbitalFlame,
    SkillId::kFlameWizard4FinalOrbitalFlame6,
    SkillId::kHidden2FoxSpirits9,
    SkillId::kHidden4FireFoxSpirits110,
    SkillId::kDAvenger4NetherShield,
    SkillId::kMechanic2HomingBeacon,
    SkillId::kMechanic3AdvancedHomingBeacon,
    SkillId::kResHybridPinpointSalvo,
    SkillId::kResHybrid2PinpointSalvoRedesignA,
    SkillId::kResHybrid3PinpointSalvoRedesignB,
    SkillId::kResHybrid4PinpointSalvoPerfectDesign,
    SkillId::kABurster3SoulSeeker1100,
    SkillId::kCommonAirshipLv2,
});
static_assert(std::ranges::is_sorted(kForceAtomCreateSkills));

// is_userclone_summoned_able_skill 0xD02AF0
constexpr auto kUserCloneSummonedAbleSkills = std::to_array<SkillId>({
    SkillId::kNightWalkerLuckySeven1020,
    SkillId::kNightWalker2TripleThrow1020,
    SkillId::kNightWalker2TripleThrow1021,
    SkillId::kNightWalker3QuadStar1020,
    SkillId::kNightWalker3QuadStar1021,
    SkillId::kNightWalker3ShadowSpark1022,
    SkillId::kNightWalker3ShadowSpark1023,
    SkillId::kNightWalker4QuintupleStarCriticalChance,
    SkillId::kNightWalker4QuintupleStar1001,
    SkillId::kNightWalker4QuintupleStar1002,
});
static_assert(std::ranges::is_sorted(kUserCloneSummonedAbleSkills));

// is_teleport_skill 0xC6B840
constexpr auto kTeleportSkills = std::to_array<SkillId>({
    SkillId::kMagicianTeleport,
    SkillId::kManagerTeleport,
    SkillId::kAdminTeleport,
    SkillId::kFlameWizard2Teleport,
    SkillId::kFlameWizard2Flashfire,
    SkillId::kFlameWizard3PhoenixRun1029,
    SkillId::kPhantomJrShroudWalk,
    SkillId::kHiddenJrFoxTrot,
    SkillId::kEvan2Teleport,
    SkillId::kPhantom4Penombre1003,
    SkillId::kLuminousLightSpeed,
    SkillId::kBMageCombatTeleport,
    SkillId::kKannaEtherPulse,
    SkillId::kUnknownKannaSkill1007,
    SkillId::kKaiser3TransfigurationTeleport,
    SkillId::kCommonTeleport,
    SkillId::kCommonDangerDodge,
    SkillId::kCommon2EtherPulse,
    SkillId::kCommon2SoulBomb,
    SkillId::kZeroJrBurstLeap,
});
static_assert(std::ranges::is_sorted(kTeleportSkills));

// _FlameWizardSkillInfo::is_flame_spirit_mp_skill 0x1486BC0
constexpr auto kFlameSpiritMpSkills = std::to_array<SkillId>({
    SkillId::kFlameWizardOrbitalFlame1020,
    SkillId::kFlameWizardFlameBite,
    SkillId::kFlameWizard2GreaterOrbitalFlame,
    SkillId::kFlameWizard2FlameVortex,
    SkillId::kFlameWizard3GrandOrbitalFlame,
    SkillId::kFlameWizard3FlameTempest,
    SkillId::kFlameWizard3CinderMaelstrom,
    SkillId::kFlameWizard4FinalOrbitalFlame6,
    SkillId::kFlameWizard4BlazingExtinction1001,
    SkillId::kFlameWizard4ToweringInferno,
    SkillId::kFlameWizard4Cataclysm,
    SkillId::kFlameWizard4DragonBlaze1054,
});
static_assert(std::ranges::is_sorted(kFlameSpiritMpSkills));

// get_amplification 0xCDF5B0: the skills whose rate is x
constexpr auto kAmplificationRateSkills = std::to_array<SkillId>({
    SkillId::kNoviceOzFlameGear,
    SkillId::kWizardFirePoisonFlameOrb,
    SkillId::kWizardFirePoisonPoisonBreath,
    SkillId::kMageFirePoisonExplosion,
    SkillId::kMageFirePoisonPoisonMist,
    SkillId::kArchmageFirePoisonMystEruption,
    SkillId::kArchmageFirePoisonParalyze,
    SkillId::kArchmageFirePoisonMeteorShower1007,
    SkillId::kWizardThunderColdThunderBolt,
    SkillId::kWizardThunderColdColdBeam,
    SkillId::kMageThunderColdIceStrike,
    SkillId::kArchmageThunderColdChainLightning,
    SkillId::kArchmageThunderColdBlizzard1007,
    SkillId::kFlameWizardMagicClaw,
    SkillId::kFlameWizardOrbitalFlame1020,
    SkillId::kFlameWizardFlameBite,
    SkillId::kFlameWizard2GreaterOrbitalFlame,
    SkillId::kFlameWizard2FireArrow,
    SkillId::kFlameWizard2FirePillar,
    SkillId::kFlameWizard2FlameVortex,
    SkillId::kFlameWizard3GrandOrbitalFlame,
    SkillId::kFlameWizard3MeteorShower,
    SkillId::kFlameWizard3FlameGear,
    SkillId::kFlameWizard3FireStrike,
    SkillId::kFlameWizard3FlameTempest,
    SkillId::kFlameWizard3CinderMaelstrom,
    SkillId::kFlameWizard4FinalOrbitalFlame6,
    SkillId::kFlameWizard4BlazingExtinction1001,
    SkillId::kFlameWizard4ToweringInferno,
    SkillId::kFlameWizard4Cataclysm,
    SkillId::kFlameWizard4DragonBlaze1054,
    SkillId::kEvanMagicMissile,
    SkillId::kEvan2FireCircle,
    SkillId::kEvan3LightningBolt,
    SkillId::kEvan4IceBreath,
    SkillId::kEvan5MagicFlare,
    SkillId::kEvan6DragonThrust,
    SkillId::kEvan7FireBreath,
    SkillId::kEvan7KillerWings,
    SkillId::kEvan8Earthquake,
    SkillId::kEvan9Illusion,
    SkillId::kEvan9FlameWheel,
    SkillId::kEvan10Blaze,
    SkillId::kEvan10DarkFog,
    SkillId::kLuminous4Reflection,
    SkillId::kKanna2NimbusCurse,
    SkillId::kKanna4VanquisherCharm,
});
static_assert(std::ranges::is_sorted(kAmplificationRateSkills));

// is_soul_mp_skill 0xC70950 on get_novice_skill_from_race
constexpr auto kSoulMpSkills = std::to_array<SkillId>({
    SkillId::kCommonHellfireBurp,
    SkillId::kUnknownCommonSkill1211,
    SkillId::kCommonGetOuttaTheWay,
    SkillId::kCommonTheOneAndOnly,
    SkillId::kCommonWindPalm,
    SkillId::kCommonKittyClaws,
    SkillId::kCommonHotTotemDrop,
    SkillId::kCommonRockAndRollBaby,
    SkillId::kCommonMemories,
    SkillId::kCommonMoreThanACutie,
    SkillId::kCommonEmpressOfFlames,
    SkillId::kCommonHellfireSneeze,
    SkillId::kCommonCatSmack,
    SkillId::kCommonCuteOverload,
    SkillId::kCommonEmpressOfFury,
    SkillId::kCommonBaaaBaaaAttack,
    SkillId::kCommonBurningTotemDrop,
    SkillId::kCommonAQueenlyFragrance,
    SkillId::kCommonSnakeEye,
    SkillId::kCommonSnakeBite,
    SkillId::kCommonTerriblePianus,
    SkillId::kCommonHillaFury,
    SkillId::kCommonHillaThunder,
    SkillId::kCommonPinkPoisonFog,
    SkillId::kCommonAdvanceOfMagnus,
    SkillId::kCommonWrathOfMagnus,
    SkillId::kCommonMurgothStrangeCompany,
    SkillId::kCommonMurgothSuspiciousCompany,
    SkillId::kCommonBlackKnight,
    SkillId::kCommonPitchBlackKnight,
    SkillId::kCommonMadMage,
    SkillId::kCommonCompletelyMadMage,
    SkillId::kCommonRampantCyborg,
    SkillId::kCommonFullyRampantCyborg,
    SkillId::kCommonViciousHunter,
    SkillId::kCommonUtterlyViciousHunter,
    SkillId::kCommonBadBrawler,
    SkillId::kCommonRealBadBrawler,
});
static_assert(std::ranges::is_sorted(kSoulMpSkills));

// is_gage_point_skill 0xC6E5B0: the beginner ice skills of every race
constexpr auto kGagePointNoviceSkills = std::to_array<SkillId>({
    SkillId::kNoviceIceSmash,
    SkillId::kNoviceIceTempest,
    SkillId::kNoviceIceChop,
    SkillId::kNoviceIceCurse,
});

// 0x14C1262 tests the thousands digit of the id for a passive skill
constexpr int32_t kSkillKindDivisor = 1000;
constexpr int32_t kSkillKindModulo = 10;
constexpr auto kPassiveSkillKinds = std::to_array<int32_t>({0, 9});
// 0x14C1731 divides hpRCon by 100.0 into a share of BasicStat max HP
constexpr double kHpRConDivisor = 100.0;
// 0x14C145C refuses Enrage below one ComboCounter
constexpr int32_t kEnrageMinComboCounter = 1;
// 0x14C14C9 adds at most 8 ComboCostInc orbs to Panic
constexpr int32_t kMaxComboCostInc = 8;
// Each DevilCry n adds 30 force to Demon Cry
constexpr int32_t kDevilCryForcePerStack = 30;
// 0x14C19C5: the most force Demon Cry costs
constexpr int32_t kDemonCryMaxForce = 150;
// is_buff_skill 0xCD9170: skill types 10 to 16 keep the Larkness reduce off
constexpr int32_t kLarknessFreeSkillTypeFirst = 10;
constexpr int32_t kLarknessFreeSkillTypeLast = 16;
// The Larkness level data the client reads for the reduce
constexpr int32_t kLarknessLevel = 1;
// 0x14C1B33: Reincarnation n 1 makes the skill free
constexpr int32_t kReincarnationFree = 1;
// 0x14C1F68: Rocket Booster refuses below twice its MP cost
constexpr int32_t kRocketBoosterMpFactor = 2;
// get_required_combo_count 0xCDFDD0: the release hyper halves the cost
constexpr int32_t kComboTempestReleaseDivisor = 2;
// 0x14C13FF: the two rune skills always run at level 1
constexpr int32_t kRuneSkillLevel = 1;

// SKILLENTRY::GetLevelData 0xCBE7A0, which reads level 1 past the data
wz::SkillLevelData LevelData(const wz::SkillEntry* entry, const int32_t level) {
  return stat::LearnedSkill{.level = level, .entry = entry}.data();
}

// __ftol2_sse: a truncation, 0x80000000 for a value out of range
int32_t Ftol(const double value) {
  constexpr double kLow =
      static_cast<double>(std::numeric_limits<int32_t>::min()) - 1.0;
  constexpr double kHigh =
      static_cast<double>(std::numeric_limits<int32_t>::max()) + 1.0;
  if (std::isnan(value) || value <= kLow || value >= kHigh) {
    return std::numeric_limits<int32_t>::min();
  }
  return static_cast<int32_t>(value);
}

bool IsGagePointSkill(const int32_t skill_id) {
  return std::ranges::contains(
      kGagePointNoviceSkills,
      static_cast<SkillId>(skill::GetNoviceSkillFromRace(skill_id)));
}

// is_passive_skill_implemented_like_active_skill 0xC72020
bool IsPassiveSkillImplementedLikeActiveSkill(const int32_t skill_id) {
  return skill::IsSkillInSorted(kUpgradeSkills, skill_id) ||
         skill::IsSkillInSorted(kCommandSkills, skill_id) ||
         IsGagePointSkill(skill_id) ||
         skill::IsSkillInSorted(kDodgeSkills, skill_id) ||
         skill::IsSkillInSorted(kPassiveLikeActiveSkills, skill_id);
}

// A passive id is no active skill, past the Luminous mode skills
bool IsPassiveSkillId(const int32_t skill_id) {
  if (skill_id >= SkillIdValue(SkillId::kLuminousJrSunfire) &&
      (skill_id <= SkillIdValue(SkillId::kLuminousJrEclipse) ||
       IsSkill(skill_id, SkillId::kLuminousJrChangeLightDarkMode))) {
    return false;
  }
  const int32_t kind = skill_id / kSkillKindDivisor % kSkillKindModulo;
  return std::ranges::contains(kPassiveSkillKinds, kind) &&
         !IsPassiveSkillImplementedLikeActiveSkill(skill_id) &&
         !skill::IsSkillInSorted(kForceAtomCreateSkills, skill_id);
}

// CItemInfo::GetVehicleDoubleJumpLevel 0x986B80: 0 for a mount not an equip
int32_t GetVehicleLevel(const int32_t vehicle,
                        int32_t (wz::ItemTemplate::*level)() const) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(vehicle);
  if (item == nullptr || wz::ItemInfo::Get().GetEquipItem(*item) == nullptr) {
    return 0;
  }
  return (item->*level)();
}

// 0x14C1326 to 0x14C13FF: the vehicle skills run at the mount's level
int32_t GetVehicleSkillLevel(const stat::TemporaryStats& temporary,
                             const int32_t skill_id, const int32_t level) {
  int32_t (wz::ItemTemplate::*vehicle_level)() const = nullptr;
  switch (static_cast<SkillId>(skill_id)) {
    case SkillId::kUnknownCommonSkill1143:
      vehicle_level = &wz::ItemTemplate::vehicle_double_jump_level;
      break;
    case SkillId::kUnknownCommonSkill1197:
      vehicle_level = &wz::ItemTemplate::vehicle_glide_level;
      break;
    case SkillId::kCommonHighAltitudeFlight:
    case SkillId::kCommonFlyingBattleChairMount1332:
      vehicle_level = &wz::ItemTemplate::vehicle_new_flying_level;
      break;
    case SkillId::kCommonAutoPilotMount:
      vehicle_level = &wz::ItemTemplate::vehicle_navi_flying_level;
      break;
    case SkillId::kCommonLiberateTheCollapsingRune1429:
    case SkillId::kCommonLiberateTheDestructiveRune1431:
      return kRuneSkillLevel;
    default:
      return level;
  }
  const int32_t vehicle = temporary.GetValue(Cts::kRideVehicle);
  if (!stat::IsVehicle(vehicle)) {
    return level;
  }
  return GetVehicleLevel(vehicle, vehicle_level);
}

// get_amplification 0xCDF5B0's a3: x of the job's amplification, else 100
int32_t GetAmplificationRate(const character::CharacterData& character,
                             const int32_t skill_id) {
  const int32_t job = character.character_stat().job;
  const wz::SkillEntry* entry = nullptr;
  int32_t level = 0;
  constexpr int32_t kLiberatedMagic =
      SkillIdValue(SkillId::kFlameWizard3LiberatedMagic);
  if (skill::CheckSkillRoot(job, kLiberatedMagic)) {
    const skill::SkillLevel liberated =
        skill::GetSkillLevel(character, kLiberatedMagic);
    if (liberated.level != 0) {
      entry = liberated.entry;
      level = liberated.level;
    }
  }
  if (job::IsJobLine(job, Job::kEvan2) &&
      job - job::JobId(Job::kEvan2) >= kEvanAmplificationJobOffset) {
    const skill::SkillLevel magic = skill::GetSkillLevel(
        character, SkillIdValue(SkillId::kEvan7MagicAmplification));
    if (magic.level != 0) {
      entry = magic.entry;
      level = magic.level;
    }
  }
  if (entry == nullptr ||
      !skill::IsSkillInSorted(kAmplificationRateSkills, skill_id)) {
    return util::kPercent32;
  }
  return LevelData(entry, level).x();
}

// 0x14C1643: v of the summoned spirit's level for a spirit MP skill
int32_t GetFlameSpiritRate(const character::CharacterData& character,
                           const int32_t skill_id,
                           const ConsumeContext& context) {
  if (!job::IsFlameWizardJob(character.character_stat().job) ||
      !skill::IsSkillInSorted(kFlameSpiritMpSkills, skill_id) ||
      skill::GetSkillLevel(
          character, SkillIdValue(SkillId::kFlameWizard4FiresOfCreation1004))
              .level <= 0 ||
      context.flame_spirit_summon_skill_id == 0) {
    return util::kPercent32;
  }
  const skill::SkillLevel spirit =
      skill::GetSkillLevel(character, context.flame_spirit_summon_skill_id);
  if (spirit.entry == nullptr || spirit.level <= 0) {
    return util::kPercent32;
  }
  return LevelData(spirit.entry, spirit.level).v();
}

// SecondaryStat::GetIndieTempStatValueByReson 0xD07D90, in stat order
int32_t GetIndieTempStatValueByReson(const stat::TemporaryStats& temporary,
                                     const int32_t reason) {
  const stat::TemporaryStatEntry* found = nullptr;
  for (const stat::TemporaryStatEntry& entry : temporary.entries()) {
    if (stat::IsIndieTempStat(entry.stat) && entry.reason == reason &&
        entry.value != 0 && (found == nullptr || entry.stat < found->stat)) {
      found = &entry;
    }
  }
  return found != nullptr ? found->value : 0;
}

// is_buff_skill 0xCD9170: a skill type of 10 to 16
bool IsLarknessFreeSkillType(const wz::SkillEntry& entry) {
  return entry.skill_type() >= kLarknessFreeSkillTypeFirst &&
         entry.skill_type() <= kLarknessFreeSkillTypeLast;
}

// 0x14C1C09: the Luminous mode's y off a dark or mix skill's MP
int32_t GetLarknessReduce(const stat::TemporaryStats& temporary,
                          const wz::SkillEntry& entry, const int32_t skill_id) {
  if (IsLarknessFreeSkillType(entry) ||
      (!IsLarknessDarkSkill(skill_id) && !IsLarknessMixSkill(skill_id))) {
    return 0;
  }
  const int32_t larkness = temporary.GetReason(Cts::kLarkness);
  if (larkness == SkillIdValue(SkillId::kLuminousJrSunfire)) {
    return 0;
  }
  const wz::SkillEntry* mode = wz::SkillInfo::Get().GetSkill(larkness);
  return mode != nullptr ? LevelData(mode, kLarknessLevel).y() : 0;
}

// 0x14C1A49 to 0x14C1C85: the MP of a job past the force and free ones
int32_t GetGeneralMpCost(const character::CharacterData& character,
                         const stat::SecondaryStat& secondary,
                         const stat::TemporaryStats& temporary,
                         const wz::SkillEntry& entry,
                         const wz::SkillLevelData& data, const int32_t skill_id,
                         const int32_t rate, const ConsumeContext& context,
                         int32_t& hp) {
  const int32_t job = character.character_stat().job;
  int32_t mp = rate *
               (GetAmplificationRate(character, skill_id) * data.mp_con() /
                util::kPercent32) /
               util::kPercent32;
  const bool infinity = temporary.GetValue(Cts::kInfinity) != 0;
  if (infinity) {
    mp = 0;
  }
  int32_t reduce = temporary.GetValue(Cts::kConcentration);
  if (temporary.GetValue(Cts::kAdvancedBless) != 0 ||
      temporary.GetValue(Cts::kUsefulAdvancedBless) != 0) {
    reduce += stat::GetBlessMpConReduce(temporary);
  }
  reduce += secondary.mp_con_reduce();
  if (temporary.GetValue(Cts::kMechanic) > 0 &&
      context.mechanic_mode == skill_id &&
      IsSkill(skill_id, SkillId::kMechanic3TankMech)) {
    mp = data.w();
  }
  const int32_t teleport_mastery = temporary.GetValue(Cts::kTeleportMasteryOn);
  if (IsTeleportSkill(skill_id) && teleport_mastery > 0 && !infinity) {
    mp += teleport_mastery;
  }
  if (temporary.GetValue(Cts::kReincarnation) == kReincarnationFree) {
    mp = 0;
    hp = 0;
  }
  if (job::IsLuminousJob(job)) {
    reduce += GetLarknessReduce(temporary, entry, skill_id);
  }
  return mp * (context.farm_psd_x + reduce) / -util::kPercent32 + mp;
}

// 0x14C18AA to 0x14C1C85: the MP, or the force of a demon or Zero
int32_t GetMpCost(const character::CharacterData& character,
                  const stat::SecondaryStat& secondary,
                  const stat::TemporaryStats& temporary,
                  const wz::SkillEntry& entry, const wz::SkillLevelData& data,
                  const int32_t skill_id, const int32_t rate,
                  const ConsumeContext& context, int32_t& hp) {
  const int32_t job = character.character_stat().job;
  if (job::IsZeroJob(job)) {
    const bool tag_free = context.zero_tag_possible ||
                          (temporary.GetValue(Cts::kNotDamaged) > 0 &&
                           temporary.GetReason(Cts::kNotDamaged) ==
                               SkillIdValue(SkillId::kZeroJrTimeHolding));
    return tag_free ? 0 : data.force_con();
  }
  if (stat::IsDSlayerJobBorn(job)) {
    if (temporary.GetValue(Cts::kInfinityForce) > 0) {
      return 0;
    }
    if (!IsSkill(skill_id, SkillId::kDSlayer4DemonCry)) {
      return data.force_con();
    }
    int32_t force = data.force_con();
    const stat::TemporaryStatEntry* devil_cry = temporary.Get(Cts::kDevilCry);
    if (devil_cry != nullptr && devil_cry->value != 0 &&
        context.now - devil_cry->expire < constants::kDevilCryWindow) {
      force += kDevilCryForcePerStack * devil_cry->value;
    }
    return std::min(force, kDemonCryMaxForce);
  }
  if (job::IsAngelicBursterJob(job) ||
      (context.user_clone &&
       skill::IsSkillInSorted(kUserCloneSummonedAbleSkills, skill_id))) {
    return 0;
  }
  if (job::IsKannaJob(job)) {
    return data.ep_con();
  }
  return GetGeneralMpCost(character, secondary, temporary, entry, data,
                          skill_id, rate, context, hp);
}

// 0x14C180D: Combo Recharge costs x of max HP, refused below z of it
ConsumeResult GetComboRechargeHp(const character::CharacterData& character,
                                 const stat::BasicStat& basic,
                                 const wz::SkillLevelData& data, int32_t& hp) {
  int32_t x = data.x();
  int32_t z = data.z();
  const skill::SkillLevel release = skill::GetSkillLevel(
      character, SkillIdValue(SkillId::kAran4ComboRechargeRelease));
  if (release.level > 0 && release.entry != nullptr) {
    const wz::SkillLevelData release_data =
        LevelData(release.entry, release.level);
    x = release_data.x();
    z = release_data.z();
  }
  if (z * basic.mhp / util::kPercent32 > character.character_stat().hp) {
    return ConsumeResult::kNoHp;
  }
  hp = x * basic.mhp / util::kPercent32;
  return ConsumeResult::kOk;
}

// 0x14C145C to 0x14C14E8: the Hero skills that spend combo orbs
ConsumeResult CheckComboOrbs(const stat::TemporaryStats& temporary,
                             const wz::SkillLevelData& data,
                             const int32_t skill_id) {
  const int32_t orbs = temporary.GetValue(Cts::kComboCounter);
  if (IsSkill(skill_id, SkillId::kHeroEnrage)) {
    return orbs < kEnrageMinComboCounter ? ConsumeResult::kNotUsable
                                         : ConsumeResult::kOk;
  }
  if (!IsSkill(skill_id, SkillId::kCrusaderPanic) &&
      !IsSkill(skill_id, SkillId::kHeroPuncture)) {
    return ConsumeResult::kOk;
  }
  int32_t cost = data.y();
  const int32_t cost_inc = temporary.GetValue(Cts::kComboCostInc);
  if (IsSkill(skill_id, SkillId::kCrusaderPanic) && cost_inc > 0) {
    cost += std::min(cost_inc, kMaxComboCostInc);
  }
  return orbs <= cost ? ConsumeResult::kNoComboOrb : ConsumeResult::kOk;
}

// 0x14C1D8F to 0x14C1DFF: the passives' global and per-skill cost rates
void ApplyPassiveCostRates(const character::CharacterData& character,
                           const stat::TemporaryStats& temporary,
                           const stat::PassiveSkillData& psd,
                           const int32_t skill_id, int32_t& hp, int32_t& mp) {
  const stat::AdditionPsd* addition = psd.FindAdditionPsd(skill_id);
  if (temporary.GetValue(Cts::kInfinityForce) == 0 &&
      job::IsDSlayerJob(character.character_stat().job)) {
    int32_t reduce = psd.reduce_force_r;
    if (mp > 0 && addition != nullptr) {
      reduce += addition->reduce_force_r;
    }
    mp = std::max(mp + mp * reduce / -util::kPercent32, 0);
  }
  const int32_t cost_mp_r = util::kPercent32 + psd.cost_mp_r +
                            (addition != nullptr ? addition->cost_mp_r : 0);
  const int32_t cost_hp_r = util::kPercent32 + psd.cost_hp_r +
                            (addition != nullptr ? addition->cost_hp_r : 0);
  mp = std::max(mp * cost_mp_r / util::kPercent32, 0);
  hp = std::max(hp * cost_hp_r / util::kPercent32, 0);
}

// 0x14C2006: the itemCon copies in its tab, refused outside tabs 1 to 5
bool HasItemCost(const character::CharacterData& character,
                 const wz::SkillLevelData& data) {
  const int32_t item_id = data.item_con();
  if (item_id == 0 || data.item_con_no() <= 0) {
    return true;
  }
  if (!item::GetInventoryType(item_id).has_value()) {
    return false;
  }
  return data.item_con_no() <= inventory::GetSlotItemCount(character, item_id);
}

}  // namespace

// get_required_combo_count 0xCDFDD0 outside PvP
int32_t GetRequiredComboCount(const character::CharacterData& character,
                              const stat::TemporaryStats& temporary,
                              const int32_t skill_id) {
  const bool tempest = IsSkill(skill_id, SkillId::kAran4ComboTempest);
  int32_t divisor = 1;
  if (tempest &&
      skill::GetSkillLevel(character,
                           SkillIdValue(SkillId::kAran4ComboTempestRelease))
              .level > 0) {
    divisor = kComboTempestReleaseDivisor;
  }
  const skill::SkillLevel level = skill::GetSkillLevel(character, skill_id);
  if (level.entry == nullptr || level.level <= 0) {
    return 0;
  }
  const wz::SkillLevelData data = LevelData(level.entry, level.level);
  int32_t count = data.aran_combo_con();
  if (tempest) {
    const double scale =
        std::pow(static_cast<double>(data.u()),
                 static_cast<double>(temporary.GetValue(Cts::kComboTempest)));
    const int32_t base = count / divisor;
    count = Ftol(static_cast<double>(base) * scale);
    if (const int32_t cap = data.v(); cap > 0 && count >= cap) {
      return cap;
    }
  }
  return count;
}

std::string_view ConsumeResultName(const ConsumeResult result) {
  switch (result) {
    case ConsumeResult::kOk:
      return "ok";
    case ConsumeResult::kNotUsable:
      return "not usable";
    case ConsumeResult::kNoHp:
      return "not enough HP";
    case ConsumeResult::kNoMp:
      return "not enough MP";
    case ConsumeResult::kNoMoney:
      return "not enough mesos";
    case ConsumeResult::kNoComboOrb:
      return "not enough combo orbs";
    case ConsumeResult::kNoSurplusSupply:
      return "not enough surplus supply";
    case ConsumeResult::kNoSoulMp:
      return "not enough soul MP";
    case ConsumeResult::kNoAranCombo:
      return "not enough Aran combo";
    case ConsumeResult::kNoItem:
      return "not enough of the item cost";
  }
  return "unknown";
}

bool IsTeleportSkill(const int32_t skill_id) {
  return skill::IsSkillInSorted(kTeleportSkills, skill_id);
}

bool IsSoulMpSkill(const int32_t skill_id) {
  return skill::IsSkillInSorted(kSoulMpSkills,
                                skill::GetNoviceSkillFromRace(skill_id));
}

ActiveSkillConsume CheckConsumeForActiveSkill(
    const character::CharacterData& character, const stat::BasicStat& basic,
    const stat::SecondaryStat& secondary, const stat::TemporaryStats& temporary,
    const stat::PassiveSkillData& psd, const int32_t skill_id,
    const int32_t skill_level, const ConsumeContext& context) {
  ActiveSkillConsume consume;
  if (IsPassiveSkillId(skill_id)) {
    return consume;
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  if (entry == nullptr) {
    return consume;
  }
  if (IsSoulMpSkill(skill_id)) {
    const int32_t soul = LevelData(entry, skill_level).soul_mp_con();
    if (soul == 0 || soul > temporary.GetValue(Cts::kSoulMP)) {
      consume.result = ConsumeResult::kNoSoulMp;
      return consume;
    }
    consume.soul_mp = soul;
  }
  const int32_t level = GetVehicleSkillLevel(temporary, skill_id, skill_level);
  if (level <= 0) {
    return consume;
  }
  const wz::SkillLevelData data = LevelData(entry, level);
  if (const ConsumeResult orbs = CheckComboOrbs(temporary, data, skill_id);
      orbs != ConsumeResult::kOk) {
    consume.result = orbs;
    return consume;
  }
  const int32_t power = temporary.GetValue(Cts::kAmaranthGenerator) != 0 ||
                                context.keydown_power_paid ||
                                !job::IsXenonJob(basic.job)
                            ? 0
                            : data.power_con();
  if (temporary.GetValue(Cts::kSurplusSupply) < power) {
    consume.result = ConsumeResult::kNoSurplusSupply;
    return consume;
  }
  const int32_t rate = GetFlameSpiritRate(character, skill_id, context);
  int32_t hp = data.hp_con();
  if (const double share = data.hp_r_con() / kHpRConDivisor; share > 0.0) {
    hp += Ftol(share * basic.mhp);
  }
  if (IsSkill(skill_id, SkillId::kAran3ComboRecharge)) {
    if (const ConsumeResult recharge =
            GetComboRechargeHp(character, basic, data, hp);
        recharge != ConsumeResult::kOk) {
      consume.result = recharge;
      return consume;
    }
  }
  const int32_t job = character.character_stat().job;
  if (job::IsDAvengerJob(job) &&
      GetIndieTempStatValueByReson(
          temporary, SkillIdValue(SkillId::kDAvenger4ForbiddenContract)) > 0) {
    hp = 0;
  }
  int32_t mp = GetMpCost(character, secondary, temporary, *entry, data,
                         skill_id, rate, context, hp);
  ApplyPassiveCostRates(character, temporary, psd, skill_id, hp, mp);
  if (IsSkill(skill_id, SkillId::kPhantomJrShroudWalk) &&
      temporary.GetValue(Cts::kInvisible) != 0 &&
      temporary.GetReason(Cts::kInvisible) == skill_id) {
    mp = 0;
  }
  const character::CharacterStat& character_stat = character.character_stat();
  if (hp > 0 && hp >= character_stat.hp) {
    if (!job::IsDAvengerJob(job)) {
      consume.result = ConsumeResult::kNoHp;
      return consume;
    }
    hp = 0;
  }
  const bool force_from_energy = job::IsViperJob(job) &&
                                 temporary.viper_energy_charge() != 0 &&
                                 data.force_con() != 0;
  const int32_t larkness = temporary.GetReason(Cts::kLarkness);
  // CUserLocal::Update 0x1529997 keeps lightmage holds without enough MP
  if (!context.zero_keydown_mp && skill::IsKeydownSkill(skill_id) &&
      job::IsLuminousJob(skill::GetSkillRoot(skill_id)) &&
      (IsSkill(larkness, SkillId::kLuminousJrEclipse) ||
       IsEquilibriumSkill(larkness))) {
    mp = std::min(mp, character_stat.mp);
  }
  if (mp > 0 && mp > character_stat.mp && !force_from_energy) {
    consume.result = ConsumeResult::kNoMp;
    return consume;
  }
  if (job::IsJobBranch(job, Job::kMechanic) &&
      IsSkill(skill_id, SkillId::kMechanicRocketBooster) &&
      context.rocket_booster_ready && mp > 0 &&
      kRocketBoosterMpFactor * mp > character_stat.mp) {
    consume.result = ConsumeResult::kNoMp;
    return consume;
  }
  if ((context.zero_keydown_mp && skill::IsKeydownSkill(skill_id)) ||
      IsSkill(skill_id, SkillId::kNightWalker4DarkOmen)) {
    mp = 0;
  }
  if (const int32_t money = data.money_con();
      money != 0 && money > character_stat.money) {
    consume.result = ConsumeResult::kNoMoney;
    return consume;
  }
  if (!HasItemCost(character, data)) {
    consume.result = ConsumeResult::kNoItem;
    return consume;
  }
  const int32_t combo =
      job::IsAranJob(basic.job) && temporary.GetValue(Cts::kComboUnlimited) == 0
          ? GetRequiredComboCount(character, temporary, skill_id)
          : 0;
  if (combo > context.aran_combo) {
    consume.result = ConsumeResult::kNoAranCombo;
    return consume;
  }
  consume.combo = combo;
  consume.result = ConsumeResult::kOk;
  consume.hp = hp;
  consume.mp = force_from_energy ? 0 : mp;
  consume.force = force_from_energy ? data.force_con() : 0;
  consume.money = data.money_con();
  consume.power = power;
  if (data.item_con() != 0 && data.item_con_no() > 0) {
    consume.item_id = data.item_con();
    consume.item_count = data.item_con_no();
  }
  return consume;
}

}  // namespace lonems::game::combat
