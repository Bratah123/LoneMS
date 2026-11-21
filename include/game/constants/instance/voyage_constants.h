#ifndef LONEMS_GAME_CONSTANTS_INSTANCE_VOYAGE_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_INSTANCE_VOYAGE_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/constants/instance/commerce_constants.h"

namespace lonems::game::constants {

// A mob falls from here to the first foothold below, whose layer draws it
struct VoyageSpawnPoint {
  int32_t x = 0;
  int32_t y = 0;
};

// Mobs spawn on the deck at x in [left, right], falling from y = top
struct VoyageSpawnArea {
  int32_t left = 0;
  int32_t right = 0;
  int32_t top = 0;
};

enum class VoyageSpawnSpot : uint8_t {
  // A random spot of the deck spawn area
  kDeck,
  kBow,
  kBehindHull,
};

struct VoyageMobSpawn {
  int32_t mob_id = 0;
  int32_t count = 0;
  // Replaces the max HP when nonzero. The reef runners have 1 HP in Mob.wz
  int64_t hp = 0;
  VoyageSpawnSpot spot = VoyageSpawnSpot::kDeck;
};

inline constexpr size_t kMaxVoyageWaveSpawns = 2;

struct VoyageWaveManifest {
  int32_t seconds = 0;
  bool halt = false;
  bool stream = false;
  int32_t repeat = 1;
  // The spawns in use come first, then rows with count 0
  std::array<VoyageMobSpawn, kMaxVoyageWaveSpawns> mobs{};
};

struct VoyageRouteManifest {
  uint8_t destination = 0;
  int32_t freight = 0;
  std::span<const VoyageWaveManifest> waves;
};

inline constexpr std::chrono::seconds kVoyageStreamInterval{5};
inline constexpr size_t kVoyageMaxLiveMobs = 64;

inline constexpr VoyageSpawnArea kVoyageDeckSpawnArea{
    .left = -350, .right = 480, .top = 100};
// The ledge at x 546..894 past the ship's bow
inline constexpr VoyageSpawnPoint kVoyageBowSpawnPoint{.x = 580, .y = 236};
// The ledge at x 186..444 under the deck, behind the hull
inline constexpr VoyageSpawnPoint kVoyageBehindHullSpawnPoint{.x = 211,
                                                              .y = 245};

[[nodiscard]] constexpr std::optional<VoyageSpawnPoint> VoyageSpawnSpotPoint(
    const VoyageSpawnSpot spot) {
  switch (spot) {
    case VoyageSpawnSpot::kBow:
      return kVoyageBowSpawnPoint;
    case VoyageSpawnSpot::kBehindHull:
      return kVoyageBehindHullSpawnPoint;
    case VoyageSpawnSpot::kDeck:
      break;
  }
  return std::nullopt;
}

inline constexpr int32_t kCaptainBloodPirateMob = 9390823;
inline constexpr int32_t kSirenMob = 9390824;
inline constexpr int32_t kOceanReefRunnerMob = 9390825;
inline constexpr int32_t kCoralReefRunnerMob = 9390826;
inline constexpr int32_t kCoralCrabMob = 9390862;
// String.wz names two mobs each of these. 2 has the higher max HP
inline constexpr int32_t kGrossoPolpo1Mob = 9390857;
inline constexpr int32_t kGrossoPolpo2Mob = 9390827;
inline constexpr int32_t kLivyatan1Mob = 9390859;
inline constexpr int32_t kLivyatan2Mob = 9390804;
inline constexpr int32_t kBraveCaptainBloodWarriorMob = 9390870;
inline constexpr int32_t kSwiftSirenMob = 9390869;
inline constexpr int32_t kFerociousGrossoPolpoMob = 9390867;
inline constexpr int32_t kBrawnyLivyatanMob = 9390868;

inline constexpr std::array<VoyageWaveManifest, 3> kDolceVoyageWaves{{
    {.seconds = 50,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 20}}}},
    {.seconds = 65, .mobs = {{{.mob_id = kSirenMob, .count = 15}}}},
    {.seconds = 45,
     .halt = true,
     .mobs = {{{.mob_id = kOceanReefRunnerMob,
                .count = 1,
                .hp = 7000000,
                .spot = VoyageSpawnSpot::kBow}}}},
}};

inline constexpr std::array<VoyageWaveManifest, 5> kLunaVoyageWaves{{
    {.seconds = 50,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 20}}}},
    {.seconds = 65, .mobs = {{{.mob_id = kSirenMob, .count = 15}}}},
    {.seconds = 40,
     .stream = true,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 1},
               {.mob_id = kSirenMob, .count = 1}}}},
    {.seconds = 50,
     .halt = true,
     .mobs = {{{.mob_id = kOceanReefRunnerMob,
                .count = 1,
                .hp = 7000000,
                .spot = VoyageSpawnSpot::kBow}}}},
    {.seconds = 80,
     .halt = true,
     .mobs = {{{.mob_id = kCoralReefRunnerMob,
                .count = 1,
                .hp = 7000000,
                .spot = VoyageSpawnSpot::kBow}}}},
}};

