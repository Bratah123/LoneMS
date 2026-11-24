#ifndef LONEMS_NET_PACKETS_FAMILIAR_FAMILIAR_PACKET_H_
#define LONEMS_NET_PACKETS_FAMILIAR_FAMILIAR_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/character_records.h"
#include "game/familiar/familiar.h"
#include "net/packet.h"

namespace lonems::net::packets::familiar {

// CFamiliar_InitFromPacket 0x73C830 from the fatigue on
void EncodeFamiliarInit(OutPacket& packet,
                        const game::familiar::Familiar& familiar,
                        const game::character::FamiliarRecord& record);

// LP 513 on, summoned with its effect, to the field
[[nodiscard]] OutPacket FamiliarEnterField(
    uint32_t character_id, const game::familiar::Familiar& familiar,
    const game::character::FamiliarRecord& record);
// LP 513 off, to the field
[[nodiscard]] OutPacket FamiliarLeaveField(uint32_t character_id);
// LP 518, to the owner after each SetField
[[nodiscard]] OutPacket FamiliarTransferField(
    uint32_t character_id, const game::familiar::Familiar& familiar,
    const game::character::FamiliarRecord& record);
// LP 514: the path as the client sent it
[[nodiscard]] OutPacket FamiliarMove(uint32_t character_id,
                                     std::span<const uint8_t> raw_path);
// LP 515: the single-target attack shown to others
[[nodiscard]] OutPacket FamiliarHit(
    uint32_t character_id,
    const game::familiar::FamiliarSingleTargetAttackRequest& request);
// LP 516, with the request's kept targets and clamped lines
[[nodiscard]] OutPacket FamiliarAttack(
    uint32_t character_id,
    const game::familiar::FamiliarAttackRequest& request);
// LP 517: only the label of a summoned familiar
[[nodiscard]] OutPacket FamiliarRename(uint32_t character_id,
                                       uint32_t familiar_id,
                                       std::string_view name);
// LP 519, to the owner
[[nodiscard]] OutPacket FamiliarFatigueUpdate(
    uint32_t character_id, const game::character::FamiliarRecord& record);
// LP 631. updated shows 9183, else the client names the familiar or shows 9181
[[nodiscard]] OutPacket FamiliarRegisterResult(
    const game::character::FamiliarRecord& record, bool updated);
// LP 632: notice 9144
[[nodiscard]] OutPacket FamiliarInvalidName();

// CUIFamiliarBoosterPack::OnBoosterPackResult 0xE1B936 -> UI state
enum class BoosterPackResult : uint8_t {
  kReady = 0x9A,
  kReveal = 0x9B,
  kCards = 0x9C,
  kRefused = 0x9D
};
// CUIFamiliarBoosterPack::OnBoosterPackResult 0xE1BB08 -> USE space notice
enum class BoosterPackRefusal : uint8_t { kInvalid = 0, kInventoryFull = 5 };
[[nodiscard]] OutPacket FamiliarBoosterPackResult(BoosterPackResult result);
[[nodiscard]] OutPacket FamiliarBoosterPackCards(
    const game::familiar::BoosterPackCards& cards);
[[nodiscard]] OutPacket FamiliarBoosterPackRefused(BoosterPackRefusal reason);

}  // namespace lonems::net::packets::familiar

#endif  // LONEMS_NET_PACKETS_FAMILIAR_FAMILIAR_PACKET_H_
