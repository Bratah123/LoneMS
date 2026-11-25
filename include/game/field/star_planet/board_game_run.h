#ifndef LONEMS_GAME_FIELD_STAR_PLANET_BOARD_GAME_RUN_H_
#define LONEMS_GAME_FIELD_STAR_PLANET_BOARD_GAME_RUN_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "game/constants/social/mini_room_constants.h"
#include "game/field/field_instance.h"
#include "game/field/object_slots.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/mini_room/mini_room.h"
#include "net/packet.h"
#include "util/rng.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field::star_planet {

// The longest a board game instance may stay open, whatever its game does
inline constexpr std::chrono::minutes kBoardGameSafetyLimit{20};

// Server-only. A Star Planet game in a mini room the server opens and seats
class BoardGameRun : public StarPlanetRun {
 public:
  // min_seats: fewer players present when the room opens end the run
  BoardGameRun(StarPlanetRunStart start, constants::MiniRoomType room_type,
               uint8_t min_seats);

  [[nodiscard]] constants::MiniRoomType room_type() const { return type_; }
  [[nodiscard]] ObjectId room_sn() const { return room_sn_; }
  // Character ids by seat, which is the mini room slot
  [[nodiscard]] std::span<const uint32_t> seats() const { return seats_; }
  [[nodiscard]] std::optional<uint8_t> SeatOf(uint32_t character_id) const;
  // Seated, entered and not gone
  [[nodiscard]] bool seat_present(uint8_t seat) const;

  // A CP 321 board action of a seated user, read after the action byte
  void OnBoardGameRequest(FieldInstance& instance, user::User& user,
                          constants::MiniRoomAction action,
                          net::InPacket& packet);
  // CP 321/28: the seat forfeits and leaves the arena
  void OnBoardGameLeave(FieldInstance& instance, user::User& user) const;

 protected:
  // The game's room state, the MiniRoomDetail the room opens with
  [[nodiscard]] virtual mini_room::MiniRoomDetail MakeRoomDetail() const = 0;
  // Every seat got its EnterResult
  virtual void OnGameOpen(FieldInstance& instance) = 0;
  virtual void OnGameRequest(FieldInstance& instance, uint8_t seat,
                             constants::MiniRoomAction action,
                             net::InPacket& packet) = 0;
  // The seat left before the end. A ranked forfeit is already recorded
  virtual void OnSeatGone(FieldInstance& instance, uint8_t seat) = 0;
  virtual void OnBoardTimer(FieldInstance& instance, std::string_view name) = 0;

  // The open room of the arena, else null. Never kept across calls
  [[nodiscard]] mini_room::MiniRoom* Room(const FieldInstance& instance) const;
  [[nodiscard]] user::User* SeatUser(const FieldInstance& instance,
                                     uint8_t seat) const;
  void SendToSeat(const FieldInstance& instance, uint8_t seat,
                  const net::OutPacket& packet) const;
  void SendToSeats(const FieldInstance& instance, const net::OutPacket& packet,
                   std::optional<uint8_t> except = std::nullopt) const;
  // Removes the seat's user from the arena: its forfeit and OnSeatGone follow
  void ExitSeat(FieldInstance& instance, uint8_t seat);
  // Placements by seat, 0 keeps a forfeit. The run ends once show passed
  void FinishBoardGame(FieldInstance& instance,
                       std::span<const int32_t> placements,
                       std::chrono::milliseconds show);
  [[nodiscard]] bool finishing() const { return finishing_; }
  // Closes the room and ends with nothing recorded
  void AbortBoardGame(FieldInstance& instance);
  [[nodiscard]] util::Rng& rng() { return rng_; }

  void OnRunStart(FieldInstance& instance) final;
  void OnMemberEnter(FieldInstance& instance, user::User& user) final;
  void OnAllEntered(FieldInstance& instance) final;
  void OnMemberGone(FieldInstance& instance, uint32_t character_id) final;
  void OnGameTimer(FieldInstance& instance, std::string_view name) final;
  void OnTimeLimit(FieldInstance& instance) final;

 private:
  // Takes every seat out of the room with no packet
  void CloseRoom(const FieldInstance& instance);

  constants::MiniRoomType type_;
  uint8_t min_seats_;
  util::Rng rng_;
  std::vector<uint32_t> seats_;
  ObjectId room_sn_ = 0;
  bool finishing_ = false;
};

// The open board game run of the user's field, else null
[[nodiscard]] BoardGameRun* BoardGameRunOf(const user::User& user);

}  // namespace lonems::game::field::star_planet

#endif  // LONEMS_GAME_FIELD_STAR_PLANET_BOARD_GAME_RUN_H_
