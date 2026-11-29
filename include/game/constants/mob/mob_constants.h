#ifndef LONEMS_GAME_CONSTANTS_MOB_MOB_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_MOB_MOB_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace lonems::game::constants {

inline constexpr int32_t kMinMobTeleportStep = 300;

inline constexpr int8_t kMobBodyAttackIndex = -1;

inline constexpr int32_t kBanTypeOnHit = 2;
inline constexpr std::chrono::milliseconds kMobBanOnHitCooldown{2000};

inline constexpr std::array kBanbanBossMobTemplates = {8910000, 8910100,
                                                       9990033};

inline constexpr std::array<uint16_t, 2> kMobTimeZoneStartDelays = {6, 8};

inline constexpr size_t kMaxAttackCallSkills = 4;
inline constexpr size_t kMaxQueuedCallSkills = 64;

inline constexpr std::chrono::milliseconds kMobChainStaleMs{10000};
inline constexpr std::chrono::milliseconds kMobChainStepHitSlack{1000};

inline constexpr size_t kMaxMobTransTargets = 4;
inline constexpr size_t kMaxMobTransSkills = 4;
inline constexpr size_t kMaxMobPassiveSkills = 4;

inline constexpr std::chrono::milliseconds kStalkingPinMs{600000};
inline constexpr std::chrono::milliseconds kStalkingPinRenewBefore{300000};
inline constexpr size_t kMaxStalkingChases = 8;
inline constexpr std::string_view kStalkingPursuitNoticeFormat =
    "{} is pursuing [{}].";

inline constexpr int32_t kFireWalkPassiveSkill = 202;
inline constexpr int32_t kFireWalkSlackPx = 60;
inline constexpr size_t kMaxFireWalkAreas = 24;
inline constexpr int32_t kPhysicsWalkSpeedPx = 125;
inline constexpr int32_t kMobSpeedBasePercent = 100;
inline constexpr std::chrono::milliseconds kMobMovePathLongestFlush{1000};

inline constexpr uint32_t kCastingBarStyle = 1;
inline constexpr uint8_t kCastingBarGaugeType = 0;
inline constexpr std::chrono::milliseconds kCastingBarClientGrace{1050};
inline constexpr std::chrono::milliseconds kMinCastingBarReplayCasting{1};

inline constexpr size_t kMaxReviveChainDepth = 8;
inline constexpr std::chrono::milliseconds kMobLaserStepPeriod{120};
inline constexpr std::chrono::milliseconds kMobLaserHitInterval{500};
inline constexpr std::chrono::milliseconds kMobLaserHitIntervalSlack{100};
inline constexpr int32_t kMobLaserReachSlack = 300;
inline constexpr int32_t kMobLaserEmptyRectLength = 330;
inline constexpr int32_t kMobLaserFullTurnDegrees = 360;
inline constexpr int32_t kMobLaserIncreasingParity = 0;
inline constexpr int32_t kMobLaserDecreasingParity = 1;
inline constexpr int32_t kUnknownLaserStat988 = 0;

inline constexpr int32_t kHidingMobClientMaxHp = 2'000'000'000;

}  // namespace lonems::game::constants

#endif
