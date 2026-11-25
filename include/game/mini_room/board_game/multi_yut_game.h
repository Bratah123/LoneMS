#ifndef LONEMS_GAME_MINI_ROOM_BOARD_GAME_MULTI_YUT_GAME_H_
#define LONEMS_GAME_MINI_ROOM_BOARD_GAME_MULTI_YUT_GAME_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "util/rng.h"

namespace lonems::game::mini_room {

// CMultiYutGameDlg::Dice 0xB40270 animation cases, 255 on the wire is -1
enum class YutThrow : int8_t {
  kBackDo = -1,
  kNak = 0,
  kDo = 1,
  kGae = 2,
  kGeol = 3,
  kYut = 4,
  kMo = 5,
};

// CMultiYutGameDlg::StartState 0xB3DCA0, m_eState 1 to 10, KMST names
enum class MultiYutState : uint8_t {
  kInit = 1,
  kCanDice = 2,
  kCanDiceAndCanSelectPiece = 3,
  kDuringDice = 4,
  kCanSelectPiece = 5,
  kCanChoosePosition = 6,
  kDuringPieceMove = 7,
  kWaitOppTurn = 8,
  kWaitAuto = 9,
  kResult = 10,
};

// CMultiYutGameDlg::OnResult 0xB3E620, KMST E_BG_RESULT_TYPE
enum class MultiYutResult : uint8_t {
  kLose = 0,
  kWin = 1,
  kDraw = 2,
  kLazy = 3,
};

// CMultiYutGameDlg::OnLeave 0xB3E9A0: the info string each reason shows
enum class MultiYutLeaveNotice : uint8_t {
  kFailMsg2 = 0,
  kFailMsg3 = 1,
  kFailMsg1 = 2,
};

// CMultiYutGameDlg::OnUserStart 0xB45BF0 creates pieces 0 to 3 per side
inline constexpr uint8_t kMultiYutPieces = 4;
inline constexpr uint8_t kMultiYutSeats = 2;
// OnPieceMoveEnd 0xB43B60 returns a caught piece to node 0, the standby
inline constexpr uint8_t kYutStandbyNode = 0;
// CreateNodes 0xB47D60 builds nodes 0 to 31, OnSelectedPiece indexes them
inline constexpr size_t kYutNodeCount = 32;
// CreateNodes 0xB47D60 node 20 is the centre (Pos20)
inline constexpr uint8_t kYutCenterNode = 20;
// CreateNodes 0xB47D60 puts node 30 on the centre: entered from 25 and 26
inline constexpr uint8_t kYutCenterFromTopLeftNode = 30;
// CMultiYutGameDlg::OnSelectedPiece 0xB43560: node 31 enables the Goal button
inline constexpr uint8_t kYutGoalNode = 31;
// DecodeChosePositionPacket 0xB43840: 255 is no caught and no joined piece
inline constexpr uint8_t kYutNoPiece = 0xFF;
inline constexpr uint8_t kYutNoNode = 0xFF;
// The client's gauge length, sent in 119, 122 and 131
inline constexpr std::chrono::seconds kYutTurnTime{15};
// The client's gauge runs out first, the server's timer a little later
inline constexpr std::chrono::milliseconds kYutTimerGrace{2000};
// How long a throw or move animation may take before the server goes on
inline constexpr std::chrono::milliseconds kYutAnimationTimeout{8000};
// Turns in a row that ran out before the player is removed with the penalty
inline constexpr uint8_t kYutMaxIdleTurns = 3;
// After this the player with more pieces home wins, equal is a draw
inline constexpr std::chrono::minutes kYutTimeLimit{15};
// How long the win, lose or draw effect shows before the exit warp
inline constexpr std::chrono::milliseconds kYutResultTime{3000};
// Throws a turn may hold or still owe, so yut and mo chains stay bounded
inline constexpr uint8_t kYutMaxHeldThrows = 16;

struct YutThrowOdds {
  YutThrow thrown = YutThrow::kNak;
  int32_t weight = 0;
};

// Four sticks half flat, one marked for back-do. Nak takes 2 of do's 12
inline constexpr std::array<YutThrowOdds, 7> kYutThrowOdds{{
    {.thrown = YutThrow::kNak, .weight = 2},
    {.thrown = YutThrow::kBackDo, .weight = 4},
    {.thrown = YutThrow::kDo, .weight = 10},
    {.thrown = YutThrow::kGae, .weight = 24},
    {.thrown = YutThrow::kGeol, .weight = 16},
    {.thrown = YutThrow::kYut, .weight = 4},
    {.thrown = YutThrow::kMo, .weight = 4},
}};

struct MultiYutPiece {
  uint8_t node = kYutStandbyNode;
  // The node the last forward step came from, back-do returns there
  uint8_t prev = kYutNoNode;
  // The stack leader carrying this piece, kYutNoPiece for a leader
  uint8_t leader = kYutNoPiece;

