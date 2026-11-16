#ifndef LONEMS_GAME_CONSTANTS_JOB_XENON_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_JOB_XENON_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstdint>

namespace lonems::game::constants {

// Logo 931060089, the first tutorial field (xn_tuto_logo)
inline constexpr int32_t kXenonStartFieldId = 931060089;
// The controller a new Xenon wears, the only one a 3002 can equip
inline constexpr int32_t kXenonCreationController = 1353000;
// Beam Dance, Multilateral I, Mimic Protocol and Liberty Boosters
inline constexpr auto kXenonCreationSkills = std::to_array<int32_t>({
    30021238,
    30020234,
    30020240,
    30021237,
});

// CUISurplus::getMaxGauge 0x1326BE0 frame counts by get_job_level
inline constexpr int32_t kSurplusSupplyMaxFirstJob = 5;
inline constexpr int32_t kSurplusSupplyMaxSecondJob = 10;
inline constexpr int32_t kSurplusSupplyMaxThirdJob = 15;
inline constexpr int32_t kSurplusSupplyMaxFourthJob = 20;
// The hit and evade charge roll runs at most twice a second
inline constexpr std::chrono::milliseconds kSurplusSupplyHitChargeInterval{500};

// The slack on Pinpoint Salvo's rect, for the mobs moving since the cast
inline constexpr int32_t kPinpointTargetSlack = 100;
// The rocket and missile launch angles, in degrees, the client keeps 0..360
inline constexpr int32_t kXenonRocketAngleMin = 20;
inline constexpr int32_t kXenonRocketAngleMax = 179;
inline constexpr int32_t kAegisAngleMin = 0;
inline constexpr int32_t kAegisAngleMax = 179;
// How long an Aegis missile waits hidden before it flies
inline constexpr std::chrono::milliseconds kAegisStartDelay{500};

// Triangulation airframes a mark gets by rolls, the next hit readies it
inline constexpr int32_t kTriangulationRolledAirframes = 3;
// CMob::IsSetExposion 0xAA7EB0 calls a 36110005 mark ready at n > 3
inline constexpr int32_t kTriangulationReadyAirframes = 4;

// Temporal Pod cuts every running cooltime by this much each second
inline constexpr std::chrono::milliseconds kTemporalPodCooltimeReduction{1000};
// The pod itself and the 3612 hypers, which a Temporal Pod never speeds up
inline constexpr auto kTemporalPodExcludedSkills = std::to_array<int32_t>({
    36121052,
    36121053,
    36121054,
    36121007,
});

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_JOB_XENON_CONSTANTS_H_
