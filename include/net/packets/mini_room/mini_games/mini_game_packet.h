#ifndef LONEMS_NET_PACKETS_MINI_ROOM_MINI_GAMES_MINI_GAME_PACKET_H_
#define LONEMS_NET_PACKETS_MINI_ROOM_MINI_GAMES_MINI_GAME_PACKET_H_

#include <span>

#include "game/constants/social/mini_room_constants.h"
#include "game/mini_room/mini_games/mini_game.h"
#include "net/packet.h"

namespace lonems::game::character {

struct MiniGameRecord;

}  // namespace lonems::game::character

namespace lonems::net::packets::mini_room {

// LP 1094/87 to 106 for COmokDlg 0xB8C960 and CMemoryGameDlg 0xA83F00
[[nodiscard]] OutPacket MiniGameTieRequest();
[[nodiscard]] OutPacket MiniGameTieResult();
[[nodiscard]] OutPacket MiniGameRetreatRequest();
[[nodiscard]] OutPacket MiniGameRetreatResult(bool accepted, uint8_t removed,
                                              uint8_t next_slot);
[[nodiscard]] OutPacket MiniGameUserReady();
[[nodiscard]] OutPacket MiniGameUserCancelReady();
[[nodiscard]] OutPacket OmokUserStart(uint8_t second_slot);
[[nodiscard]] OutPacket MemoryGameUserStart(uint8_t second_slot,
                                            std::span<const int32_t> faces);
[[nodiscard]] OutPacket MiniGameResult(
    game::constants::MiniGameResult result, uint8_t winner_slot,
    std::span<const game::character::MiniGameRecord,
              game::constants::kMiniGameMaxUsers> records);
[[nodiscard]] OutPacket MiniGameTimeOver(uint8_t next_slot);
[[nodiscard]] OutPacket OmokPutStoneChecker(int32_t x, int32_t y,
                                            uint8_t stone);
[[nodiscard]] OutPacket OmokPutStoneCheckerErr(
    game::constants::OmokStoneError error);
[[nodiscard]] OutPacket MemoryTurnUpCardFirst(uint8_t position);
[[nodiscard]] OutPacket MemoryTurnUpCardSecond(
    uint8_t position, uint8_t first_position, uint8_t mover,
    game::mini_room::MemoryCardResult result);

}  // namespace lonems::net::packets::mini_room

#endif  // LONEMS_NET_PACKETS_MINI_ROOM_MINI_GAMES_MINI_GAME_PACKET_H_
