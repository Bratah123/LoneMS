#include <array>
#include <cstdint>
#include <utility>

#include "game/character/character_records.h"
#include "game/mini_room/mini_room_pool.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::mini_room {
namespace {

namespace omok_packets = net::packets::mini_room;
using constants::MiniGameResult;
using constants::MiniRoomAction;
using constants::MiniRoomGameMessage;
using constants::MiniRoomLeaveReason;

constexpr uint8_t OtherOmokSlot(const uint8_t slot) { return 1 - slot; }

void LogOmokRefusal(const user::User& user, const MiniRoomAction action) {
  util::LogDebug("[MiniRoom] {} refused Omok action {}", user.character_id(),
                 std::to_underlying(action));
}

}  // namespace

void MiniRoomPool::CancelOmokAsks(MiniRoom& room) {
  OmokRoom& game = *room.omok_room();
  if (game.tie_asker) {
    game.cancelled_tie_reply[OtherOmokSlot(*game.tie_asker)] = true;
    if (user::User* asker = UserAt(room, *game.tie_asker)) {
      asker->socket().SendPacket(omok_packets::MiniGameTieResult());
    }
    game.tie_asker.reset();
  }
  if (game.retreat_asker) {
    game.cancelled_retreat_reply[OtherOmokSlot(*game.retreat_asker)] = true;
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
  game.turn = OtherOmokSlot(game.turn);
  game.turn_started = now;
  game.tie_asked = {};
  SendToRoom(room, omok_packets::MiniGameTimeOver(game.turn));
}

void MiniRoomPool::UpdateOmokGames(const MiniRoomClock::time_point now) {
  for (MiniRoom& room : rooms_.objects()) {
    const OmokRoom* game = room.omok_room();
    if (game != nullptr && game->game_on() &&
        now >= game->turn_started + constants::kOmokTurnTime +
                   constants::kOmokTimeOverGrace) {
      PassOmokTurn(room, now);
    }
  }
}

void MiniRoomPool::LeaveOmokRoom(MiniRoom& room, const uint8_t slot,
                                 const MiniRoomLeaveReason reason,
                                 const bool tell_self) {
  OmokRoom& game = *room.omok_room();
  if (game.game_on()) {
    EndOmokGame(room, MiniGameResult::kGiveUp, OtherOmokSlot(slot),
                UserAt(room, slot));
    return;
  }
  if (slot != kOwnerSlot) {
    game.phase = OmokPhase::kOpen;
    game.cancelled_tie_reply[slot] = false;
    game.cancelled_retreat_reply[slot] = false;
    RemoveFromRoom(room, slot, reason, tell_self);
    return;
  }
  RemoveBalloon(room);
  game.phase = OmokPhase::kPreparing;
  if (user::User* owner = UserAt(room, slot)) {
    if (tell_self) {
      owner->socket().SendPacket(omok_packets::Leave(slot, reason));
    }
    owner->set_mini_room_sn(0);
  }
  room.SetUser(slot, 0);
  Destroy(room.sn(), MiniRoomLeaveReason::kHostOut);
}

void MiniRoomPool::EndOmokGame(MiniRoom& room, const MiniGameResult result,
                               const uint8_t winner, const user::User* leaver) {
  OmokRoom& game = *room.omok_room();
  const bool tie = result == MiniGameResult::kTie;
  std::array<character::MiniGameRecord, constants::kMiniGameMaxUsers> records{};
  const std::array players{UserAt(room, kOwnerSlot),
                           UserAt(room, OtherOmokSlot(kOwnerSlot))};
  if (players.front() == nullptr || players.back() == nullptr) {
    util::LogError("[MiniRoom] missing player in Omok room {}", room.sn());
    Destroy(room.sn(), MiniRoomLeaveReason::kClosed);
    return;
  }
  for (uint8_t slot = 0; slot < constants::kMiniGameMaxUsers; ++slot) {
    auto outcome = MiniGameOutcome::kDraw;
    if (!tie) {
      outcome = slot == winner ? MiniGameOutcome::kWin : MiniGameOutcome::kLose;
    }
    players[slot]->AddMiniGameResult(constants::kOmokGameId, outcome);
    records[slot] = players[slot]->MiniGameRecordOf(constants::kOmokGameId);
  }
  SendToRoom(room, omok_packets::MiniGameResult(result, winner, records),
             leaver);
  const auto booked = game.leave_booked;
  if (game.tie_asker) {
    game.cancelled_tie_reply[OtherOmokSlot(*game.tie_asker)] = true;
    game.tie_asker.reset();
  }
  if (game.retreat_asker) {
    game.cancelled_retreat_reply[OtherOmokSlot(*game.retreat_asker)] = true;
    game.retreat_asker.reset();
  }
  game.next_first = OtherOmokSlot(tie ? game.next_first : winner);
  game.leave_booked = {};
  game.tie_asked = {};
  game.retreat_used = {};
  game.board.Clear();
  game.phase = OmokPhase::kOpen;
  UpdateBalloon(room);
  if (leaver != nullptr) {
    const uint8_t leaving = OtherOmokSlot(winner);
    LeaveOmokRoom(room, leaving, MiniRoomLeaveReason::kUserRequest, false);
    if (leaving == kOwnerSlot) {
      return;
    }
  }
  if (booked[kOwnerSlot]) {
    LeaveOmokRoom(room, kOwnerSlot, MiniRoomLeaveReason::kBooked, true);
  } else if (leaver == nullptr && booked[OtherOmokSlot(kOwnerSlot)]) {
    LeaveOmokRoom(room, OtherOmokSlot(kOwnerSlot), MiniRoomLeaveReason::kBooked,
                  true);
  }
}

void MiniRoomPool::OnOmokPutStone(user::User& user, const int32_t x,
                                  const int32_t y, const uint8_t stone,
                                  const MiniRoomClock::time_point now) {
  if (!user.TryMiniRoomRequest(now)) {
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
    EndOmokGame(*room,
                result == OmokPlaceResult::kFive ? MiniGameResult::kWin
                                                 : MiniGameResult::kTie,
                slot);
    return;
  }
  CancelOmokAsks(*room);
  game->turn = OtherOmokSlot(slot);
  game->turn_started = now;
  game->tie_asked = {};
}

void MiniRoomPool::OnOmokAction(user::User& user, const MiniRoomAction action,
                                const bool accepted,
                                const MiniRoomClock::time_point now) {
  if (!user.TryMiniRoomRequest(now)) {
    return;
  }
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  OmokRoom* game = room == nullptr ? nullptr : room->omok_room();
  if (game == nullptr || !game->open()) {
    LogOmokRefusal(user, action);
    return;
  }
  const uint8_t other = OtherOmokSlot(slot);
  if ((action == MiniRoomAction::kMgrpTieResult &&
       std::exchange(game->cancelled_tie_reply[slot], false)) ||
      (action == MiniRoomAction::kMgrpRetreatResult &&
       std::exchange(game->cancelled_retreat_reply[slot], false))) {
    return;
  }
  if (!game->game_on()) {
    switch (action) {
      case MiniRoomAction::kMgrpUserReady:
      case MiniRoomAction::kMgrpUserCancelReady: {
        const bool ready = action == MiniRoomAction::kMgrpUserReady;
        if (slot == kOwnerSlot || ready == (game->phase == OmokPhase::kReady)) {
          break;
        }
        game->phase = ready ? OmokPhase::kReady : OmokPhase::kOpen;
        SendToRoom(*room, ready ? omok_packets::MiniGameUserReady()
                                : omok_packets::MiniGameUserCancelReady());
        return;
      }
      case MiniRoomAction::kMgrpUserBan:
        if (slot == kOwnerSlot && room->user(other) != 0) {
          LeaveOmokRoom(*room, other, MiniRoomLeaveReason::kKicked, true);
          return;
        }
        break;
      case MiniRoomAction::kMgrpUserStart:
        if (slot == kOwnerSlot && game->phase == OmokPhase::kReady &&
            UserAt(*room, other) != nullptr) {
          game->phase = OmokPhase::kPlaying;
          game->turn = game->next_first;
          const uint8_t second = OtherOmokSlot(game->turn);
          game->stone[game->turn] = constants::kOmokFirstStone;
          game->stone[second] = constants::kOmokSecondStone;
          game->turn_started = now;
          SendToRoom(*room, omok_packets::OmokUserStart(second));
          SendToRoom(*room,
                     omok_packets::GameMessage(
                         MiniRoomGameMessage::kGameStarted, NameOf(user)));
          UpdateBalloon(*room);
          return;
        }
        break;
      default:
        break;
    }
    LogOmokRefusal(user, action);
    return;
  }
  switch (action) {
    case MiniRoomAction::kMgrpGiveUpRequest:
      SendToRoom(*room, omok_packets::GameMessage(MiniRoomGameMessage::kGiveUp,
                                                  NameOf(user)));
      EndOmokGame(*room, MiniGameResult::kGiveUp, other);
      return;
    case MiniRoomAction::kMgrpTimeOver:
      if (slot == game->turn && now >= game->turn_started +
                                           constants::kOmokTurnTime -
                                           constants::kOmokTimeOverEarly) {
        PassOmokTurn(*room, now);
      }
      return;
    case MiniRoomAction::kMgrpLeaveEngage:
    case MiniRoomAction::kMgrpLeaveEngageCancel: {
      const bool booked = action == MiniRoomAction::kMgrpLeaveEngage;
      if (booked == game->leave_booked[slot]) {
        break;
      }
      game->leave_booked[slot] = booked;
      SendToRoom(*room, omok_packets::GameMessage(
                            booked ? MiniRoomGameMessage::kLeaveEngaged
                                   : MiniRoomGameMessage::kLeaveEngageCancelled,
                            NameOf(user)));
      return;
    }
    case MiniRoomAction::kMgrpTieRequest:
      if (game->tie_asked[slot]) {
        break;
      }
      game->tie_asked[slot] = true;
      if (game->cancelled_tie_reply[other] || game->tie_asker) {
        if (game->tie_asker == slot) {
          return;
        }
        user.socket().SendPacket(omok_packets::MiniGameTieResult());
        return;
      }
      game->tie_asker = slot;
      SendToRoom(*room, omok_packets::MiniGameTieRequest(), &user);
      return;
    case MiniRoomAction::kMgrpTieResult:
      if (game->tie_asker != other) {
        break;
      }
      game->tie_asker.reset();
      if (accepted) {
        EndOmokGame(*room, MiniGameResult::kTie, other);
      } else {
        SendToRoom(*room, omok_packets::MiniGameTieResult(), &user);
      }
      return;
    case MiniRoomAction::kMgrpRetreatRequest:
      if (game->retreat_used[slot] ||
          game->board.stone_count(game->stone[slot]) == 0) {
        break;
      }
      if (game->cancelled_retreat_reply[other] || game->retreat_asker) {
        if (game->retreat_asker != slot) {
          user.socket().SendPacket(
              omok_packets::MiniGameRetreatResult(false, 0, slot));
        }
        return;
      }
      game->retreat_asker = slot;
      SendToRoom(*room, omok_packets::MiniGameRetreatRequest(), &user);
      return;
    case MiniRoomAction::kMgrpRetreatResult: {
      if (game->retreat_asker != other) {
        break;
      }
      game->retreat_asker.reset();
      if (!accepted) {
        SendToRoom(*room, omok_packets::MiniGameRetreatResult(false, 0, other),
                   &user);
        return;
      }
      const uint8_t count =
          game->board.last_stone() == game->stone[other] ? 1 : 2;
      const uint8_t removed = game->board.Retreat(count);
      game->turn = other;
      game->turn_started = now;
      game->retreat_used[other] = true;
      game->tie_asked = {};
      CancelOmokAsks(*room);
      SendToRoom(*room,
                 omok_packets::MiniGameRetreatResult(true, removed, other));
      return;
    }
    default:
      break;
  }
  LogOmokRefusal(user, action);
}

}  // namespace lonems::game::mini_room
