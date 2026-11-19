#include "game/mini_room/mini_games/mini_game.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>

namespace lonems::game::mini_room {

namespace {

constexpr std::array<std::pair<int, int>, 4> kOmokDirections = {
    {{1, 0}, {0, 1}, {1, 1}, {1, -1}}};
constexpr int kFiveInARow = 5;

}  // namespace

int OmokBoard::StoneAt(const int x, const int y) const {
  if (x < 0 || x >= constants::kOmokBoardSize || y < 0 ||
      y >= constants::kOmokBoardSize) {
    return -1;
  }
  return cells_[y * constants::kOmokBoardSize + x];
}

int OmokBoard::RunLength(const int x, const int y, const int dx, const int dy,
                         const uint8_t stone) const {
  int length = 0;
  while (length < kFiveInARow - 1 &&
         StoneAt(x + (length + 1) * dx, y + (length + 1) * dy) == stone) {
    ++length;
  }
  return length;
}

bool OmokBoard::OpenThree(const int x, const int y, const int dx, const int dy,
                          const uint8_t stone) const {
  constexpr int kInnerCells = 4;
  for (int offset = 1; offset <= kInnerCells; ++offset) {
    const int start_x = x - offset * dx;
    const int start_y = y - offset * dy;
    if (StoneAt(start_x, start_y) != 0 ||
        StoneAt(start_x + (kInnerCells + 1) * dx,
                start_y + (kInnerCells + 1) * dy) != 0) {
      continue;
    }
    int own = 0;
    int empty = 0;
    for (int step = 1; step <= kInnerCells; ++step) {
      const int cell = StoneAt(start_x + step * dx, start_y + step * dy);
      if (std::cmp_equal(cell, stone)) {
        ++own;
      } else if (cell == 0) {
        ++empty;
      }
    }
    if (own == 3 && empty == 1) {
      return true;
    }
  }
  return false;
}

OmokPlaceResult OmokBoard::Place(const uint8_t x, const uint8_t y,
                                 const uint8_t stone) {
  const int cell = StoneAt(x, y);
  if (cell < 0 || (stone != constants::kOmokFirstStone &&
                   stone != constants::kOmokSecondStone)) {
    return OmokPlaceResult::kOutOfBoard;
  }
  if (cell != 0) {
    return OmokPlaceResult::kOccupied;
  }
  const auto index = static_cast<uint8_t>(y * constants::kOmokBoardSize + x);
  cells_[index] = stone;
  bool five = false;
  int open_threes = 0;
  for (const auto& [dx, dy] : kOmokDirections) {
    if (1 + RunLength(x, y, dx, dy, stone) + RunLength(x, y, -dx, -dy, stone) >=
        kFiveInARow) {
      five = true;
      break;
    }
    if (OpenThree(x, y, dx, dy, stone)) {
      ++open_threes;
    }
  }
  if (!five && open_threes >= 2) {
    cells_[index] = 0;
    return OmokPlaceResult::kDoubleThree;
  }
  moves_[move_count_++] = index;
  if (five) {
    return OmokPlaceResult::kFive;
  }
  return move_count_ == kCells ? OmokPlaceResult::kFull
                               : OmokPlaceResult::kPlaced;
}

uint8_t OmokBoard::Retreat(const uint8_t count) {
  const auto removed =
      static_cast<uint8_t>(std::min<uint16_t>(count, move_count_));
  for (uint8_t i = 0; i < removed; ++i) {
    cells_[moves_[--move_count_]] = 0;
  }
  return removed;
}

uint8_t OmokBoard::last_stone() const {
  return move_count_ > 0 ? cells_[moves_[move_count_ - 1]] : 0;
}

uint16_t OmokBoard::stone_count(const uint8_t stone) const {
  return static_cast<uint16_t>(std::ranges::count(cells_, stone));
}

void OmokBoard::Clear() {
  cells_.fill(0);
  move_count_ = 0;
}

}  // namespace lonems::game::mini_room
