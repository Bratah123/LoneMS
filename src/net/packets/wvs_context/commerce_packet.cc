#include "net/packets/wvs_context/commerce_packet.h"

#include <cstdint>
#include <span>
#include <utility>

#include "game/character/character_records.h"
#include "game/constants/instance/commerce_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packets/user/user_packet.h"

namespace lonems::net::packets::wvs_context {

namespace {

OutPacket CommerciResult(const CommerciResultType type) {
  OutPacket packet(opcode::Server::kCommerciResult);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

void EncodeRecordList(
    OutPacket& packet,
    const std::span<const game::character::VoyageRecord> records) {
  packet.Encode4(static_cast<uint32_t>(records.size()));
  for (const game::character::VoyageRecord& record : records) {
    record.Encode(packet);
  }
}

// 0x16BBBD0 case 10: a party refusal ends the packet after its flag
OutPacket ShipmentResult(const bool party_refused, const bool accepted) {
  OutPacket packet = CommerciResult(CommerciResultType::kShipment);
  packet.Encode1(party_refused ? 1 : 0);
  if (!party_refused) {
    packet.Encode1(accepted ? 1 : 0);
  }
  return packet;
}

}  // namespace

OutPacket CommerciVesselUpgradeResult(
    const game::character::VoyageVessel* vessel) {
  OutPacket packet = CommerciResult(CommerciResultType::kVesselUpgrade);
  packet.Encode1(vessel != nullptr ? 1 : 0);
  if (vessel != nullptr) {
    vessel->EncodeBody(packet);
  }
  return packet;
}

OutPacket CommerciShipmentPartyRefused() { return ShipmentResult(true, false); }

OutPacket CommerciShipmentRefused() { return ShipmentResult(false, false); }

OutPacket CommerciShipmentAccepted(
    const std::span<const game::character::VoyageRecord> records) {
  OutPacket packet = ShipmentResult(false, true);
  EncodeRecordList(packet, records);
  return packet;
}

OutPacket CommerciVesselSet(const game::character::VoyageVessel& vessel) {
  OutPacket packet = CommerciResult(CommerciResultType::kVesselSet);
  vessel.EncodeBody(packet);
  return packet;
}

OutPacket CommerciLicenseResult(const bool unlocked,
                                const uint8_t destination) {
  OutPacket packet = CommerciResult(CommerciResultType::kLicense);
  packet.Encode1(unlocked ? 1 : 0);
  packet.Encode1(destination);
  return packet;
}

OutPacket CommerciLicenseCount(const uint8_t destination,
                               const uint32_t voyage_count) {
  OutPacket packet = CommerciResult(CommerciResultType::kLicenseCount);
  packet.Encode4(destination);
  packet.Encode4(voyage_count);
  return packet;
}

OutPacket CommerciGoodsRecord(const uint32_t item_id, const uint32_t count) {
  OutPacket packet = CommerciResult(CommerciResultType::kGoodsRecord);
  packet.Encode4(item_id);
  packet.Encode4(count);
  return packet;
}

OutPacket CommerciGoodsRecords(
    const std::span<const game::character::VoyageRecord> records) {
  constexpr bool kRecordsFollow = true;
  OutPacket packet = CommerciResult(CommerciResultType::kGoodsRecords);
  packet.Encode1(kRecordsFollow ? 1 : 0);
  EncodeRecordList(packet, records);
  return packet;
}

OutPacket ActionBarResult(const ActionBarResultType type,
                          const int32_t bar_id) {
  OutPacket packet(opcode::Server::kActionBarResult);
  packet.Encode4(std::to_underlying(type));
  packet.Encode4(static_cast<uint32_t>(bar_id));
  return packet;
}

OutPacket CommerciTransferResult(
    const game::constants::CommerceTransferResult result,
    const int32_t from_item_id, const int32_t to_item_id) {
  OutPacket packet =
      user::UserEffectLocal(user::UserEffectType::kSuccessionResult);
  packet.Encode4(std::to_underlying(result));
  packet.Encode4(static_cast<uint32_t>(from_item_id));
  packet.Encode4(static_cast<uint32_t>(to_item_id));
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
