#include "net/packets/ego_equip/ego_equip_packet.h"

#include <cstdint>
#include <string_view>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::ego_equip {

OutPacket EgoEquipGaugeCompleteReturn() {
  return OutPacket(opcode::Server::kEgoEquipGaugeCompleteReturn);
}

OutPacket EgoEquipCreateUpgradeItemCostInfo(const EgoEquipCostInfo& info) {
  OutPacket packet(opcode::Server::kEgoEquipCreateUpgradeItemCostInfo);
  packet.Encode4(std::to_underlying(info.index));
  packet.Encode4(static_cast<uint32_t>(info.cost.mesos));
  packet.Encode4(static_cast<uint32_t>(info.cost.wp));
  packet.Encode1(info.confirm ? 1 : 0);
  packet.Encode1(info.disable ? 1 : 0);
  return packet;
}

OutPacket EgoEquipCheckUpgradeItemResult(const bool ok,
                                         const std::string_view message,
                                         const uint32_t visible_index) {
  OutPacket packet(opcode::Server::kEgoEquipCheckUpgradeItemResult);
  packet.Encode1(ok ? 1 : 0);
  packet.EncodeStr(message);
  packet.Encode4(visible_index);
  return packet;
}

OutPacket EgoEquipItemUpgradeEffect(const bool success, const bool fade) {
  OutPacket packet(opcode::Server::kEgoEquipItemUpgradeEffect);
  packet.Encode1(success ? 1 : 0);
  packet.Encode1(fade ? 1 : 0);
  return packet;
}

}  // namespace lonems::net::packets::ego_equip
