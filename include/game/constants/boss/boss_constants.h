#ifndef LONEMS_GAME_CONSTANTS_BOSS_BOSS_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_BOSS_BOSS_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

inline constexpr std::array<std::string_view, 2> kZakumAltarReactorNames{
    "boss", "easyboss"};
// The altar reactor script's signal once the Eye of Fire is offered
inline constexpr int32_t kZakumSummonSignal = 1;

inline constexpr bool kHorntailHeadTrembleHeavy = false;
inline constexpr int32_t kHorntailHeadTrembleDelayMs = 0;
inline constexpr uint16_t kHorntailHeadTrembleForce = 10;
inline constexpr std::string_view kHorntailBgm = "Bgm14/HonTale";

inline constexpr int32_t kHorntailSummonHeadSignal = 1;
inline constexpr int32_t kHorntailNextRoomSignal = 2;
inline constexpr int32_t kHorntailSummonSignal = 3;

inline constexpr int32_t kChaosHorntailHpTagFirstStage = 8810118;
inline constexpr int32_t kChaosHorntailHpTagLastStage = 8810122;
inline constexpr int64_t kChaosHorntailHpTagUnit = 1000;

inline constexpr int32_t kPinkBeanSummonSignal = 1;
inline constexpr int32_t kPinkBeanBackSignal = 2;
inline constexpr std::string_view kPinkBeanClearText =
    "Oh, the exploration team who has defeated Pink Bean with undying fervor! "
    "You are the true victors of time!";

inline constexpr int32_t kHillaBackSignal = 1;
inline constexpr int32_t kHillaNextRoomSignal = 2;

inline constexpr int32_t kRemainLifeType45FieldType = 45;
inline constexpr int32_t kRemainLifeType45Field = 262031300;
inline constexpr int32_t kRemainLifeNoWheelDeathCount = 15;
inline constexpr std::array<int32_t, 3> kRemainLifeFieldTypes{
    kRemainLifeType45FieldType, 51, 96};
inline constexpr int32_t kMaxDeathCountInfoValue = 99;
inline constexpr int32_t kDeathCountInfoUiType = 94;

struct MobHpTagRule {
  int32_t first_template = 0;
  int32_t last_template = 0;
  int64_t minimum = 0;
};

inline constexpr std::array kMobHpTagRules{
    MobHpTagRule{.first_template = kChaosHorntailHpTagFirstStage,
                 .last_template = kChaosHorntailHpTagLastStage,
                 .minimum = kChaosHorntailHpTagUnit},
};

inline constexpr std::string_view kMagnusGasEffect = "sleepGas";
inline constexpr uint32_t kUnknownDebuffObjDataType = 0;

inline constexpr int32_t kVonLeonSummonSignal = 1;
inline constexpr int32_t kVonLeonPrisonKey = 4032860;
inline constexpr std::string_view kVonLeonClearText =
    "You have defeated Von Leon the Lion King. Exit through the main entrance "
    "in the Audience Room.";

inline constexpr int32_t kRanmaruSummonSignal = 1;
inline constexpr size_t kRanmaruMaxFirePillars = 24;

inline constexpr int32_t kVellumSummonSignal = 1;

inline constexpr int32_t kVonBonSummonSignal = 1;
inline constexpr int32_t kVonBonEnterRealmSignal = 2;
inline constexpr int64_t kEncounterSignalDetailUnit = int64_t{1} << 32;

inline constexpr int32_t kArkariumSummonSignal = 1;
inline constexpr int32_t kArkariumPrisonEnterSignal = 2;
inline constexpr int32_t kArkariumPrisonExitSignal = 3;
inline constexpr uint16_t kArkariumRhinneQuestRecord = 31191;
inline constexpr std::array<std::string_view, 4> kArkariumMarbleNames{
    "marble1", "marble2", "marble3", "marble4"};
inline constexpr std::string_view kArkariumSealReactorName = "break1";
inline constexpr int32_t kArkariumBrokenReactorState = 1;
inline constexpr size_t kMaxArkariumPrisonCopies = 10;

inline constexpr int32_t kCrimsonQueenWakeSignal = 1;
inline constexpr int32_t kCrimsonQueenOpenBoxSignal = 2;
inline constexpr size_t kMaxBossForms = 8;
inline constexpr size_t kMaxBossFormLinks = 4;
inline constexpr std::chrono::milliseconds kBossFormDeferMs{500};
inline constexpr std::chrono::milliseconds kBossFormBindWait{2000};
inline constexpr size_t kMaxDazzleCasts = 8;

