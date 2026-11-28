#include <array>
#include <cstdint>
#include <utility>

#include "game/character/character_records.h"
#include "game/field/field.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/stat/character_temporary_stat.h"
#include "net/packets/mini_room/mini_games/mini_game_packet.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "user/inventory/user_trunk.h"
#include "user/social/user_mini_room.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/log.h"
#include "wz/field_info.h"

namespace lonems::game::mini_room {
namespace {

namespace game_packets = net::packets::mini_room;
using constants::MiniGameResult;
using constants::MiniRoomAction;
using constants::MiniRoomGameMessage;
using constants::MiniRoomLeaveReason;

void LogMiniGameRefusal(const user::User& user, const MiniRoomAction action) {
  util::LogDebug("[MiniRoom] {} refused mini-game action {}",
                 user.character_id(), std::to_underlying(action));
}

}  // namespace

bool MiniRoomPool::HasMiniGameDialogConflict(const user::User& user) {
  constexpr user::UserActivities kDialogBlockers{
      user::UserActivity::kConversation, user::UserActivity::kStoreBank,
      user::UserActivity::kTrunkMove};
  return user.trunk().trunk_loading() || user.Busy(kDialogBlockers);
}

void MiniRoomPool::OnCreateMiniGame(user::User& user, const MiniRoomType type,
                                    const MiniGameCreateRequest& request,
                                    const MiniRoomClock::time_point now) {
  if (user.mini_room().mini_room_sn() != 0) {
    util::LogDebug("[MiniRoom] {} created mini-game while in a room",
                   user.character_id());
    return;
  }
  using stat::CharacterTemporaryStat;
  const auto& temporary = user.buffs().temporary_stats();
  const auto& remote = user.remote_state();
  if (!CanUseRoom(user) || HasMiniGameDialogConflict(user) ||
      !remote.ad_board.empty() || remote.portable_chair_id != 0 ||
      remote.field_seat_id != user::kNoFieldSeat ||
      user.position().foothold == 0 ||
      temporary.IsSet(CharacterTemporaryStat::kRideVehicle) ||
      temporary.IsSet(CharacterTemporaryStat::kMorph) ||
      temporary.IsSet(CharacterTemporaryStat::kDarkSight) ||
      temporary.IsSet(CharacterTemporaryStat::kSneak)) {
    RefuseEnter(user, constants::MiniRoomEnterResult::kBusy,
                "not free to play");
    return;
  }
  if ((field_.field_template().field_limit() &
       constants::kFieldOptMiniGameLimit) != 0) {
    RefuseEnter(user, constants::MiniRoomEnterResult::kNotAvailableFieldGame,
                "field forbids mini games");
    return;
  }
  const auto title = util::TrimAscii(request.title);
  const auto& inventory =
      user.character_data().inventory(inventory::InventoryType::kEtc);
  if (title.empty() || title.size() > constants::kMaxMiniGameTitleLength ||
      request.password.size() > constants::kMaxMiniGamePasswordLength ||
      request.position == 0 || request.position > inventory.slot_count()) {
    RefuseEnter(user, constants::MiniRoomEnterResult::kPermissionDenied,
                "bad room parameters");
    return;
  }
  const auto* kit = inventory.Find(static_cast<int16_t>(request.position));
  const int32_t item_id = kit != nullptr ? item::Base(kit->item).item_id : 0;
  const bool omok = type == MiniRoomType::kOmok &&
                    request.spec < constants::kOmokSetCount &&
                    item_id == constants::kOmokFirstItem + request.spec;
  const bool memory = type == MiniRoomType::kMemoryGame &&
                      request.spec < constants::kMemoryCardCounts.size() &&
                      item_id == constants::kMemoryGameKit;
  if (!omok && !memory) {
    RefuseEnter(user, constants::MiniRoomEnterResult::kPermissionDenied,
                "invalid mini-game kit or spec");
    return;
  }
  MiniRoom room(
      type, constants::kMiniGameMaxUsers,
      omok ? MiniRoomDetail{OmokRoom{}} : MiniRoomDetail{MemoryGameRoom{}});
  room.set_title(std::string(title));
  room.set_password(std::string(request.password));
  room.set_spec(request.spec);
  room.set_position(user.position().x, user.position().y);
  const auto sn = rooms_.Insert(std::move(room));
  MiniRoom& created = *rooms_.Find(sn);
  created.set_sn(sn);
  Join(created, user, kOwnerSlot, now);
}

void MiniRoomPool::EndMiniGamesForShutdown() {
  for (MiniRoom& room : rooms_.objects()) {
    if (MiniGameRoom* game = room.mini_game();
        game != nullptr && game->game_on()) {
      game->phase = MiniGamePhase::kOpen;
    }
  }
}

void MiniRoomPool::CancelMiniGameTie(MiniRoom& room, MiniGameRoom& game) {
  if (game.tie_asker) {
    game.cancelled_tie_reply[OtherMiniGameSlot(*game.tie_asker)] = true;
    if (user::User* asker = UserAt(room, *game.tie_asker)) {
      asker->socket().SendPacket(game_packets::MiniGameTieResult());
    }
    game.tie_asker.reset();
  }
}

void MiniRoomPool::UpdateMiniGames(const MiniRoomClock::time_point now) {
  for (MiniRoom& room : rooms_.objects()) {
    const OmokRoom* game = room.omok_room();
    if (game != nullptr && game->game_on() &&
        now >= game->turn_started + constants::kOmokTurnTime +
                   constants::kOmokTimeOverGrace) {
      PassOmokTurn(room, now);
    } else if (auto* memory = room.memory_game(); memory != nullptr &&
                                                  memory->game_on() &&
                                                  now >= memory->deadline) {
      PassMemoryTurn(room, *memory, now);
    }
  }
}

void MiniRoomPool::LeaveMiniGame(MiniRoom& room, const uint8_t slot,
                                 const MiniRoomLeaveReason reason,
                                 const bool tell_self) {
  MiniGameRoom& game = *room.mini_game();
  if (game.game_on()) {
    EndMiniGame(room, MiniGameResult::kGiveUp, OtherMiniGameSlot(slot),
                UserAt(room, slot));
    return;
  }
  if (slot != kOwnerSlot) {
    game.phase = MiniGamePhase::kOpen;
    game.cancelled_tie_reply[slot] = false;
    if (auto* omok = room.omok_room()) {
      omok->cancelled_retreat_reply[slot] = false;
    }
    RemoveFromRoom(room, slot, reason, tell_self);
    return;
  }
  RemoveBalloon(room);
  game.phase = MiniGamePhase::kPreparing;
  if (user::User* owner = UserAt(room, slot)) {
    if (tell_self) {
      owner->socket().SendPacket(game_packets::Leave(slot, reason));
    }
    owner->mini_room().set_mini_room_sn(0);
  }
  room.SetUser(slot, 0);
  Destroy(room.sn(), MiniRoomLeaveReason::kHostOut);
}

void MiniRoomPool::EndMiniGame(MiniRoom& room, const MiniGameResult result,
                               const uint8_t winner, const user::User* leaver) {
  MiniGameRoom& game = *room.mini_game();
  const bool tie = result == MiniGameResult::kTie;
  std::array<character::MiniGameRecord, constants::kMiniGameMaxUsers> records{};
  const std::array players{UserAt(room, kOwnerSlot),
                           UserAt(room, OtherMiniGameSlot(kOwnerSlot))};
  if (players.front() == nullptr || players.back() == nullptr) {
    util::LogError("[MiniRoom] missing player in mini-game room {}", room.sn());
    Destroy(room.sn(), MiniRoomLeaveReason::kClosed);
    return;
  }
  for (uint8_t slot = 0; slot < constants::kMiniGameMaxUsers; ++slot) {
    auto outcome = MiniGameOutcome::kDraw;
    if (!tie) {
      outcome = slot == winner ? MiniGameOutcome::kWin : MiniGameOutcome::kLose;
    }
    players[slot]->mini_room().AddMiniGameResult(room.game_id(), outcome);
    records[slot] = players[slot]->mini_room().MiniGameRecordOf(room.game_id());
  }
  SendToRoom(room, game_packets::MiniGameResult(result, winner, records),
             leaver);
  const auto booked = game.leave_booked;
  if (game.tie_asker) {
    game.cancelled_tie_reply[OtherMiniGameSlot(*game.tie_asker)] = true;
    game.tie_asker.reset();
  }
  if (auto* omok = room.omok_room()) {
    if (omok->retreat_asker) {
      omok->cancelled_retreat_reply[OtherMiniGameSlot(*omok->retreat_asker)] =
          true;
      omok->retreat_asker.reset();
    }
    omok->retreat_used = {};
    omok->board.Clear();
  } else if (auto* memory = room.memory_game()) {
    memory->board = {};
    memory->first_position.reset();
  }
  game.next_first = OtherMiniGameSlot(tie ? game.next_first : winner);
  game.leave_booked = {};
  game.tie_asked = {};
  game.phase = MiniGamePhase::kOpen;
  if (!booked[kOwnerSlot] && !booked[OtherMiniGameSlot(kOwnerSlot)] &&
      leaver == nullptr) {
    UpdateBalloon(room);
  }
  if (leaver != nullptr) {
    const uint8_t leaving = OtherMiniGameSlot(winner);
    LeaveMiniGame(room, leaving, MiniRoomLeaveReason::kUserRequest, false);
    if (leaving == kOwnerSlot) {
      return;
    }
  }
  if (booked[kOwnerSlot]) {
    LeaveMiniGame(room, kOwnerSlot, MiniRoomLeaveReason::kBooked, true);
  } else if (leaver == nullptr && booked[OtherMiniGameSlot(kOwnerSlot)]) {
    LeaveMiniGame(room, OtherMiniGameSlot(kOwnerSlot),
                  MiniRoomLeaveReason::kBooked, true);
  }
}

void MiniRoomPool::OnMiniGameAction(user::User& user,
                                    const MiniRoomAction action,
                                    const bool accepted,
                                    const MiniRoomClock::time_point now) {
  const bool within_budget = user.mini_room().TryMiniRoomRequest(now);
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  MiniGameRoom* game = room == nullptr ? nullptr : room->mini_game();
  if (game == nullptr || !game->open()) {
    if (within_budget) {
      LogMiniGameRefusal(user, action);
    }
    return;
  }
  const uint8_t other = OtherMiniGameSlot(slot);
  OmokRoom* omok = room->omok_room();
  MemoryGameRoom* memory = room->memory_game();
  if (memory != nullptr && memory->game_on() && now >= memory->deadline &&
      (action != MiniRoomAction::kMgrpTimeOver || slot == memory->turn)) {
    PassMemoryTurn(*room, *memory, now);
  }
  if ((action == MiniRoomAction::kMgrpTieResult &&
       std::exchange(game->cancelled_tie_reply[slot], false)) ||
      (omok != nullptr && action == MiniRoomAction::kMgrpRetreatResult &&
       std::exchange(omok->cancelled_retreat_reply[slot], false))) {
    return;
  }
  if (!within_budget && (memory == nullptr || !memory->game_on())) {
    return;
  }
  if (!game->game_on()) {
    switch (action) {
      case MiniRoomAction::kMgrpUserReady:
      case MiniRoomAction::kMgrpUserCancelReady: {
        const bool ready = action == MiniRoomAction::kMgrpUserReady;
        if (slot == kOwnerSlot ||
            ready == (game->phase == MiniGamePhase::kReady)) {
          break;
        }
        game->phase = ready ? MiniGamePhase::kReady : MiniGamePhase::kOpen;
        SendToRoom(*room, ready ? game_packets::MiniGameUserReady()
                                : game_packets::MiniGameUserCancelReady());
        return;
      }
      case MiniRoomAction::kMgrpUserBan:
        if (slot == kOwnerSlot && room->user(other) != 0) {
          LeaveMiniGame(*room, other, MiniRoomLeaveReason::kKicked, true);
          return;
        }
        break;
      case MiniRoomAction::kMgrpUserStart:
        if (slot == kOwnerSlot && game->phase == MiniGamePhase::kReady &&
            UserAt(*room, other) != nullptr) {
          game->turn = game->next_first;
          if (omok != nullptr) {
            const uint8_t second = OtherMiniGameSlot(game->turn);
            omok->stone[game->turn] = constants::kOmokFirstStone;
            omok->stone[second] = constants::kOmokSecondStone;
            omok->turn_started = now;
            SendToRoom(*room, game_packets::OmokUserStart(second));
          } else if (!StartMemoryGame(*room, *memory, now)) {
            return;
          }
          game->phase = MiniGamePhase::kPlaying;
          SendToRoom(*room,
                     game_packets::GameMessage(
                         MiniRoomGameMessage::kGameStarted, NameOf(user)));
          UpdateBalloon(*room);
          return;
        }
        break;
      default:
        break;
    }
    LogMiniGameRefusal(user, action);
    return;
  }
  switch (action) {
    case MiniRoomAction::kMgrpGiveUpRequest:
      SendToRoom(*room, game_packets::GameMessage(MiniRoomGameMessage::kGiveUp,
                                                  NameOf(user)));
      EndMiniGame(*room, MiniGameResult::kGiveUp, other);
      return;
    case MiniRoomAction::kMgrpTimeOver:
      if (omok != nullptr && slot == game->turn &&
          now >= omok->turn_started + constants::kOmokTurnTime -
                     constants::kOmokTimeOverEarly) {
        PassOmokTurn(*room, now);
      }
      return;
    case MiniRoomAction::kMgrpLeaveEngage:
    case MiniRoomAction::kMgrpLeaveEngageCancel: {
      const bool booked = action == MiniRoomAction::kMgrpLeaveEngage;
      if (booked == game->leave_booked[slot]) {
        return;
      }
      game->leave_booked[slot] = booked;
      if (within_budget) {
        SendToRoom(*room,
                   game_packets::GameMessage(
                       booked ? MiniRoomGameMessage::kLeaveEngaged
                              : MiniRoomGameMessage::kLeaveEngageCancelled,
                       NameOf(user)));
      }
      return;
    }
    case MiniRoomAction::kMgrpTieRequest:
      if (game->tie_asked[slot]) {
        return;
      }
      game->tie_asked[slot] = true;
      if (!within_budget || game->cancelled_tie_reply[other] ||
          game->tie_asker) {
        if (game->tie_asker == slot) {
          return;
        }
        user.socket().SendPacket(game_packets::MiniGameTieResult());
        return;
      }
      game->tie_asker = slot;
      SendToRoom(*room, game_packets::MiniGameTieRequest(), &user);
      return;
    case MiniRoomAction::kMgrpTieResult:
      if (game->tie_asker != other) {
        break;
      }
      game->tie_asker.reset();
      if (accepted) {
        EndMiniGame(*room, MiniGameResult::kTie, other);
      } else {
        SendToRoom(*room, game_packets::MiniGameTieResult(), &user);
      }
      return;
    case MiniRoomAction::kMgrpRetreatRequest:
    case MiniRoomAction::kMgrpRetreatResult:
      if (omok != nullptr) {
        OnOmokRetreat(user, *room, *omok, slot, action, accepted, now);
        return;
      }
      break;
    default:
      break;
  }
  if (within_budget) {
    LogMiniGameRefusal(user, action);
  }
}

}  // namespace lonems::game::mini_room
