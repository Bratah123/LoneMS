#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_EVOLVING_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_EVOLVING_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/evolving/evolving_system.h"
#include "net/packet.h"

namespace lonems::net::packets::evolving {

// CWvsContext::OnEvolvingResult 0x1706A30 selects the operation
enum class ResultType : uint8_t {
  kTryEnter = 0,
  kUiOperation = 1,
  kInvenOperation = 2,
  kInvenChangeSlotPos = 3,
  kInvenThrowCore = 4,
  kInvenSort = 5,
};

// CWvsContext::OnCoreInventoryOperation 0x16DC010 updates one inventory slot
enum class InvenOperation : uint8_t {
  kNewCore = 0,
  kChangeNumber = 1,
  kDelCore = 2,
};

struct CoreChange {
  InvenOperation op;
  uint8_t pos;
};

// CWvsContext::OnMessage 0x1706F20 routes these ES_MS codes to types 28-30
enum class MessageCode : uint8_t {
  kEnterConfirm = 0,
  kEnterFailUnknown = 1,
  kEnterFailInvalidCircuit = 2,
  kEnterFailInvalidDataSvr = 3,
  kEnterFailAlreadyCount = 4,
  kEnterFailIsNotBoss = 5,
  kEnterFailNoUser = 6,
  kEnterFailDayLimit = 7,
  kEnterFailLevel = 8,
  kEnterFailIsDead = 9,
  kEnterFailEnterField = 10,
  kEnterFailBusy = 11,
  kEnterFailMemberChange = 12,
  kEnterFailFull = 13,
  kEnterFailMemberDayLimit = 14,
  kEnterFailMemberLevel = 15,
  kEnterFailMemberIsDead = 16,
  kEnterFailMemberEnterField = 17,
  kEnterFailMemberBusy = 18,
  kEnterFailMemberUnknown = 19,
  kEnterFailMemberRequestCancel = 20,
  kEnterFailMemberTutorialNotComplete = 21,
  kAddCoreSuccess = 22,
  kAddCoreFailInvenIsFull = 23,
  kAddCoreFailUnknown = 24,
  kRemoveCoreSuccess = 25,
  kRemoveCoreFailNotEnoughItem = 26,
  kRemoveCoreFailUnknown = 27,
};

[[nodiscard]] OutPacket TryEnter(const game::evolving::Circuit& circuit);
[[nodiscard]] OutPacket CountForEnter(bool leader);
[[nodiscard]] OutPacket CancelEnter();
[[nodiscard]] OutPacket EntryMessage(MessageCode code, bool unlock,
                                     std::string_view name = {});
[[nodiscard]] OutPacket CoreInvenOperationMessage(MessageCode code,
                                                  int32_t id = 0,
                                                  int32_t count = 0);
[[nodiscard]] OutPacket InvenOperationResult(
    std::span<const CoreChange> changes,
    std::span<const game::character::Core> cores);
[[nodiscard]] OutPacket ChangeSlotPositionResult(bool accepted,
                                                 game::evolving::CoreSlot src,
                                                 game::evolving::CoreSlot dst);
[[nodiscard]] OutPacket ThrowCoreResult(game::evolving::CoreSlot src,
                                        uint32_t count);
[[nodiscard]] OutPacket InvenSortResult(
    std::span<const game::character::Core> cores);

}  // namespace lonems::net::packets::evolving

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_EVOLVING_PACKET_H_