inline constexpr int32_t kPierreOpenBoxSignal = 1;
inline constexpr size_t kMaxFormBodies = 2;
inline constexpr std::chrono::milliseconds kFormStepDeferMs{500};
inline constexpr std::chrono::milliseconds kFormSwapFallbackMs{1620};
inline constexpr std::string_view kPierreWelcomeText =
    "From the bottom of my heart, welcome to the tea party!";
inline constexpr std::string_view kPierreFireworkScreen = "rootabyss/firework";
inline constexpr std::string_view kPierreFireworkSound = "rootabyss/firework";
inline constexpr std::string_view kPierreHatEffect = "CapEffect";

inline constexpr int32_t kLotusSkipSignal = 1;
inline constexpr int32_t kLotusLaserSignal = 2;
inline constexpr int32_t kLotusCastSignal = 3;
inline constexpr int64_t kLotusLaserReverseDetail = 1;
inline constexpr int64_t kLotusLaserFasterDetail = 2;
inline constexpr int64_t kLotusLaserSlowerDetail = 3;
inline constexpr int64_t kLotusCastSkillUnit = 1000;

inline constexpr int32_t kPapulatusSummonSignal = 1;
inline constexpr int32_t kOriginOfClocktower = 220080001;
inline constexpr std::string_view kPapulatusCrackReactorName = "boss";
inline constexpr std::string_view kPapulatusSummonBgm = "Bgm09/TimeAttack";
inline constexpr std::string_view kPapulatusSummonNotice =
    "The crack of dimension was filled by the <Piece of Cracked Dimension>.";

inline constexpr std::string_view kCygnusStandInParam = "standIn";
inline constexpr std::string_view kCygnusBossXParam = "bossX";
inline constexpr std::string_view kCygnusBossYParam = "bossY";
inline constexpr std::string_view kCygnusGardenParam = "garden";
inline constexpr std::string_view kCygnusWeatherItemParam = "weatherItem";
inline constexpr std::string_view kCygnusOpeningMsParam = "openingMs";
inline constexpr std::string_view kCygnusGenesisAttackParam = "genesisAttack";
inline constexpr std::string_view kCygnusGenesisDelayParam = "genesisDelay";
inline constexpr std::string_view kCygnusFsmHealParam = "fsmHeal";
inline constexpr std::string_view kCygnusFsmTickMsParam = "fsmTickMs";
inline constexpr std::string_view kCygnusGardenWaveParam = "gardenWave";
inline constexpr std::string_view kCygnusGardenXParam = "gardenX";
inline constexpr std::string_view kCygnusGardenYParam = "gardenY";
inline constexpr std::string_view kCygnusOpeningLine =
    "It's been a long time since I've had guests. It's been even longer since "
    "any have left alive.";
inline constexpr std::string_view kCygnusGenesisWarning =
    "Cygnus is gathering the power of darkness!";
inline constexpr std::string_view kCygnusClearText =
    "You have defeated Cygnus. Please leave through the gate of Cygnus's "
    "Chamber.";
inline constexpr int32_t kCygnusGardenSummonLevel = 228;
inline constexpr size_t kMaxCygnusLeftoverTemplates = 20;
inline constexpr size_t kMaxCygnusGardenTemplates = 8;
inline constexpr size_t kMaxCygnusGardenSpawns = 30;

inline constexpr std::chrono::seconds kOnekillAnswerWindow{3};
inline constexpr uint8_t kSetDeadPlainEffect = 0;
inline constexpr size_t kMaxClearDiseases = 8;

inline constexpr size_t kMaxFsmSkillSlots = 8;
inline constexpr size_t kDamageLedgerEntries = 256;
inline constexpr size_t kMaxDeathReturns = 32;
inline constexpr size_t kMaxEncounterReactorViews = 64;

// Black Bean's wait before commanding its late skill again with no controller
inline constexpr std::chrono::milliseconds kBlackBeanCommandRetry{1000};
inline constexpr int32_t kBlackBean = 9420620;
// MobSkill 218 has no KMST name. Only Black Bean's attacks carry it
inline constexpr int32_t kBlackBeanAttackDisease = 218;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_BOSS_BOSS_CONSTANTS_H_
