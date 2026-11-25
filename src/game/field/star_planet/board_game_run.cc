#include "game/field/star_planet/board_game_run.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/social/mini_room_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/mini_room/mini_room.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::field::star_planet {

namespace {

constexpr std::string_view kBoardGameEndTimer = "boardGameEnd";

}  // namespace

BoardGameRun::BoardGameRun(StarPlanetRunStart start,
                           const constants::MiniRoomType room_type,
                           const uint8_t min_seats)
    : StarPlanetRun(std::move(start)),
      type_(room_type),
      min_seats_(min_seats),
      rng_((uint64_t{std::random_device{}()} << 32U) | std::random_device{}()) {
}

std::optional<uint8_t> BoardGameRun::SeatOf(const uint32_t character_id) const {
  const auto found = std::ranges::find(seats_, character_id);
  if (found == seats_.end()) {
    return std::nullopt;
  }
  return static_cast<uint8_t>(found - seats_.begin());
}

bool BoardGameRun::seat_present(const uint8_t seat) const {
  if (seat >= seats_.size()) {
    return false;
  }
  return std::ranges::any_of(
      members(), [id = seats_[seat]](const StarPlanetRunMember& member) {
        return member.character_id == id && member.entered && !member.gone;
      });
}

void BoardGameRun::OnBoardGameRequest(FieldInstance& instance, user::User& user,
                                      const constants::MiniRoomAction action,
                                      net::InPacket& packet) {
  const std::optional<uint8_t> seat = SeatOf(user.character_id());
  if (!seat || room_sn_ == 0) {
    user.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
    return;
  }
  OnGameRequest(instance, *seat, action, packet);
}

void BoardGameRun::OnBoardGameLeave(FieldInstance& instance,
                                    user::User& user) const {
  if (finishing_) {
    return;
  }
  util::LogInfo("[StarPlanet] instance {}: {} left the board game",
                instance.id(), user.character_id());
  instance.ExitUser(user, FieldClock::now());
}

mini_room::MiniRoom* BoardGameRun::Room(const FieldInstance& instance) const {
  Field* field = instance.FindField(instance.entry_field_id());
  if (field == nullptr || room_sn_ == 0) {
    return nullptr;
  }
  return field->mini_room_pool().Find(room_sn_);
}

user::User* BoardGameRun::SeatUser(const FieldInstance& instance,
                                   const uint8_t seat) const {
  return seat < seats_.size() ? instance.FindUser(seats_[seat]) : nullptr;
}

void BoardGameRun::SendToSeat(const FieldInstance& instance, const uint8_t seat,
                              const net::OutPacket& packet) const {
  if (user::User* user = SeatUser(instance, seat)) {
    user->socket().SendPacket(packet);
  }
}

void BoardGameRun::SendToSeats(const FieldInstance& instance,
                               const net::OutPacket& packet,
                               const std::optional<uint8_t> except) const {
  const user::User* first = nullptr;
  size_t recipients = 0;
  for (size_t seat = 0; seat < seats_.size(); ++seat) {
    if (except && *except == seat) {
      continue;
    }
    user::User* user = SeatUser(instance, static_cast<uint8_t>(seat));
    if (user == nullptr) {
      continue;
    }
    user->socket().SendBroadcastPacket(packet);
    first = first == nullptr ? user : first;
    ++recipients;
  }
  if (first != nullptr) {
    first->socket().LogBroadcast(packet, recipients);
  }
}

void BoardGameRun::ExitSeat(FieldInstance& instance, const uint8_t seat) {
  if (user::User* user = SeatUser(instance, seat)) {
    instance.ExitUser(*user, FieldClock::now());
  }
}

void BoardGameRun::FinishBoardGame(FieldInstance& instance,
                                   const std::span<const int32_t> placements,
                                   const std::chrono::milliseconds show) {
  if (finishing_ || ended()) {
    return;
  }
  finishing_ = true;
  for (size_t seat = 0; seat < seats_.size() && seat < placements.size();
       ++seat) {
    if (placements[seat] > 0 && seat_present(static_cast<uint8_t>(seat))) {
      SetPlacement(seats_[seat], placements[seat], false);
    }
  }
  SettleResults(instance);
  instance.SetTimer(kBoardGameEndTimer, show, FieldClock::now());
}

void BoardGameRun::OnRunStart(FieldInstance& instance) {
  instance.SetTimeLimit(kBoardGameSafetyLimit, FieldClock::now());
}

void BoardGameRun::OnMemberEnter(FieldInstance& instance, user::User& user) {
  const StarPlanetRunMember* member = FindMember(user.character_id());
  if (room_sn_ != 0 || finishing_ || (member != nullptr && member->gone)) {
    util::LogInfo("[StarPlanet] instance {}: {} came after the room opened",
                  instance.id(), user.character_id());
    instance.ExitUser(user, FieldClock::now());
  }
}

void BoardGameRun::OnAllEntered(FieldInstance& instance) {
  std::vector<user::User*> users;
  users.reserve(members().size());
  for (const StarPlanetRunMember& member : members()) {
    if (!member.entered || member.gone) {
      continue;
    }
    if (user::User* user = instance.FindUser(member.character_id)) {
      users.push_back(user);
    }
  }
  Field* field = instance.FindField(instance.entry_field_id());
  if (field == nullptr || users.size() < min_seats_) {
    util::LogInfo("[StarPlanet] instance {}: {} seated, board game {} needs {}",
                  instance.id(), users.size(), std::to_underlying(type_),
                  min_seats_);
    AbortGame(instance);
    return;
  }
  const std::optional<ObjectId> sn =
      field->mini_room_pool().OpenBoardGame(type_, users, MakeRoomDetail());
  if (!sn) {
    AbortGame(instance);
    return;
  }
  room_sn_ = *sn;
  seats_.clear();
  for (const user::User* user : users) {
    seats_.push_back(user->character_id());
  }
  OnGameOpen(instance);
}

void BoardGameRun::OnMemberGone(FieldInstance& instance,
                                const uint32_t character_id) {
  const std::optional<uint8_t> seat = SeatOf(character_id);
  if (!seat || room_sn_ == 0 || finishing_) {
    return;
  }
  OnSeatGone(instance, *seat);
}

void BoardGameRun::OnGameTimer(FieldInstance& instance,
                               const std::string_view name) {
  if (name == kBoardGameEndTimer) {
    CloseRoom(instance);
    EndGame(instance);
    return;
  }
  if (!finishing_ && room_sn_ != 0) {
    OnBoardTimer(instance, name);
  }
}

void BoardGameRun::OnTimeLimit(FieldInstance& instance) {
  CloseRoom(instance);
  if (finishing_) {
    EndGame(instance);
    return;
  }
  AbortGame(instance);
}

void BoardGameRun::CloseRoom(const FieldInstance& instance) {
  if (room_sn_ == 0) {
    return;
  }
  if (Field* field = instance.FindField(instance.entry_field_id())) {
    field->mini_room_pool().CloseBoardGame(room_sn_);
  }
  room_sn_ = 0;
}

void BoardGameRun::AbortBoardGame(FieldInstance& instance) {
  CloseRoom(instance);
  AbortGame(instance);
}

BoardGameRun* BoardGameRunOf(const user::User& user) {
  return dynamic_cast<BoardGameRun*>(StarPlanetRunOf(user));
}

}  // namespace lonems::game::field::star_planet
