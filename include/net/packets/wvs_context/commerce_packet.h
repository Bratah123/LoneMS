#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_COMMERCE_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_COMMERCE_PACKET_H_

#include <cstdint>
#include <span>

#include "game/character/character_records.h"
#include "game/constants/instance/commerce_constants.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext_OnCommerciResult 0x16BBBD0
enum class CommerciResultType : uint8_t {
  kVesselUpgrade = 9,
  kShipment = 10,
  kVesselReplace11 = 11,
  kVesselReplace12 = 12,
  kLicense = 13,
  kLicenseCount = 14,
  kGoodsRecord = 15,
  kGoodsRecords = 16,
  kVesselSet = 17,
};

// CWvsContext::OnActionBarResult 0x1676100
enum class ActionBarResultType : uint32_t {
  kCreate = 5,
  kRemove = 6,
  kCreateSelected = 7,
  kVerifyAck = 8,
  kVerifyState = 9,
  kSetCoolTime = 10,
  kUsableCntModify = 11,
  kUsableCntReset = 12,
  kUsableCntResetAll = 13,
  kUsableCntPickUpFail = 14,
};

// Null refuses and only clears the exclusive request
[[nodiscard]] OutPacket CommerciVesselUpgradeResult(
    const game::character::VoyageVessel* vessel);

// StringPool 9978: a party member cannot sail
[[nodiscard]] OutPacket CommerciShipmentPartyRefused();
// StringPool 12833: the shipment was refused
[[nodiscard]] OutPacket CommerciShipmentRefused();
// Replaces the goods records and closes UI 189
[[nodiscard]] OutPacket CommerciShipmentAccepted(
    std::span<const game::character::VoyageRecord> records);

[[nodiscard]] OutPacket CommerciVesselSet(
    const game::character::VoyageVessel& vessel);

[[nodiscard]] OutPacket CommerciLicenseResult(bool unlocked,
                                              uint8_t destination);
[[nodiscard]] OutPacket CommerciLicenseCount(uint8_t destination,
                                             uint32_t voyage_count);

[[nodiscard]] OutPacket CommerciGoodsRecord(uint32_t item_id, uint32_t count);
// An upsert per record: a key left out keeps its old count in the client
[[nodiscard]] OutPacket CommerciGoodsRecords(
    std::span<const game::character::VoyageRecord> records);

[[nodiscard]] OutPacket ActionBarResult(ActionBarResultType type,
                                        int32_t bar_id);

// UserEffectLocal type 63, which also clears CP 428's exclusive request
[[nodiscard]] OutPacket CommerciTransferResult(
    game::constants::CommerceTransferResult result, int32_t from_item_id,
    int32_t to_item_id);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_COMMERCE_PACKET_H_
