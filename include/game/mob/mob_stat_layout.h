#ifndef LONEMS_GAME_MOB_MOB_STAT_LAYOUT_H_
#define LONEMS_GAME_MOB_MOB_STAT_LAYOUT_H_

#include <array>
#include <cstddef>
#include <cstdint>

#include "game/mob/mob_stat_flag.h"

namespace lonems::game::mob::layout {

enum class Width : uint8_t { kU8, kU16, kU32 };

enum class TrailerKind : uint8_t {
  // The stat's extras, one read each
  kExtras,
  // u32 counter prob, u32 aggro rank, once for either counter bit
  kCounter,
  // A u8 set when any extra is nonzero, then the extras only when set
  kFlaggedExtras,
  // u8 count, then count x MobStat::BURNED_INFO::Decode 0xD074E0
  kBurned,
  kString,
};

// The longest extras list of one stat
inline constexpr size_t kMaxMobStatExtras = 7;

struct TrailerStep {
  MobStatFlag stat;
  // A second bit that also triggers the step, the stat itself when none
  MobStatFlag also;
  TrailerKind kind;
  uint8_t count;
  std::array<Width, kMaxMobStatExtras> widths;
};

// MobStat::DecodeTemporary 0xD29020 reads only trailers from this bit on
inline constexpr MobStatFlag kFirstTrailerOnly = MobStatFlag::kBurned;

// MobStat::DecodeTemporary 0xD29020 reads these after the standard blocks
inline constexpr auto kTrailerSteps = std::to_array<TrailerStep>({
    {.stat = MobStatFlag::kPDR,
     .also = MobStatFlag::kPDR,
     .kind = TrailerKind::kExtras,
     .count = 1,
     .widths = {Width::kU32}},
    {.stat = MobStatFlag::kMDR,
     .also = MobStatFlag::kMDR,
     .kind = TrailerKind::kExtras,
     .count = 1,
     .widths = {Width::kU32}},
    {.stat = MobStatFlag::kPCounter,
     .also = MobStatFlag::kPCounter,
     .kind = TrailerKind::kExtras,
     .count = 1,
     .widths = {Width::kU32}},
    {.stat = MobStatFlag::kMCounter,
     .also = MobStatFlag::kMCounter,
     .kind = TrailerKind::kExtras,
     .count = 1,
     .widths = {Width::kU32}},
    {.stat = MobStatFlag::kPCounter,
     .also = MobStatFlag::kMCounter,
     .kind = TrailerKind::kCounter,
     .count = 2,
     .widths = {Width::kU32, Width::kU32}},
    {.stat = MobStatFlag::kFatality,
     .also = MobStatFlag::kFatality,
     .kind = TrailerKind::kExtras,
     .count = 4,
     .widths = {Width::kU32, Width::kU32, Width::kU32, Width::kU32}},
    {.stat = MobStatFlag::kExplosion,
     .also = MobStatFlag::kExplosion,
     .kind = TrailerKind::kExtras,
     .count = 1,
     .widths = {Width::kU32}},
    {.stat = MobStatFlag::kAddBuffStat,
     .also = MobStatFlag::kAddBuffStat,
     .kind = TrailerKind::kFlaggedExtras,
     .count = 4,
     .widths = {Width::kU32, Width::kU32, Width::kU32, Width::kU32}},
    {.stat = MobStatFlag::kDeadlyCharge,
     .also = MobStatFlag::kDeadlyCharge,
     .kind = TrailerKind::kExtras,
     .count = 2,
     .widths = {Width::kU32, Width::kU32}},
    {.stat = MobStatFlag::kIncizing,
     .also = MobStatFlag::kIncizing,
     .kind = TrailerKind::kExtras,
     .count = 3,
     .widths = {Width::kU32, Width::kU32, Width::kU32}},
    {.stat = MobStatFlag::kSpeed,
     .also = MobStatFlag::kSpeed,
     .kind = TrailerKind::kExtras,
     .count = 1,
     .widths = {Width::kU8}},
    {.stat = MobStatFlag::kBMageDebuff,
     .also = MobStatFlag::kBMageDebuff,
     .kind = TrailerKind::kExtras,
     .count = 1,
     .widths = {Width::kU32}},
    {.stat = MobStatFlag::kDarkLightning,
     .also = MobStatFlag::kDarkLightning,
     .kind = TrailerKind::kExtras,
     .count = 1,
     .widths = {Width::kU32}},
    {.stat = MobStatFlag::kBurned,
     .also = MobStatFlag::kBurned,
     .kind = TrailerKind::kBurned,
     .count = 0,
     .widths = {}},
    {.stat = MobStatFlag::kBalogDisable,
     .also = MobStatFlag::kBalogDisable,
     .kind = TrailerKind::kExtras,
     .count = 2,
     .widths = {Width::kU8, Width::kU8}},
    {.stat = MobStatFlag::kExchangeAttack,
     .also = MobStatFlag::kExchangeAttack,
     .kind = TrailerKind::kExtras,
     .count = 1,
     .widths = {Width::kU8}},
    {.stat = MobStatFlag::kAddDamParty,
     .also = MobStatFlag::kAddDamParty,
     .kind = TrailerKind::kExtras,
     .count = 3,
     .widths = {Width::kU32, Width::kU32, Width::kU32}},
    {.stat = MobStatFlag::kLinkTeam,
     .also = MobStatFlag::kLinkTeam,
     .kind = TrailerKind::kString,
     .count = 0,
     .widths = {}},
    {.stat = MobStatFlag::kSoulExplosion,
     .also = MobStatFlag::kSoulExplosion,
     .kind = TrailerKind::kExtras,
     .count = 3,
     .widths = {Width::kU32, Width::kU32, Width::kU32}},
    {.stat = MobStatFlag::kSeperateSoulP,
     .also = MobStatFlag::kSeperateSoulP,
     .kind = TrailerKind::kExtras,
     .count = 5,
     .widths = {Width::kU32, Width::kU32, Width::kU16, Width::kU32,
                Width::kU32}},
    {.stat = MobStatFlag::kSeperateSoulC,
     .also = MobStatFlag::kSeperateSoulC,
     .kind = TrailerKind::kExtras,
     .count = 4,
     .widths = {Width::kU32, Width::kU32, Width::kU16, Width::kU32}},
    {.stat = MobStatFlag::kEmber,
     .also = MobStatFlag::kEmber,
     .kind = TrailerKind::kExtras,
     .count = 5,
     .widths = {Width::kU32, Width::kU32, Width::kU32, Width::kU32,
                Width::kU32}},
    {.stat = MobStatFlag::kTrueSight,
     .also = MobStatFlag::kTrueSight,
     .kind = TrailerKind::kExtras,
     .count = 7,
     .widths = {Width::kU32, Width::kU32, Width::kU32, Width::kU32, Width::kU32,
                Width::kU32, Width::kU32}},
    {.stat = MobStatFlag::kLaser,
     .also = MobStatFlag::kLaser,
     .kind = TrailerKind::kExtras,
     .count = 5,
     .widths = {Width::kU32, Width::kU32, Width::kU32, Width::kU32,
                Width::kU32}},
});

// Stats whose trailer the server does not write
inline constexpr std::array<MobStatFlag, 2> kUnsupported = {
    MobStatFlag::kBurned, MobStatFlag::kLinkTeam};

}  // namespace lonems::game::mob::layout

#endif  // LONEMS_GAME_MOB_MOB_STAT_LAYOUT_H_
