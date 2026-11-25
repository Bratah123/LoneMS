#ifndef LONEMS_GAME_MOB_MOB_STAT_FLAG_H_
#define LONEMS_GAME_MOB_MOB_STAT_FLAG_H_

#include <cstddef>
#include <cstdint>

#include "game/stat/flag.h"

namespace lonems::game::mob {

// MobStat::DecodeTemporary 0xD29020 and CMob::ProcessStatReset 0xAEDCD0
enum class MobStatFlag : uint8_t {
  kPAD = 0,
  kPDR = 1,
  kMAD = 2,
  kMDR = 3,
  kACC = 4,
  kEVA = 5,
  kSpeed = 6,
  kStun = 7,
  kFreeze = 8,
  kPoison = 9,
  kSeal = 10,
  kDarkness = 11,
  kPowerUp = 12,
  kMagicUp = 13,
  kPGuardUp = 14,
  kMGuardUp = 15,
  kPImmune = 16,
  kMImmune = 17,
  kWeb = 18,
  kHardSkin = 19,
  kAmbush = 20,
  kVenom = 21,
  kBlind = 22,
  kSealSkill = 23,
  kDazzle = 24,
  kPCounter = 25,
  kMCounter = 26,
  kRiseByToss = 27,
  kBodyPressure = 28,
  kWeakness = 29,
  kShowdown = 30,
  kMagicCrash = 31,
  kDamagedElemAttr = 32,
  kDark = 33,
  kMystery = 34,
  kAddDamParty = 35,
  kHitCriDamR = 36,
  kFatality = 37,
  kLifting = 38,
  kDeadlyCharge = 39,
  kSmite = 40,
  kAddDamSkill = 41,
  kIncizing = 42,
  kDodgeBodyAttack = 43,
  kDebuffHealing = 44,
  kAddDamSkill2 = 45,
  kBodyAttack = 46,
  kTempMoveAbility = 47,
  kFixDamRBuff = 48,
  kElementDarkness = 49,
  kAreaInstallByHit = 50,
  kBMageDebuff = 51,
  kJaguarProvoke = 52,
  kJaguarBleeding = 53,
  kDarkLightning = 54,
  kUnknown55 = 55,
  kUnknown56 = 56,
  kTimeBomb = 57,
  kTreasure = 58,
  kAddEffect = 59,
  kInvincible = 60,
  kExplosion = 61,
  kBurned = 62,
  kBalogDisable = 63,
  kExchangeAttack = 64,
  kAddBuffStat = 65,
  kLinkTeam = 66,
  kSoulExplosion = 67,
  kSeperateSoulP = 68,
  kSeperateSoulC = 69,
  kEmber = 70,
  kTrueSight = 71,
  kLaser = 72,
  kStatResetSkill = 73,
};

inline constexpr size_t kMobStatFlagCount = 74;

// MobStat::DecodeTemporary 0xD29020 takes a CFlag<96>
inline constexpr size_t kMobStatFlagBits = 96;

using MobStatFlags = stat::Flag<MobStatFlag, kMobStatFlagBits>;

static_assert(kMobStatFlagCount <= kMobStatFlagBits);

}  // namespace lonems::game::mob

#endif  // LONEMS_GAME_MOB_MOB_STAT_FLAG_H_
