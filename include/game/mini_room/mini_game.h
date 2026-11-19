#ifndef LONEMS_GAME_MINI_ROOM_MINI_GAME_H_
#define LONEMS_GAME_MINI_ROOM_MINI_GAME_H_

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>

#include "game/constants/mini_room_constants.h"

namespace lonems::game::mini_room {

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

enum class OmokPhase : uint8_t { kPreparing, kOpen, kReady, kPlaying };

struct OmokRoom {
  OmokPhase phase = OmokPhase::kPreparing;
  uint8_t next_first = constants::kOmokFirstMoverOfFirstGame;
  OmokBoard board;
  uint8_t turn = 0;
  std::array<uint8_t, constants::kMiniGameMaxUsers> stone{};
  std::array<bool, constants::kMiniGameMaxUsers> retreat_used{};
  std::array<bool, constants::kMiniGameMaxUsers> leave_booked{};
  std::array<bool, constants::kMiniGameMaxUsers> tie_asked{};
  std::optional<uint8_t> tie_asker;
  std::optional<uint8_t> retreat_asker;
  std::array<bool, constants::kMiniGameMaxUsers> cancelled_tie_reply{};
  std::array<bool, constants::kMiniGameMaxUsers> cancelled_retreat_reply{};
  std::chrono::steady_clock::time_point turn_started;

  [[nodiscard]] bool game_on() const { return phase == OmokPhase::kPlaying; }
  [[nodiscard]] bool open() const { return phase != OmokPhase::kPreparing; }
};

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_MINI_GAME_H_
