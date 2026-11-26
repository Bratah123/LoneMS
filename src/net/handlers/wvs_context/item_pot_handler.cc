#include <chrono>
#include <cstdint>

#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/profession/user_profession.h"
#include "user/user.h"

namespace lonems::server {

// CWvsContext::RequestCreateItemPotLifeSlot 0x1721040: item, position, slot
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestCreateItemPot) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const uint32_t position = packet.Decode4();
  const uint32_t pot_slot = packet.Decode4();
  const bool failed = packet.failed();
  client.profession().OnCreateItemPotLifeSlot(failed ? 0 : item_id,
                                              failed ? 0 : position, pot_slot,
                                              std::chrono::steady_clock::now());
}

// CWvsContext::RequestRemoveItemPotLifeSlot 0x1720B00
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestRemoveItemPot) {
  const uint32_t pot_slot = packet.Decode4();
  client.profession().OnRemoveItemPotLifeSlot(packet.failed() ? 0 : pot_slot,
                                              std::chrono::steady_clock::now());
}

// CWvsContext::RequestIncItemPotLifeSatiety 0x17217D0: item, position, slot
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestIncItemPotLifeSatiety) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const uint32_t position = packet.Decode4();
  const uint32_t pot_slot = packet.Decode4();
  client.profession().OnIncItemPotLifeSatiety(
      packet.failed() ? 0 : item_id, position, packet.failed() ? 0 : pot_slot,
      std::chrono::steady_clock::now());
}

// CWvsContext::RequestCureItemPotLifeSick 0x1720BC0: item, position, slot
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestCureItemPotLifeSick) {
  const auto item_id = static_cast<int32_t>(packet.Decode4());
  const uint32_t position = packet.Decode4();
  const uint32_t pot_slot = packet.Decode4();
  const bool failed = packet.failed();
  client.profession().OnCureItemPotLifeSick(failed ? 0 : item_id,
                                            failed ? 0 : position, pot_slot,
                                            std::chrono::steady_clock::now());
}

// CWvsContext::RequestComplateToItemPotLife 0x1720E80
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserRequestComplateToItemPot) {
  const uint32_t pot_slot = packet.Decode4();
  client.profession().OnComplateToItemPotLife(packet.failed() ? 0 : pot_slot,
                                              std::chrono::steady_clock::now());
}

}  // namespace lonems::server
