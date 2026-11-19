#include "net/packets/mini_room/mini_games/mini_game_packet.h"

#include "game/character/character_records.h"
#include "net/packets/mini_room/mini_room_packet.h"

namespace lonems::net::packets::mini_room {

namespace {

using game::constants::MiniRoomAction;

// CMemoryGameDlg 0x69 first flip u8 1, the second carries the match result
constexpr uint8_t kTurnUpFirst = 1;
constexpr uint8_t kTurnUpSecond = 0;

}  // namespace

OutPacket MiniGameTieRequest() {
  return Action(MiniRoomAction::kMgrpTieRequest);
}

OutPacket MiniGameTieResult() { return Action(MiniRoomAction::kMgrpTieResult); }

OutPacket MiniGameRetreatRequest() {
  return Action(MiniRoomAction::kMgrpRetreatRequest);
}

OutPacket MiniGameRetreatResult(const bool accepted, const uint8_t removed,
                                const uint8_t next_slot) {
  OutPacket packet = Action(MiniRoomAction::kMgrpRetreatResult);
  packet.Encode1(accepted ? 1 : 0);
  if (accepted) {
    packet.Encode1(removed);
    packet.Encode1(next_slot);
  }
  return packet;
}

OutPacket MiniGameUserReady() { return Action(MiniRoomAction::kMgrpUserReady); }

OutPacket MiniGameUserCancelReady() {
  return Action(MiniRoomAction::kMgrpUserCancelReady);
}

OutPacket OmokUserStart(const uint8_t second_slot) {
  OutPacket packet = Action(MiniRoomAction::kMgrpUserStart);
  packet.Encode1(second_slot);
  return packet;
}

OutPacket MemoryGameUserStart(const uint8_t second_slot,
                              const std::span<const int32_t> faces) {
  OutPacket packet = Action(MiniRoomAction::kMgrpUserStart);
  packet.Encode1(second_slot);
  packet.Encode1(static_cast<uint8_t>(faces.size()));
  for (const int32_t face : faces) {
    packet.Encode4(static_cast<uint32_t>(face));
  }
  return packet;
}

OutPacket MiniGameResult(const game::constants::MiniGameResult result,
                         const uint8_t winner_slot,
                         const std::span<const game::character::MiniGameRecord,
                                         game::constants::kMiniGameMaxUsers>
                             records) {
  OutPacket packet = Action(MiniRoomAction::kMgrpGameResult);
  packet.Encode1(std::to_underlying(result));
  if (result != game::constants::MiniGameResult::kTie) {
    packet.Encode1(winner_slot);
  }
  for (const game::character::MiniGameRecord& record : records) {
    record.Encode(packet);
  }
  return packet;
}

OutPacket MiniGameTimeOver(const uint8_t next_slot) {
  OutPacket packet = Action(MiniRoomAction::kMgrpTimeOver);
  packet.Encode1(next_slot);
  return packet;
}

OutPacket OmokPutStoneChecker(const int32_t x, const int32_t y,
                              const uint8_t stone) {
  OutPacket packet = Action(MiniRoomAction::kOmokPutStoneChecker);
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
  packet.Encode1(stone);
  return packet;
}

OutPacket OmokPutStoneCheckerErr(const game::constants::OmokStoneError error) {
  OutPacket packet = Action(MiniRoomAction::kOmokPutStoneCheckerErr);
  packet.Encode1(std::to_underlying(error));
  return packet;
}

OutPacket MemoryTurnUpCardFirst(const uint8_t position) {
  OutPacket packet = Action(MiniRoomAction::kMemoryTurnUpCard);
  packet.Encode1(kTurnUpFirst);
  packet.Encode1(position);
  return packet;
}

OutPacket MemoryTurnUpCardSecond(
    const uint8_t position, const uint8_t first_position, const uint8_t mover,
    const game::mini_room::MemoryCardResult result) {
  OutPacket packet = Action(MiniRoomAction::kMemoryTurnUpCard);
  packet.Encode1(kTurnUpSecond);
  packet.Encode1(position);
  packet.Encode1(first_position);
  packet.Encode1(result == game::mini_room::MemoryCardResult::kMatch
                     ? game::constants::kMiniGameMaxUsers + mover
                     : mover);
  return packet;
}

}  // namespace lonems::net::packets::mini_room
