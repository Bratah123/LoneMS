#ifndef LONEMS_NET_PACKETS_FIELD_VOYAGE_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_VOYAGE_PACKET_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::field {

// CVoyageField_OnVoyagePacket 0x84C570 and the type 57 dispatcher 0x84E9C0
enum class VoyagePacketType : uint8_t {
  kInit = 4,
  kComplete = 5,
  kKills = 6,
  kWaveStart = 7,
  kWaveEnd = 8,
  kClockStart = 9,
  kRanking = 11,
};

// 0x84B860 -> 0x84C9B0 state 1 or 2: the sea scroll 0x84B590 slows or halts
enum class VoyageWaveKind : uint8_t {
  kSlowed = 0,
  kHalted = 1,
};

struct VoyageWaveClock {
  uint32_t elapsed_ms = 0;
  uint32_t limit_ms = 0;
  VoyageWaveKind kind = VoyageWaveKind::kSlowed;
};

// The solo result window shows basic - offset and bonus - offset
struct VoyageResultOperands {
  uint32_t offset = 0;
  uint32_t basic = 0;
  uint32_t bonus = 0;
};

// The fresh = 0 tail of LP 1017 type 4: a re-entered running voyage
struct VoyageProgress {
  uint32_t elapsed_ms = 0;
  uint32_t shortened_ms = 0;
  uint32_t kills = 0;
  bool clock_running = false;
  std::optional<VoyageWaveClock> wave;
};

struct SoloVoyageInit {
  // CVoyageField +6456, the GetVoyageSkillDamage percentage
  uint32_t power_up = 0;
  // CVoyageField +6460, Fire Cannon's extra targets
  uint32_t target_up = 0;
  // CVoyageField +6464 has no reader in field type 56
  uint32_t unknown_value6464 = 0;
  uint32_t destination = 0;
  std::optional<VoyageProgress> progress;
  std::optional<VoyageResultOperands> result;
};

struct MerchantUnionInit {
  uint32_t destination = 0;
  uint32_t cargo = 0;
  std::optional<VoyageProgress> progress;
  bool completed = false;
};

struct SoloVoyageComplete {
  std::optional<uint32_t> time_ms;
  uint32_t shortened_ms = 0;
  uint32_t kills = 0;
  VoyageResultOperands result;
  uint8_t destination = 0;
  uint32_t voyage_count = 0;
};

struct MerchantUnionRankRow {
  // Stored by CMerchantUnionField_OnRanking, never read by CUICommerceRank_Draw
  uint32_t unknown_value0 = 0;
  std::string_view name;
};

// CVoyageField_OnInitVoyageData 0x84BB70
[[nodiscard]] OutPacket SoloVoyageInitPacket(const SoloVoyageInit& init);
// 0x84DEE0
[[nodiscard]] OutPacket MerchantUnionInitPacket(const MerchantUnionInit& init);
// 0x84BF30
[[nodiscard]] OutPacket SoloVoyageCompletePacket(
    const SoloVoyageComplete& complete);
// 0x84CA60 reads nothing
[[nodiscard]] OutPacket MerchantUnionCompletePacket();
[[nodiscard]] OutPacket VoyageKills(uint32_t kills);
[[nodiscard]] OutPacket VoyageWaveStart(uint32_t duration_ms,
                                        VoyageWaveKind kind);
// The total time every cleared wave saved so far
[[nodiscard]] OutPacket SoloVoyageWaveEnd(uint32_t shortened_ms);
// A cargo_preserved of false takes one cargo off the HUD
[[nodiscard]] OutPacket MerchantUnionWaveEnd(uint32_t shortened_ms,
                                             bool cargo_preserved);
[[nodiscard]] OutPacket VoyageClockStart();
[[nodiscard]] OutPacket MerchantUnionRanking(
    std::span<const MerchantUnionRankRow> rows);

}  // namespace lonems::net::packets::field

#endif  // LONEMS_NET_PACKETS_FIELD_VOYAGE_PACKET_H_
