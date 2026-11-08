#ifndef LONEMS_NET_PACKETS_MIRROR_DUNGEON_MIRROR_DUNGEON_PACKET_H_
#define LONEMS_NET_PACKETS_MIRROR_DUNGEON_MIRROR_DUNGEON_PACKET_H_

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::mirror_dungeon {

// One entry of the dungeon list, MirrorDungeonDisplay::Decode 0x881DB0
struct MirrorDungeonDisplay {
  std::string_view key;
  // CUIMirrorDungeon ctor 0x10E9890 -> ctrl+4620, _SelectDungeon sends none
  bool locked = false;
  // The unlocked entry's tooltip, before its quest list
  std::string text;

  void Encode(OutPacket& packet) const;
};

// CUserLocal::OnMirrorDungeonEnterFail 0x14B3D90 codes
enum class MirrorDungeonEnterFailCode : uint8_t {
  // Any value it has no text for: StringPool 11460
  kUnknown = 0,
  kNotPartyLeader = 1,
  kMemberElsewhere = 2,
  kNotBegun = 3,
  kDailyLimit = 4,
  kNoItem = 6,
  kFull = 7,
};

// CUserLocal::OnMirrorDungeonRecord 0x14B40E0
struct MirrorDungeonRecordData {
  int32_t clear_seconds = 0;
  int32_t best_seconds = 0;
  int64_t exp = 0;
  int32_t wp = 0;
  // StringPool 11462 shows when the user's level is above it
  int32_t level_max = 0;
};

// LP 425, CField::OnSetMirrorDungeonInfo 0x7A8CD0, opens CUIMirrorDungeonOpen
[[nodiscard]] OutPacket SetMirrorDungeonInfo(
    std::span<const MirrorDungeonDisplay> displays);
// LP 678 for the codes with no name
[[nodiscard]] OutPacket MirrorDungeonEnterFail(MirrorDungeonEnterFailCode code);
// LP 678 kNotBegun / kDailyLimit, naming the character
[[nodiscard]] OutPacket MirrorDungeonEnterFail(MirrorDungeonEnterFailCode code,
                                               std::string_view name);
// LP 678 kNoItem, naming the character and the item
[[nodiscard]] OutPacket MirrorDungeonEnterFailNoItem(std::string_view name,
                                                     std::string_view item);
// LP 679, OnMirrorDungeonUnitCleared 0x148C1C0. silent skips the effect
[[nodiscard]] OutPacket MirrorDungeonUnitCleared(
    bool reset, bool silent, std::span<const uint32_t> unit_indexes);
// LP 680, CWvsContext::RegisterMirrorDungeonBoss 0x168BFE0: the boss tooltip
[[nodiscard]] OutPacket MirrorDungeonDetail(std::span<const int32_t> bosses);
// LP 681: the clear effect, then StringPool 11461 and 11462
[[nodiscard]] OutPacket MirrorDungeonRecord(
    const MirrorDungeonRecordData& record);

}  // namespace lonems::net::packets::mirror_dungeon

#endif  // LONEMS_NET_PACKETS_MIRROR_DUNGEON_MIRROR_DUNGEON_PACKET_H_
