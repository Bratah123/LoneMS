#ifndef LONEMS_GAME_MINI_ROOM_MINI_GAMES_MINI_GAME_H_
#define LONEMS_GAME_MINI_ROOM_MINI_GAMES_MINI_GAME_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/constants/social/mini_room_constants.h"

namespace lonems::util {
class Rng;
}  // namespace lonems::util

namespace lonems::game::mini_room {

struct MiniGameCreateRequest {
  std::string_view title;
  std::string_view password;
  uint16_t position;
  uint8_t spec;
};

enum class MiniGameOutcome : uint8_t { kWin, kDraw, kLose };

enum class OmokPlaceResult : uint8_t {
  kPlaced,
  kFive,
  kFull,
  kOccupied,
  kOutOfBoard,
  kDoubleThree
};

class OmokBoard {
 public:
  [[nodiscard]] OmokPlaceResult Place(uint8_t x, uint8_t y, uint8_t stone);
  [[nodiscard]] uint8_t Retreat(uint8_t count);
  [[nodiscard]] uint8_t last_stone() const;
  [[nodiscard]] uint16_t stone_count(uint8_t stone) const;
  [[nodiscard]] uint16_t move_count() const { return move_count_; }
  void Clear();

 private:
  [[nodiscard]] int StoneAt(int x, int y) const;
  [[nodiscard]] int RunLength(int x, int y, int dx, int dy,
                              uint8_t stone) const;
  [[nodiscard]] bool OpenThree(int x, int y, int dx, int dy,
                               uint8_t stone) const;

  static constexpr int kCells =
      constants::kOmokBoardSize * constants::kOmokBoardSize;
  std::array<uint8_t, kCells> cells_{};
  std::array<uint8_t, kCells> moves_{};
  uint16_t move_count_ = 0;
};

enum class MiniGamePhase : uint8_t { kPreparing, kOpen, kReady, kPlaying };

[[nodiscard]] constexpr uint8_t OtherMiniGameSlot(const uint8_t slot) {
  return 1 - slot;
}

struct MiniGameRoom {
  MiniGamePhase phase = MiniGamePhase::kPreparing;
  uint8_t next_first = constants::kMiniGameFirstMover;
  uint8_t turn = 0;
  std::array<bool, constants::kMiniGameMaxUsers> leave_booked{};
  std::array<bool, constants::kMiniGameMaxUsers> tie_asked{};
  std::optional<uint8_t> tie_asker;
  std::array<bool, constants::kMiniGameMaxUsers> cancelled_tie_reply{};

  [[nodiscard]] bool game_on() const {
    return phase == MiniGamePhase::kPlaying;
  }
  [[nodiscard]] bool open() const { return phase != MiniGamePhase::kPreparing; }
};

struct OmokRoom : MiniGameRoom {
  OmokBoard board;
  std::array<uint8_t, constants::kMiniGameMaxUsers> stone{};
  std::array<bool, constants::kMiniGameMaxUsers> retreat_used{};
  std::optional<uint8_t> retreat_asker;
  std::array<bool, constants::kMiniGameMaxUsers> cancelled_retreat_reply{};
  std::chrono::steady_clock::time_point turn_started;
};

enum class MemoryCardResult : uint8_t { kMiss, kMatch };

struct MemoryGameBoard {
  std::array<int32_t, constants::kMemoryCardCounts.back()> faces{};
  uint32_t matched = 0;
  std::array<uint8_t, constants::kMiniGameMaxUsers> score{};
  [[nodiscard]] std::span<const int32_t> Deal(uint8_t count, util::Rng& rng);
  [[nodiscard]] bool Available(uint8_t position, uint8_t count) const;
  [[nodiscard]] MemoryCardResult ResolvePair(uint8_t first, uint8_t second,
                                             uint8_t slot);
};

enum class MemoryPickPhase : uint8_t { kDisplaying, kFirst, kSecond };

struct MemoryGameRoom : MiniGameRoom {
  MemoryGameBoard board;
  std::optional<uint8_t> first_position;
  std::chrono::steady_clock::time_point deadline;
  [[nodiscard]] MemoryPickPhase PickPhase(
      std::chrono::steady_clock::time_point now) const;
};

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_MINI_GAMES_MINI_GAME_H_