  [[nodiscard]] bool finished() const { return node == kYutGoalNode; }
  [[nodiscard]] bool on_board() const {
    return node != kYutStandbyNode && node != kYutGoalNode;
  }
  [[nodiscard]] bool is_leader() const { return leader == kYutNoPiece; }
};

struct MultiYutSeat {
  std::array<MultiYutPiece, kMultiYutPieces> pieces{};
  uint8_t idle_turns = 0;
  // A 131 or 132 went out and this client has not reported its walk end
  bool move_end_pending = false;

  [[nodiscard]] uint8_t finished_count() const;
};

enum class MultiYutPhase : uint8_t {
  kOpening,
  // The current seat throws or picks a piece
  kTurn,
  // A piece is selected and its targets were sent
  kChoosing,
  // 131 went out, the mover's walk end is awaited
  kMoving,
  // A void throw: the turn passes after the thrower's 88
  kDiceEnd,
  // An automatic throw: the next automatic step follows the thrower's 87
  kDiceAuto,
  kEnded,
};

// One throw-result button of 129: the throw and the node it reaches
struct MultiYutTarget {
  YutThrow thrown = YutThrow::kNak;
  uint8_t node = kYutStandbyNode;
};

// A planned move: the walk ends at target, turning once at junction
struct YutMove {
  uint8_t target = kYutStandbyNode;
  uint8_t junction = kYutNoNode;
  uint8_t prev = kYutNoNode;
};

struct YutMoveResult {
  uint8_t caught = kYutNoPiece;
  uint8_t joined = kYutNoPiece;
};

// CMultiYutGameDlg (type 10) board state. The run sends every packet
struct MultiYutGameRoom {
  std::array<MultiYutSeat, kMultiYutSeats> seats{};
  uint8_t seat_count = 0;
  MultiYutPhase phase = MultiYutPhase::kOpening;
  uint8_t current = 0;
  // Throws the current seat may still take: yut, mo and captures add one
  uint8_t throws_owed = 0;
  // Thrown results not moved yet, nak excluded
  std::array<YutThrow, kYutMaxHeldThrows> held{};
  uint8_t held_count = 0;
  uint8_t selected = kYutNoPiece;
  // The turn ran out: the server plays the rest of it
  bool auto_play = false;

  [[nodiscard]] std::span<const YutThrow> held_throws() const {
    return std::span(held).first(held_count);
  }
};

[[nodiscard]] YutThrow RollYutThrow(util::Rng& rng);
[[nodiscard]] bool GrantsYutThrow(YutThrow thrown);
// Where the leader goes with the throw, nullopt when it cannot move
[[nodiscard]] std::optional<YutMove> PlanYutMove(const MultiYutPiece& piece,
                                                 YutThrow thrown);
// One target per distinct held throw, at most out.size()
[[nodiscard]] size_t YutTargets(const MultiYutGameRoom& room, uint8_t seat,
                                uint8_t piece, std::span<MultiYutTarget> out);
// The held throw that moves the piece to node, the smallest for the goal
[[nodiscard]] std::optional<YutThrow> YutThrowTo(const MultiYutGameRoom& room,
                                                 uint8_t seat, uint8_t piece,
                                                 uint8_t node);
[[nodiscard]] bool CanMoveYut(const MultiYutGameRoom& room, uint8_t seat);
void HoldYutThrow(MultiYutGameRoom& room, YutThrow thrown);
void SpendYutThrow(MultiYutGameRoom& room, YutThrow thrown);
// Moves the leader and its stack, catching or joining at the target
YutMoveResult ApplyYutMove(MultiYutGameRoom& room, uint8_t seat, uint8_t piece,
                           const YutMove& move);

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_BOARD_GAME_MULTI_YUT_GAME_H_