inline constexpr std::array<VoyageWaveManifest, 7> kRosaVoyageWaves{{
    {.seconds = 50,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 20}}}},
    {.seconds = 60, .mobs = {{{.mob_id = kSirenMob, .count = 15}}}},
    {.seconds = 50,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 10},
               {.mob_id = kSirenMob, .count = 10}}}},
    {.seconds = 40,
     .stream = true,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 1},
               {.mob_id = kSirenMob, .count = 1}}}},
    {.seconds = 50,
     .halt = true,
     .mobs = {{{.mob_id = kOceanReefRunnerMob,
                .count = 1,
                .hp = 7000000,
                .spot = VoyageSpawnSpot::kBow}}}},
    {.seconds = 80,
     .halt = true,
     .mobs = {{{.mob_id = kCoralReefRunnerMob,
                .count = 1,
                .hp = 7000000,
                .spot = VoyageSpawnSpot::kBow}}}},
    {.seconds = 60,
     .halt = true,
     .mobs = {{{.mob_id = kGrossoPolpo1Mob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
}};

inline constexpr std::array<VoyageWaveManifest, 13> kHerbTownVoyageWaves{{
    {.seconds = 50,
     .repeat = 2,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 20}}}},
    {.seconds = 70,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 25}}}},
    {.seconds = 60, .mobs = {{{.mob_id = kSirenMob, .count = 10}}}},
    {.seconds = 60,
     .repeat = 2,
     .mobs = {{{.mob_id = kSirenMob, .count = 15}}}},
    {.seconds = 50,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 10},
               {.mob_id = kSirenMob, .count = 10}}}},
    {.seconds = 30,
     .stream = true,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 1},
               {.mob_id = kSirenMob, .count = 1}}}},
    {.seconds = 35,
     .stream = true,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 1},
               {.mob_id = kSirenMob, .count = 1}}}},
    {.seconds = 40,
     .stream = true,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 1},
               {.mob_id = kSirenMob, .count = 1}}}},
    {.seconds = 50,
     .halt = true,
     .repeat = 2,
     .mobs = {{{.mob_id = kOceanReefRunnerMob,
                .count = 1,
                .hp = 7000000,
                .spot = VoyageSpawnSpot::kBow}}}},
    {.seconds = 70,
     .halt = true,
     .mobs = {{{.mob_id = kOceanReefRunnerMob,
                .count = 1,
                .hp = 7500000,
                .spot = VoyageSpawnSpot::kBow}}}},
    {.seconds = 80,
     .halt = true,
     .mobs = {{{.mob_id = kCoralReefRunnerMob,
                .count = 1,
                .hp = 7000000,
                .spot = VoyageSpawnSpot::kBow}}}},
    {.seconds = 60,
     .halt = true,
     .mobs = {{{.mob_id = kGrossoPolpo1Mob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
    {.seconds = 150,
     .halt = true,
     .mobs = {{{.mob_id = kLivyatan1Mob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
}};

inline constexpr std::array<VoyageWaveManifest, 13> kRienHarborVoyageWaves{{
    {.seconds = 50,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 20}}}},
    {.seconds = 70,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 25}}}},
    {.seconds = 60, .mobs = {{{.mob_id = kSirenMob, .count = 10}}}},
    {.seconds = 60,
     .repeat = 3,
     .mobs = {{{.mob_id = kSirenMob, .count = 15}}}},
    {.seconds = 80, .mobs = {{{.mob_id = kSirenMob, .count = 20}}}},
    {.seconds = 50,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 10},
               {.mob_id = kSirenMob, .count = 10}}}},
    {.seconds = 60,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 15},
               {.mob_id = kSirenMob, .count = 5}}}},
    {.seconds = 30,
     .stream = true,
     .repeat = 2,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 1},
               {.mob_id = kSirenMob, .count = 1}}}},
    {.seconds = 50,
     .halt = true,
     .mobs = {{{.mob_id = kOceanReefRunnerMob,
                .count = 1,
                .hp = 7000000,
                .spot = VoyageSpawnSpot::kBow}}}},
    {.seconds = 90,
     .halt = true,
     .mobs = {{{.mob_id = kCoralReefRunnerMob,
                .count = 1,
                .hp = 8000000,
                .spot = VoyageSpawnSpot::kBow},
               {.mob_id = kCoralCrabMob, .count = 20}}}},
    {.seconds = 60,
     .halt = true,
     .mobs = {{{.mob_id = kGrossoPolpo1Mob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
    {.seconds = 150,
     .halt = true,
     .mobs = {{{.mob_id = kLivyatan1Mob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
    {.seconds = 180,
     .halt = true,
     .mobs = {{{.mob_id = kGrossoPolpo2Mob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
}};

inline constexpr std::array<VoyageWaveManifest, 12> kLithHarborVoyageWaves{{
    {.seconds = 50,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 20}}}},
    {.seconds = 70,
     .repeat = 2,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 25}}}},
    {.seconds = 60, .mobs = {{{.mob_id = kSirenMob, .count = 10}}}},
    {.seconds = 60,
     .repeat = 2,
     .mobs = {{{.mob_id = kSirenMob, .count = 15}}}},
    {.seconds = 80,
     .repeat = 3,
     .mobs = {{{.mob_id = kSirenMob, .count = 20}}}},
    {.seconds = 70, .mobs = {{{.mob_id = kSirenMob, .count = 25}}}},
    {.seconds = 30,
     .stream = true,
     .repeat = 2,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 1},
               {.mob_id = kSirenMob, .count = 1}}}},
    {.seconds = 70,
     .halt = true,
     .repeat = 2,
     .mobs = {{{.mob_id = kOceanReefRunnerMob,
                .count = 1,
                .hp = 7500000,
                .spot = VoyageSpawnSpot::kBow}}}},
    {.seconds = 90,
     .halt = true,
     .mobs = {{{.mob_id = kCoralReefRunnerMob,
                .count = 1,
                .hp = 8000000,
                .spot = VoyageSpawnSpot::kBow},
               {.mob_id = kCoralCrabMob, .count = 20}}}},
    {.seconds = 150,
     .halt = true,
     .mobs = {{{.mob_id = kLivyatan1Mob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
    {.seconds = 180,
     .halt = true,
     .repeat = 2,
     .mobs = {{{.mob_id = kGrossoPolpo2Mob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
    {.seconds = 300,
     .halt = true,
     .mobs = {{{.mob_id = kLivyatan2Mob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
}};

inline constexpr std::array<VoyageWaveManifest, 7> kGoldwayVoyageWaves{{
    {.seconds = 56,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 20}}}},
    {.seconds = 56, .mobs = {{{.mob_id = kSirenMob, .count = 20}}}},
    {.seconds = 56,
     .mobs = {{{.mob_id = kBraveCaptainBloodWarriorMob, .count = 20}}}},
    {.seconds = 56, .mobs = {{{.mob_id = kSwiftSirenMob, .count = 20}}}},
    {.seconds = 56,
     .mobs = {{{.mob_id = kCaptainBloodPirateMob, .count = 10},
               {.mob_id = kSirenMob, .count = 10}}}},
    {.seconds = 56,
     .halt = true,
     .mobs = {{{.mob_id = kOceanReefRunnerMob,
                .count = 1,
                .hp = 7000000,
                .spot = VoyageSpawnSpot::kBow}}}},
    {.seconds = 56,
     .halt = true,
     .mobs = {{{.mob_id = kFerociousGrossoPolpoMob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
}};

inline constexpr std::array<VoyageWaveManifest, 4> kHunterswayVoyageWaves{{
    {.seconds = 101, .mobs = {{{.mob_id = kSwiftSirenMob, .count = 30}}}},
    {.seconds = 101,
     .mobs = {{{.mob_id = kBraveCaptainBloodWarriorMob, .count = 30}}}},
    {.seconds = 101,
     .mobs = {{{.mob_id = kSwiftSirenMob, .count = 15},
               {.mob_id = kBraveCaptainBloodWarriorMob, .count = 15}}}},
    {.seconds = 101,
     .halt = true,
     .mobs = {{{.mob_id = kFerociousGrossoPolpoMob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
}};

inline constexpr std::array<VoyageWaveManifest, 3> kSilkwayVoyageWaves{{
    {.seconds = 136,
     .halt = true,
     .mobs = {{{.mob_id = kFerociousGrossoPolpoMob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
    {.seconds = 136,
     .halt = true,
     .mobs = {{{.mob_id = kBrawnyLivyatanMob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
    {.seconds = 136,
     .halt = true,
     .mobs = {{{.mob_id = kFerociousGrossoPolpoMob,
                .count = 1,
                .spot = VoyageSpawnSpot::kBehindHull}}}},
}};

// The solo manifests follow a period player's measured schedule
inline constexpr std::array<VoyageRouteManifest, 6> kSoloVoyageManifests{{
    {.destination = 0, .waves = kDolceVoyageWaves},
    {.destination = 1, .waves = kLunaVoyageWaves},
    {.destination = 2, .waves = kRosaVoyageWaves},
    {.destination = 3, .waves = kHerbTownVoyageWaves},
    {.destination = 4, .waves = kRienHarborVoyageWaves},
    {.destination = 5, .waves = kLithHarborVoyageWaves},
}};

// Freight from the GMS v146 notes, 420 s split into equal stage limits
inline constexpr std::array<VoyageRouteManifest, 3>
    kMerchantUnionVoyageManifests{{
        {.destination = kGoldwayDestination,
         .freight = 7,
         .waves = kGoldwayVoyageWaves},
        {.destination = kHunterswayDestination,
         .freight = 4,
         .waves = kHunterswayVoyageWaves},
        {.destination = kSilkwayDestination,
         .freight = 3,
         .waves = kSilkwayVoyageWaves},
    }};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_INSTANCE_VOYAGE_CONSTANTS_H_
