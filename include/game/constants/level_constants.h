#ifndef LONEMS_GAME_CONSTANTS_LEVEL_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_LEVEL_CONSTANTS_H_

#include <cstdint>

namespace lonems::game::constants {

// AP every level up gives
inline constexpr int16_t kLevelUpAp = 5;
// SP a level up adds to the current job level
inline constexpr int32_t kLevelUpSp = 3;
// Max HP or MP one AP adds
inline constexpr int32_t kApMaxHpMpGain = 20;
// Mesos a character can hold
inline constexpr int64_t kMaxMoney = 9'999'999'999;
// GW_CharacterStat keeps str, dex, int and luk in a short
inline constexpr int16_t kMaxBasicStat = 32'767;
// GMS caps max HP and max MP at 500,000
inline constexpr int32_t kMaxHpMp = 500'000;
// GMS fame stays within -30,000 and 30,000
inline constexpr int32_t kMinPop = -30'000;
inline constexpr int32_t kMaxPop = 30'000;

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

#endif  // LONEMS_GAME_CONSTANTS_LEVEL_CONSTANTS_H_
