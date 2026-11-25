#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/constants/social/mini_room_constants.h"
#include "game/field/field.h"
#include "game/field/object_slots.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/mini_room/mini_room.h"
#include "net/packets/mini_room/board_game_packet.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::mini_room {

std::optional<field::ObjectId> MiniRoomPool::OpenBoardGame(
    const MiniRoomType type, const std::span<user::User* const> users,
    MiniRoomDetail detail) {
  if (users.empty() || users.size() > constants::kShopMaxUsers) {
    return std::nullopt;
  }
  for (const user::User* user : users) {
    if (user->field() != &field_ ||
        user->state() != user::UserState::kInField ||
        user->mini_room().mini_room_sn() != 0) {
      util::LogWarn("[MiniRoom] board game {} refused: {} is not free",
                    std::to_underlying(type), user->character_id());
      return std::nullopt;
    }
  }
  const field::ObjectId sn = rooms_.Insert(
      MiniRoom(type, static_cast<uint8_t>(users.size()), std::move(detail)));
  MiniRoom& room = *rooms_.Find(sn);
  room.set_sn(sn);
  std::array<const user::User*, constants::kShopMaxUsers> seated{};
  for (size_t slot = 0; slot < users.size(); ++slot) {
    room.SetUser(static_cast<uint8_t>(slot), users[slot]->character_id());
    users[slot]->mini_room().set_mini_room_sn(sn);
    seated[slot] = users[slot];
  }
  const std::span<const user::User* const> view =
      std::span(seated).first(users.size());
  for (size_t slot = 0; slot < users.size(); ++slot) {
    users[slot]->socket().SendPacket(
        net::packets::board_game::BoardGameEnterResult(
            type, static_cast<uint8_t>(slot), view));
  }
  util::LogInfo("[MiniRoom] board game {} room {} opened for {}",
                std::to_underlying(type), sn, users.size());
  return sn;
}

void MiniRoomPool::CloseBoardGame(const field::ObjectId sn) {
  MiniRoom* room = rooms_.Find(sn);
  if (room == nullptr || !room->IsBoardGame()) {
    return;
  }
  for (uint8_t slot = 0; slot < room->max_users(); ++slot) {
    if (user::User* user = UserAt(*room, slot);
        user != nullptr && user->mini_room().mini_room_sn() == sn) {
      user->mini_room().set_mini_room_sn(0);
    }
    room->SetUser(slot, 0);
  }
  rooms_.Erase(sn);
}

void MiniRoomPool::LeaveBoardGame(MiniRoom& room, const uint8_t slot,
                                  user::User& user) {
  room.SetUser(slot, 0);
  user.mini_room().set_mini_room_sn(0);
  if (room.user_count() == 0) {
    rooms_.Erase(room.sn());
  }
}

}  // namespace lonems::game::mini_room
