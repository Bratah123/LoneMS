#include "net/packets/wvs_context/reward_box_packet.h"

#include <cstdint>

#include "game/reward_box/reward_box.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

namespace {

using game::reward_box::CashItemFailCode;
using game::reward_box::GameItemFailCode;
using game::reward_box::RewardBoxItem;
using game::reward_box::RewardBoxType;
using game::reward_box::RewardFailReason;
using game::reward_box::RewardResultMode;

OutPacket RewardResult(const RewardResultMode mode) {
  OutPacket packet(opcode::Server::kRewardResult);
  packet.Encode1(static_cast<uint8_t>(mode));
  return packet;
}

}  // namespace

OutPacket RewardBoxList(const game::reward_box::RewardBox& reward_box) {
  OutPacket packet = RewardResult(RewardResultMode::kList);
  packet.Encode4(static_cast<uint32_t>(reward_box.items().size()));
  for (const RewardBoxItem& item : reward_box.items()) {
    item.Encode(packet, game::reward_box::kRewardBoxListOptions);
  }
  return packet;
}

// The u32 after the sn is the amount the popup formats
OutPacket RewardReceived(const RewardBoxItem& item) {
  switch (item.type) {
    case RewardBoxType::kGameItem: {
      OutPacket packet = RewardResult(RewardResultMode::kGameItemReceived);
      packet.Encode4(item.sn);
      return packet;
    }
    case RewardBoxType::kCashItem: {
      OutPacket packet = RewardResult(RewardResultMode::kCashItemReceived);
      packet.Encode4(item.sn);
      return packet;
    }
    case RewardBoxType::kMaplePoint: {
      OutPacket packet = RewardResult(RewardResultMode::kMaplePointReceived);
      packet.Encode4(item.sn);
      packet.Encode4(static_cast<uint32_t>(item.maple_point));
      return packet;
    }
    case RewardBoxType::kMeso: {
      OutPacket packet = RewardResult(RewardResultMode::kMesoReceived);
      packet.Encode4(item.sn);
      packet.Encode4(static_cast<uint32_t>(item.meso));
      return packet;
    }
    case RewardBoxType::kExp: {
      OutPacket packet = RewardResult(RewardResultMode::kExpReceived);
      packet.Encode4(item.sn);
      packet.Encode4(static_cast<uint32_t>(item.exp));
      return packet;
    }
  }
  return RewardRetry();
}

OutPacket RewardFailed(const RewardBoxType type,
                       const RewardFailReason reason) {
  const bool full = reason == RewardFailReason::kInventoryFull;
  switch (type) {
    case RewardBoxType::kGameItem: {
      OutPacket packet = RewardResult(RewardResultMode::kGameItemFailed);
      packet.Encode1(static_cast<uint8_t>(
          full ? GameItemFailCode::kInventoryFull : GameItemFailCode::kFailed));
      return packet;
    }
    case RewardBoxType::kCashItem: {
      OutPacket packet = RewardResult(RewardResultMode::kCashItemFailed);
      packet.Encode1(static_cast<uint8_t>(
          full ? CashItemFailCode::kInventoryFull : CashItemFailCode::kFailed));
      return packet;
    }
    case RewardBoxType::kMaplePoint:
      return RewardResult(RewardResultMode::kMaplePointFailed);
    case RewardBoxType::kMeso:
      return RewardResult(RewardResultMode::kMesoFailed);
    case RewardBoxType::kExp:
      return RewardResult(RewardResultMode::kExpFailed);
  }
  return RewardRetry();
}

OutPacket RewardRetry() { return RewardResult(RewardResultMode::kRetry); }

}  // namespace lonems::net::packets::wvs_context
