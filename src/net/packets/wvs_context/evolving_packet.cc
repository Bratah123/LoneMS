
#include "net/packets/wvs_context/evolving_packet.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <utility>

#include "game/character/character_records.h"
#include "net/packets/wvs_context/message_packet.h"

namespace lonems::net::packets::evolving {
namespace {

// CWvsContext::OnEvolvingSystemUIOperation 0x1701360 opens or closes the modal
enum class UiOperation : uint8_t { kCancelEnter = 0, kCountForEnter = 1 };

// OnCoreChangeSlotPositionResult 0x16D6E20 reads the positions on success
enum class SlotChangeResult : uint8_t { kSuccess = 0, kFail = 1 };

OutPacket EvolvingResult(const ResultType type) {
  OutPacket packet(opcode::Server::kEvolvingResult);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

}  // namespace

OutPacket TryEnter(const game::evolving::Circuit& circuit) {
  auto packet = EvolvingResult(ResultType::kTryEnter);
  for (const int32_t id : circuit) {
    packet.Encode4(static_cast<uint32_t>(id));
  }
  return packet;
}

OutPacket CountForEnter(const bool leader) {
  auto packet = EvolvingResult(ResultType::kUiOperation);
  packet.Encode1(std::to_underlying(UiOperation::kCountForEnter));
  packet.Encode1(leader ? 1 : 0);
  return packet;
}

OutPacket CancelEnter() {
  auto packet = EvolvingResult(ResultType::kUiOperation);
  packet.Encode1(std::to_underlying(UiOperation::kCancelEnter));
  return packet;
}

OutPacket EntryMessage(const MessageCode code, const bool unlock,
                       const std::string_view name) {
  const bool with_name = code >= MessageCode::kEnterFailMemberDayLimit;
  OutPacket packet(opcode::Server::kMessage);
  packet.Encode1(std::to_underlying(
      with_name ? message::MessageType::kEvolvingSystemWithName
                : message::MessageType::kEvolvingSystem));
  packet.Encode1(unlock ? 1 : 0);
  packet.Encode1(std::to_underlying(code));
  if (with_name) {
    packet.EncodeStr(name);
  }
  return packet;
}

OutPacket CoreInvenOperationMessage(const MessageCode code, const int32_t id,
                                    const int32_t count) {
  OutPacket packet(opcode::Server::kMessage);
  packet.Encode1(std::to_underlying(message::MessageType::kCoreInvenOperation));
  packet.Encode1(std::to_underlying(code));
  if (code == MessageCode::kAddCoreSuccess ||
      code == MessageCode::kRemoveCoreSuccess) {
    packet.Encode4(static_cast<uint32_t>(id));
    packet.Encode4(static_cast<uint32_t>(count));
  }
  return packet;
}

OutPacket InvenOperationResult(
    const std::span<const CoreChange> changes,
    const std::span<const game::character::Core> cores) {
  std::array<const game::character::Core*,
             game::evolving::kMaxCoreInventorySlots>
      inventory{};
  for (const auto& core : cores) {
    if (core.slot_type ==
            std::to_underlying(game::evolving::SlotType::kInventory) &&
        core.slot < inventory.size()) {
      inventory[core.slot] = &core;
    }
  }
  auto packet = EvolvingResult(ResultType::kInvenOperation);
  packet.Encode4(static_cast<uint32_t>(changes.size()));
  for (const CoreChange& change : changes) {
    packet.Encode1(std::to_underlying(change.op));
    packet.Encode1(change.pos);
    if (change.op != InvenOperation::kDelCore) {
      const auto* core = inventory[change.pos];
      assert(core);
      if (change.op == InvenOperation::kNewCore) {
        packet.Encode4(static_cast<uint32_t>(core->core_id));
      }
      packet.Encode4(static_cast<uint32_t>(core->left_count));
    }
  }
  return packet;
}

OutPacket ChangeSlotPositionResult(const bool accepted,
                                   const game::evolving::CoreSlot src,
                                   const game::evolving::CoreSlot dst) {
  auto packet = EvolvingResult(ResultType::kInvenChangeSlotPos);
  packet.Encode1(std::to_underlying(accepted ? SlotChangeResult::kSuccess
                                             : SlotChangeResult::kFail));
  if (accepted) {
    packet.Encode1(std::to_underlying(src.type));
    packet.Encode1(src.pos);
    packet.Encode1(std::to_underlying(dst.type));
    packet.Encode1(dst.pos);
  }
  return packet;
}

OutPacket ThrowCoreResult(const game::evolving::CoreSlot src,
                          const uint32_t count) {
  auto packet = EvolvingResult(ResultType::kInvenThrowCore);
  packet.Encode1(std::to_underlying(src.type));
  packet.Encode1(src.pos);
  packet.Encode4(count);
  return packet;
}

OutPacket InvenSortResult(const std::span<const game::character::Core> cores) {
  auto packet = EvolvingResult(ResultType::kInvenSort);
  const auto inventory =
      std::to_underlying(game::evolving::SlotType::kInventory);
  packet.Encode4(static_cast<uint32_t>(
      std::ranges::count(cores, inventory, &game::character::Core::slot_type)));
  for (const auto& core : cores) {
    if (core.slot_type == inventory) {
      packet.Encode4(core.slot);
      packet.Encode4(static_cast<uint32_t>(core.core_id));
      packet.Encode4(static_cast<uint32_t>(core.left_count));
    }
  }
  return packet;
}

}  // namespace lonems::net::packets::evolving
