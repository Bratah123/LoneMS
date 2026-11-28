#include <cstdint>
#include <utility>

#include "game/field/pool/mini_room_pool.h"
#include "net/packets/mini_room/mini_games/mini_game_packet.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::mini_room {
namespace {

namespace omok_packets = net::packets::mini_room;
using constants::MiniGameResult;
using constants::MiniRoomAction;

void LogOmokRefusal(const user::User& user, const MiniRoomAction action) {
  util::LogDebug("[MiniRoom] {} refused Omok action {}", user.character_id(),
                 std::to_underlying(action));
}

}  // namespace

void MiniRoomPool::CancelOmokAsks(MiniRoom& room) {
  OmokRoom& game = *room.omok_room();
  CancelMiniGameTie(room, game);
  if (game.retreat_asker) {
    game.cancelled_retreat_reply[OtherMiniGameSlot(*game.retreat_asker)] = true;
    if (user::User* asker = UserAt(room, *game.retreat_asker)) {
      asker->socket().SendPacket(
          omok_packets::MiniGameRetreatResult(false, 0, game.turn));
    }
    game.retreat_asker.reset();
  }
}

void MiniRoomPool::PassOmokTurn(MiniRoom& room,
                                const MiniRoomClock::time_point now) {
  OmokRoom& game = *room.omok_room();
  game.turn = OtherMiniGameSlot(game.turn);
  game.turn_started = now;
  game.tie_asked = {};
  SendToRoom(room, omok_packets::MiniGameTimeOver(game.turn));
}

void MiniRoomPool::OnOmokPutStone(user::User& user, const int32_t x,
                                  const int32_t y, const uint8_t stone,
                                  const MiniRoomClock::time_point now) {
  if (!user.mini_room().TryMiniRoomRequest(now)) {
    return;
  }
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  OmokRoom* game = room == nullptr ? nullptr : room->omok_room();
  if (game == nullptr || !game->game_on() || game->turn != slot ||
      stone != game->stone[slot] || x < 0 || x >= constants::kOmokBoardSize ||
      y < 0 || y >= constants::kOmokBoardSize) {
    LogOmokRefusal(user, MiniRoomAction::kOmokPutStoneChecker);
    return;
  }
  const auto result = game->board.Place(static_cast<uint8_t>(x),
                                        static_cast<uint8_t>(y), stone);
  switch (result) {
    case OmokPlaceResult::kDoubleThree:
    case OmokPlaceResult::kOccupied:
    case OmokPlaceResult::kOutOfBoard:
      user.socket().SendPacket(omok_packets::OmokPutStoneCheckerErr(
          result == OmokPlaceResult::kDoubleThree
              ? constants::OmokStoneError::kDoubleThree
              : constants::OmokStoneError::kNormal));
      return;
    default:
      break;
  }
  SendToRoom(*room, omok_packets::OmokPutStoneChecker(x, y, stone));
  if (result == OmokPlaceResult::kFive || result == OmokPlaceResult::kFull) {
    EndMiniGame(*room,
                result == OmokPlaceResult::kFive ? MiniGameResult::kWin
                                                 : MiniGameResult::kTie,
                slot);
    return;
  }
  CancelOmokAsks(*room);
  game->turn = OtherMiniGameSlot(slot);
  game->turn_started = now;
  game->tie_asked = {};
}

void MiniRoomPool::OnOmokRetreat(user::User& user, MiniRoom& room,
                                 OmokRoom& game, const uint8_t slot,
                                 const MiniRoomAction action,
                                 const bool accepted,
                                 const MiniRoomClock::time_point now) {
  const uint8_t other = OtherMiniGameSlot(slot);
  switch (action) {
    case MiniRoomAction::kMgrpRetreatRequest:
      if (game.retreat_used[slot] ||
          game.board.stone_count(game.stone[slot]) == 0) {
        break;
      }
      if (game.cancelled_retreat_reply[other] || game.retreat_asker) {
        if (game.retreat_asker != slot) {
          user.socket().SendPacket(
              omok_packets::MiniGameRetreatResult(false, 0, slot));
        }
        return;
      }
      game.retreat_asker = slot;
      SendToRoom(room, omok_packets::MiniGameRetreatRequest(), &user);
      return;
    case MiniRoomAction::kMgrpRetreatResult: {
      if (game.retreat_asker != other) {
        break;
      }
      game.retreat_asker.reset();
      if (!accepted) {
        SendToRoom(room, omok_packets::MiniGameRetreatResult(false, 0, other),
                   &user);
        return;
      }
      const uint8_t count =
          game.board.last_stone() == game.stone[other] ? 1 : 2;
      const uint8_t removed = game.board.Retreat(count);
      game.turn = other;
      game.turn_started = now;
      game.retreat_used[other] = true;
      game.tie_asked = {};
      CancelOmokAsks(room);
      SendToRoom(room,
                 omok_packets::MiniGameRetreatResult(true, removed, other));
      return;
    }
    default:
      break;
  }
  LogOmokRefusal(user, action);
}

}  // namespace lonems::game::mini_room
