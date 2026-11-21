#ifndef LONEMS_GAME_CONSTANTS_CHARACTER_LEVEL_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_CHARACTER_LEVEL_CONSTANTS_H_

#include <array>
#include <cstdint>
#include <limits>
#include <span>

namespace lonems::game::constants {

// AP every level up gives
inline constexpr int16_t kLevelUpAp = 5;
// SP a level up adds to the book of its level band
inline constexpr int32_t kLevelUpSp = 3;
// get_default_provide_sp 0xE581A0 adds 1 SP a decade from 101, none past 140
inline constexpr int32_t kSteppedSpFirstLevel = 101;
inline constexpr int32_t kSteppedSpLastLevel = 140;
// get_default_provide_sp 0xE581A0 doubles the levels ending in 0, 3, 6 or 9
inline constexpr int32_t kDoubleSpLevelStep = 3;
inline constexpr int32_t kDoubleSpMultiplier = 2;

// The level ups above the band before it up to last_level each add sp to
// book, whatever job the character holds then
struct SpBand {
  uint8_t book = 0;
  int32_t last_level = 0;
  int32_t sp = 0;
};

// What an advancement to a job level detail adds to book
struct SpStage {
  int32_t job_level_detail = 0;
  uint8_t book = 0;
  int32_t sp = 0;
  int16_t ap = 0;
};

// One class's books. Level ups up to first_level are a beginner's and earn
// nothing until the first advancement adds their band SP
struct SpSchedule {
  int32_t first_level = 0;
  std::span<const SpBand> bands;
  std::span<const SpStage> stages;
  // A second book each level up pays the band's SP into too, 0 for none
  uint8_t split_book = 0;
  // Level ups pay get_default_provide_sp 0xE581A0 instead of the band's SP
  bool stepped_sp = false;
};

inline constexpr int32_t kOpenBandEnd = std::numeric_limits<int32_t>::max();
inline constexpr uint8_t kSingleSpBook = 0;

// Job levels 1 to 4 taken at 10, 30, 60 and 100
inline constexpr std::array<SpBand, 4> kStandardSpBands = {{
    {.book = 1, .last_level = 30, .sp = kLevelUpSp},
    {.book = 2, .last_level = 60, .sp = kLevelUpSp},
    {.book = 3, .last_level = 100, .sp = kLevelUpSp},
    {.book = 4, .last_level = kOpenBandEnd, .sp = kLevelUpSp},
}};
inline constexpr std::array<SpStage, 4> kStandardSpStages = {{
    {.job_level_detail = 1, .book = 1, .sp = 5, .ap = 0},
    {.job_level_detail = 2, .book = 2, .sp = 5, .ap = 0},
    {.job_level_detail = 3, .book = 3, .sp = 10, .ap = 5},
    {.job_level_detail = 4, .book = 4, .sp = 3, .ap = 5},
}};
inline constexpr SpSchedule kStandardSpSchedule = {.first_level = 10,
                                                   .bands = kStandardSpBands,
                                                   .stages = kStandardSpStages,
                                                   .stepped_sp = true};

// Evan's ten job levels taken at 10, 20, 30, 40, 50, 60, 80, 100, 120, 160
inline constexpr std::array<SpBand, 10> kEvanSpBands = {{
    {.book = 1, .last_level = 20, .sp = kLevelUpSp},
    {.book = 2, .last_level = 30, .sp = kLevelUpSp},
    {.book = 3, .last_level = 40, .sp = kLevelUpSp},
    {.book = 4, .last_level = 50, .sp = kLevelUpSp},
    {.book = 5, .last_level = 60, .sp = kLevelUpSp},
    {.book = 6, .last_level = 80, .sp = kLevelUpSp},
    {.book = 7, .last_level = 100, .sp = kLevelUpSp},
    {.book = 8, .last_level = 120, .sp = kLevelUpSp},
    {.book = 9, .last_level = 160, .sp = kLevelUpSp},
    {.book = 10, .last_level = kOpenBandEnd, .sp = kLevelUpSp},
}};
inline constexpr std::array<SpStage, 10> kEvanSpStages = {{
    {.job_level_detail = 1, .book = 1, .sp = 10, .ap = 0},
    {.job_level_detail = 2, .book = 2, .sp = 10, .ap = 0},
    {.job_level_detail = 3, .book = 3, .sp = 10, .ap = 0},
    {.job_level_detail = 4, .book = 4, .sp = 10, .ap = 0},
    {.job_level_detail = 5, .book = 5, .sp = 10, .ap = 0},
    {.job_level_detail = 6, .book = 6, .sp = 5, .ap = 5},
    {.job_level_detail = 7, .book = 7, .sp = 5, .ap = 0},
    {.job_level_detail = 8, .book = 8, .sp = 5, .ap = 5},
    {.job_level_detail = 9, .book = 9, .sp = 3, .ap = 0},
    {.job_level_detail = 10, .book = 10, .sp = 3, .ap = 0},
}};
inline constexpr SpSchedule kEvanSpSchedule = {
    .first_level = 10, .bands = kEvanSpBands, .stages = kEvanSpStages};

// CUISkill::Draw 0x121AB30 reads the book of the tab, one per job level
inline constexpr std::array<SpBand, 6> kDualBladeSpBands = {{
    {.book = 1, .last_level = 20, .sp = kLevelUpSp},
    {.book = 2, .last_level = 30, .sp = kLevelUpSp},
    {.book = 3, .last_level = 45, .sp = kLevelUpSp},
    {.book = 4, .last_level = 60, .sp = kLevelUpSp},
    {.book = 5, .last_level = 100, .sp = kLevelUpSp},
    {.book = 6, .last_level = kOpenBandEnd, .sp = kLevelUpSp},
}};
// On time, books 2 to 5 max 430 to 433 only with their mastery books
inline constexpr std::array<SpStage, 6> kDualBladeSpStages = {{
    {.job_level_detail = 1, .book = 1, .sp = 5, .ap = 0},
    {.job_level_detail = 2, .book = 2, .sp = 5, .ap = 0},
    {.job_level_detail = 3, .book = 3, .sp = 20, .ap = 0},
    {.job_level_detail = 4, .book = 4, .sp = 10, .ap = 0},
    {.job_level_detail = 5, .book = 5, .sp = 0, .ap = 5},
    {.job_level_detail = 6, .book = 6, .sp = 3, .ap = 5},
}};
inline constexpr SpSchedule kDualBladeSpSchedule = {
    .first_level = 10,
    .bands = kDualBladeSpBands,
    .stages = kDualBladeSpStages,
    .stepped_sp = true};

// CUISkillForZero::Draw 0x124AB40 shows the Alpha SP from book 1, Beta's from 2
inline constexpr uint8_t kZeroAlphaSpBook = 1;
inline constexpr uint8_t kZeroBetaSpBook = 2;
// Each form earns 3 a level and needs 310 for its skills by level 200
inline constexpr std::array<SpBand, 1> kZeroSpBands = {{
    {.book = kZeroAlphaSpBook, .last_level = kOpenBandEnd, .sp = kLevelUpSp},
}};
inline constexpr SpSchedule kZeroSpSchedule = {.first_level = 100,
                                               .bands = kZeroSpBands,
                                               .stages = {},
                                               .split_book = kZeroBetaSpBook};

// Beast Tamer's four trees share the single SP, too little to max them all
inline constexpr std::array<SpBand, 1> kBeastTamerSpBands = {{
    {.book = kSingleSpBook, .last_level = kOpenBandEnd, .sp = kLevelUpSp},
}};
// No v162.4 Beast Tamer job change exists, so no stage grant
inline constexpr SpSchedule kBeastTamerSpSchedule = {
    .first_level = 10, .bands = kBeastTamerSpBands, .stages = {}};

// GM jobs keep the single SP and get nothing on a job change
inline constexpr std::array<SpBand, 1> kSingleSpBands = {{
    {.book = kSingleSpBook, .last_level = kOpenBandEnd, .sp = kLevelUpSp},
}};
inline constexpr SpSchedule kSingleSpSchedule = {
    .first_level = 10, .bands = kSingleSpBands, .stages = {}};
// Max HP or MP one AP adds
inline constexpr int32_t kApMaxHpMpGain = 20;
// get_IncValArray 0xD0142C AP row 0x1B0AC00: a Demon Avenger's Max HP per AP
inline constexpr int32_t kDAvengerApMaxHpGain = 30;
// Mesos a character can hold
inline constexpr int64_t kMaxMoney = 9'999'999'999;
// GW_CharacterStat keeps str, dex, int and luk in a short
inline constexpr int16_t kMaxBasicStat = 32'767;
// CUIStatChange::SetButtons 0x12D53E0 keeps a basic stat above 4
inline constexpr int32_t kMinBasicStat = 4;
// SendAbilityResetItemUseRequest 0x16859B0 refuses a refund above this
inline constexpr int32_t kMaxAbilityResetRefund = 19'980;
// SendAbilityResetItemUseRequest 0x16859B0 refuses a beginner this low
inline constexpr int32_t kAbilityResetRefusedBeginnerLevel = 10;
// GMS caps max HP and max MP at 500,000
inline constexpr int32_t kMaxHpMp = 500'000;
// GMS fame stays within -30,000 and 30,000
inline constexpr int32_t kMinPop = -30'000;
inline constexpr int32_t kMaxPop = 30'000;
// CWvsContext::OnGivePopularityResult 0x16F4A50 mode 2, StringPool 351
inline constexpr int32_t kMinGivePopularityLevel = 15;
// OnGivePopularityResult mode 3: one give a day
inline constexpr int64_t kGivePopularityDayMillis = 86'400'000;
// OnGivePopularityResult mode 4: one give per target a month
inline constexpr int64_t kGivePopularityMonthMillis = 2'592'000'000;
// The smallest pile a character may throw out
inline constexpr int32_t kMinDropMoney = 10;
// CUIItem::OnDropMoney 0x10108E0 offers up to this many mesos
inline constexpr int32_t kMaxDropMoney = 50'000;

// Max HP and MP one level up adds
struct LevelUpHpMp {
  int32_t max_hp = 0;
  int32_t max_mp = 0;
};

inline constexpr LevelUpHpMp kBeginnerGain = {.max_hp = 16, .max_mp = 10};
inline constexpr LevelUpHpMp kWarriorGain = {.max_hp = 68, .max_mp = 4};
inline constexpr LevelUpHpMp kMagicianGain = {.max_hp = 14, .max_mp = 22};
inline constexpr LevelUpHpMp kArcherThiefGain = {.max_hp = 24, .max_mp = 14};
inline constexpr LevelUpHpMp kPirateGain = {.max_hp = 26, .max_mp = 18};
inline constexpr LevelUpHpMp kAranGain = {.max_hp = 48, .max_mp = 4};
inline constexpr LevelUpHpMp kEvanGain = {.max_hp = 20, .max_mp = 35};
inline constexpr LevelUpHpMp kLuminousGain = {.max_hp = 20, .max_mp = 198};
inline constexpr LevelUpHpMp kBattleMageGain = {.max_hp = 38, .max_mp = 22};
inline constexpr LevelUpHpMp kDemonSlayerGain = {.max_hp = 56, .max_mp = 0};
inline constexpr LevelUpHpMp kAngelicBusterGain = {.max_hp = 32, .max_mp = 0};
inline constexpr LevelUpHpMp kDemonAvengerGain = {.max_hp = 30, .max_mp = 0};
// get_IncValArray 0xD0147E Zero row 0x1B0AC60: 64-68 HP, no MP
inline constexpr LevelUpHpMp kZeroGain = {.max_hp = 68, .max_mp = 0};
inline constexpr LevelUpHpMp kJettGain = {.max_hp = 48, .max_mp = 18};
inline constexpr LevelUpHpMp kCannonGain = {.max_hp = 41, .max_mp = 22};
inline constexpr LevelUpHpMp kHayatoGain = {.max_hp = 48, .max_mp = 4};
inline constexpr LevelUpHpMp kKannaGain = {.max_hp = 44, .max_mp = 0};

// Where AP goes for a beginner job CUIStat::AutoApUp 0x12CB6D0 skips
struct BeginnerMainStats {
  bool str = false;
  bool dex = false;
  bool int_ = false;
  bool luk = false;
};

inline constexpr BeginnerMainStats kStrMainStat = {.str = true};
inline constexpr BeginnerMainStats kDexMainStat = {.dex = true};
inline constexpr BeginnerMainStats kIntMainStat = {.int_ = true};
inline constexpr BeginnerMainStats kLukMainStat = {.luk = true};

// Xenon gear asks for STR, DEX and LUK together
inline constexpr BeginnerMainStats kXenonMainStats = {
    .str = true, .dex = true, .luk = true};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_CHARACTER_LEVEL_CONSTANTS_H_
