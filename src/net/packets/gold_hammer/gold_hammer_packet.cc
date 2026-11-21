#include "net/packets/gold_hammer/gold_hammer_packet.h"

#include <cstdint>

#include "game/constants/item/enchant_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::gold_hammer {

namespace {

using game::constants::GoldHammerResult;
using game::constants::ViciousHammerResult;

// CUIGoldHammer::OnItemUpgradeResult +49: 0 plays Effect_GoldHammer, else fail
constexpr uint32_t kHammerRollSuccess = 0;
constexpr uint32_t kHammerRollFail = 1;
// Mode 2 and 163 u32: 0 shows 5956, 1 shows 5958
constexpr uint32_t kHammerDoneSuccess = 0;
constexpr uint32_t kHammerDoneFail = 1;
// CUIGoldHammer::OnItemUpgradeResult 0xF93780 +50 feeds 5956, no %d in v162.4
constexpr uint32_t kUnknownHammerResultValue = 0;

}  // namespace

OutPacket GoldHammerRolled(const bool success) {
  OutPacket packet(opcode::Server::kGoldHammerResult);
  packet.Encode1(static_cast<uint8_t>(success ? GoldHammerResult::kSuccess
                                              : GoldHammerResult::kFail));
  packet.Encode4(success ? kHammerRollSuccess : kHammerRollFail);
  if (success) {
    packet.Encode4(kUnknownHammerResultValue);
  }
  return packet;
}

OutPacket GoldHammerDone(const bool success) {
  OutPacket packet(opcode::Server::kGoldHammerResult);
  packet.Encode1(static_cast<uint8_t>(GoldHammerResult::kDone));
  packet.Encode4(success ? kHammerDoneSuccess : kHammerDoneFail);
  return packet;
}

OutPacket GoldHammerError(const game::constants::HammerRefusal reason) {
  OutPacket packet(opcode::Server::kGoldHammerResult);
  packet.Encode1(static_cast<uint8_t>(GoldHammerResult::kError));
  packet.Encode4(static_cast<uint32_t>(reason));
  return packet;
}

OutPacket ViciousHammerRolled(const bool success) {
  OutPacket packet(opcode::Server::kViciousHammerResult);
  packet.Encode1(static_cast<uint8_t>(ViciousHammerResult::kGauge));
  packet.Encode4(success ? kHammerRollSuccess : kHammerRollFail);
  packet.Encode4(kUnknownHammerResultValue);
  return packet;
}

OutPacket ViciousHammerDone(const bool success) {
  OutPacket packet(opcode::Server::kViciousHammerResult);
  packet.Encode1(static_cast<uint8_t>(ViciousHammerResult::kDone));
  packet.Encode4(success ? kHammerDoneSuccess : kHammerDoneFail);
  return packet;
}

OutPacket ViciousHammerError(const game::constants::HammerRefusal reason) {
  OutPacket packet(opcode::Server::kViciousHammerResult);
  packet.Encode1(static_cast<uint8_t>(ViciousHammerResult::kError));
  packet.Encode4(static_cast<uint32_t>(reason));
  return packet;
}

}  // namespace lonems::net::packets::gold_hammer
