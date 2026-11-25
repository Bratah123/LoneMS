#include "game/mini_room/board_game/multi_yut_game.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/social/mini_room_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field_instance.h"
#include "game/field/star_planet/board_game_run.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/mini_room/mini_room.h"
#include "net/packet.h"
#include "net/packets/mini_room/board_game_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "util/log.h"
#include "util/rng.h"

namespace lonems::game::mini_room {

namespace {

// The node a step passing through each node reaches, by node index
constexpr std::array<uint8_t, kYutNodeCount> kYutPassNext{
    1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13, 14, 15, 16,
    17, 18, 19, 29, 23, 22, 20, 24, 15, 26, 30, 28, 29, 31, 27, 31};

struct YutShortcut {
  uint8_t from = 0;
  uint8_t next = 0;
};

// A move starting on the top corners or the centre takes the diagonal
constexpr std::array<YutShortcut, 3> kYutShortcuts{{
    {.from = 5, .next = 21},
    {.from = 10, .next = 25},
    {.from = 20, .next = 27},
}};

// Back-do's node when the piece's last forward step is not known
constexpr std::array<uint8_t, kYutNodeCount> kYutBackNode{
    kYutNoNode, 29, 1,  2,  3,  4,  5,  6,  7,  8,         9,
    10,         11, 12, 13, 14, 15, 16, 17, 18, 22,        5,
    21,         20, 23, 10, 25, 20, 27, 19, 26, kYutNoNode};

// The corners where a walk passing through turns: 131 names the junction
constexpr std::array<uint8_t, 3> kYutTurnNodes{5, 10, 15};

constexpr int32_t kYutThrowOddsTotal = [] {
  int32_t total = 0;
  for (const YutThrowOdds& odds : kYutThrowOdds) {
    total += odds.weight;
  }
  return total;
}();

uint8_t YutStartNext(const uint8_t node) {
  for (const YutShortcut& shortcut : kYutShortcuts) {
    if (shortcut.from == node) {
      return shortcut.next;
    }
  }
  return kYutPassNext[node];
}

// Nodes 20 and 30 are one place on the board
uint8_t YutSpot(const uint8_t node) {
  return node == kYutCenterFromTopLeftNode ? kYutCenterNode : node;
}

std::optional<uint8_t> YutLeaderAt(const MultiYutSeat& seat, const uint8_t spot,
                                   const uint8_t except) {
  for (uint8_t index = 0; index < kMultiYutPieces; ++index) {
    const MultiYutPiece& piece = seat.pieces[index];
    if (index != except && piece.is_leader() && piece.on_board() &&
        YutSpot(piece.node) == spot) {
      return index;
    }
  }
  return std::nullopt;
}

}  // namespace

uint8_t MultiYutSeat::finished_count() const {
  return static_cast<uint8_t>(std::ranges::count_if(
      pieces, [](const MultiYutPiece& piece) { return piece.finished(); }));
}

YutThrow RollYutThrow(util::Rng& rng) {
  int32_t roll = rng.NextInt(1, kYutThrowOddsTotal);
  for (const YutThrowOdds& odds : kYutThrowOdds) {
    if (roll <= odds.weight) {
      return odds.thrown;
    }
    roll -= odds.weight;
  }
  return YutThrow::kNak;
}

bool GrantsYutThrow(const YutThrow thrown) {
  return thrown == YutThrow::kYut || thrown == YutThrow::kMo;
}

std::optional<YutMove> PlanYutMove(const MultiYutPiece& piece,
                                   const YutThrow thrown) {
  if (!piece.is_leader() || piece.finished() || piece.node >= kYutNodeCount ||
      thrown == YutThrow::kNak) {
    return std::nullopt;
  }
  if (thrown == YutThrow::kBackDo) {
    if (!piece.on_board()) {
      return std::nullopt;
    }
    const uint8_t back =
        piece.prev != kYutNoNode ? piece.prev : kYutBackNode[piece.node];
    if (back == kYutNoNode) {
      return std::nullopt;
    }
    return YutMove{.target = back};
  }
  YutMove move;
  uint8_t node = piece.node;
  const int8_t steps = std::to_underlying(thrown);
  for (int8_t step = 0; step < steps && node != kYutGoalNode; ++step) {
    if (step > 0 && std::ranges::contains(kYutTurnNodes, node)) {
      move.junction = node;
    }
    move.prev = node == kYutStandbyNode ? kYutNoNode : node;
    node = step == 0 ? YutStartNext(node) : kYutPassNext[node];
  }
  move.target = node;
  return move;
}

size_t YutTargets(const MultiYutGameRoom& room, const uint8_t seat,
                  const uint8_t piece, const std::span<MultiYutTarget> out) {
  if (seat >= kMultiYutSeats || piece >= kMultiYutPieces) {
    return 0;
  }
  const MultiYutPiece& moving = room.seats[seat].pieces[piece];
  size_t count = 0;
  for (const YutThrow thrown : room.held_throws()) {
    const bool listed = std::ranges::contains(out.first(count), thrown,
                                              &MultiYutTarget::thrown);
    if (count >= out.size() || listed) {
      continue;
    }
    if (const std::optional<YutMove> move = PlanYutMove(moving, thrown)) {
      out[count++] = {.thrown = thrown, .node = move->target};
    }
  }
  return count;
}

std::optional<YutThrow> YutThrowTo(const MultiYutGameRoom& room,
                                   const uint8_t seat, const uint8_t piece,
                                   const uint8_t node) {
  if (seat >= kMultiYutSeats || piece >= kMultiYutPieces) {
    return std::nullopt;
  }
  const MultiYutPiece& moving = room.seats[seat].pieces[piece];
  std::optional<YutThrow> best;
  for (const YutThrow thrown : room.held_throws()) {
    const std::optional<YutMove> move = PlanYutMove(moving, thrown);
    if (move && move->target == node &&
        (!best || std::to_underlying(thrown) < std::to_underlying(*best))) {
      best = thrown;
    }
  }
  return best;
}

bool CanMoveYut(const MultiYutGameRoom& room, const uint8_t seat) {
  if (seat >= kMultiYutSeats) {
    return false;
  }
  return std::ranges::any_of(
      room.seats[seat].pieces, [&room](const MultiYutPiece& piece) {
        return std::ranges::any_of(
            room.held_throws(), [&piece](const YutThrow thrown) {
              return PlanYutMove(piece, thrown).has_value();
            });
      });
}

void HoldYutThrow(MultiYutGameRoom& room, const YutThrow thrown) {
  if (thrown != YutThrow::kNak && room.held_count < kYutMaxHeldThrows) {
    room.held[room.held_count++] = thrown;
  }
}

void SpendYutThrow(MultiYutGameRoom& room, const YutThrow thrown) {
  const auto held = std::span(room.held).first(room.held_count);
  const auto found = std::ranges::find(held, thrown);
  if (found == held.end()) {
    return;
  }
  std::shift_left(found, held.end(), 1);
  --room.held_count;
}

YutMoveResult ApplyYutMove(MultiYutGameRoom& room, const uint8_t seat,
                           const uint8_t piece, const YutMove& move) {
  YutMoveResult result;
  if (seat >= kMultiYutSeats || piece >= kMultiYutPieces) {
    return result;
  }
  std::array<MultiYutPiece, kMultiYutPieces>& own = room.seats[seat].pieces;
  own[piece].prev = move.prev;
  for (uint8_t index = 0; index < kMultiYutPieces; ++index) {
    if (index == piece || own[index].leader == piece) {
      own[index].node = move.target;
    }
  }
  if (move.target == kYutGoalNode) {
    return result;
  }
  const uint8_t spot = YutSpot(move.target);
  MultiYutSeat& rival = room.seats[seat == 0 ? 1 : 0];
  if (const std::optional<uint8_t> caught =
          YutLeaderAt(rival, spot, kYutNoPiece)) {
    result.caught = *caught;
    for (uint8_t index = 0; index < kMultiYutPieces; ++index) {
      MultiYutPiece& other = rival.pieces[index];
      if (index == *caught || other.leader == *caught) {
        other = MultiYutPiece{};
      }
    }
    return result;
  }
  if (const std::optional<uint8_t> joined =
          YutLeaderAt(room.seats[seat], spot, piece)) {
    result.joined = *joined;
    for (uint8_t index = 0; index < kMultiYutPieces; ++index) {
      if (index == *joined || own[index].leader == *joined) {
        own[index].leader = piece;
        own[index].node = move.target;
      }
    }
  }
  return result;
}

}  // namespace lonems::game::mini_room

namespace lonems::game::field::star_planet {

namespace {

namespace yut_packets = net::packets::board_game;
using mini_room::MultiYutGameRoom;
using mini_room::MultiYutPhase;
using mini_room::MultiYutState;
using mini_room::YutThrow;
using YutAction = constants::MiniRoomAction;

constexpr std::string_view kMultiYutTurnTimer = "multiYutTurn";
constexpr std::string_view kMultiYutWaitTimer = "multiYutWait";
constexpr std::string_view kMultiYutTimeUpTimer = "multiYutTimeUp";
constexpr auto kMultiYutTurnSeconds =
    static_cast<int32_t>(mini_room::kYutTurnTime.count());
// Distinct throw values: back-do and do to mo
constexpr size_t kMultiYutMaxTargets = 6;

uint8_t OtherYutSeat(const uint8_t seat) { return seat == 0 ? 1 : 0; }

// CMultiYutGameDlg, Star Planet game 3
class MultiYutGameRun final : public BoardGameRun {
 public:
  explicit MultiYutGameRun(StarPlanetRunStart start)
      : BoardGameRun(std::move(start), constants::MiniRoomType::kMultiYutGame,
                     mini_room::kMultiYutSeats) {}

 protected:
  [[nodiscard]] mini_room::MiniRoomDetail MakeRoomDetail() const override {
    return MultiYutGameRoom{};
  }
  void OnGameOpen(FieldInstance& instance) override;
  void OnGameRequest(FieldInstance& instance, uint8_t seat, YutAction action,
                     net::InPacket& packet) override;
  void OnSeatGone(FieldInstance& instance, uint8_t seat) override;
  void OnBoardTimer(FieldInstance& instance, std::string_view name) override;

 private:
  [[nodiscard]] MultiYutGameRoom* Table(const FieldInstance& instance) const;
  // The state the seat's client should be in now
  [[nodiscard]] static MultiYutState ClientState(const MultiYutGameRoom& table,
                                                 uint8_t seat);
  // 138 puts the client back into the server's state, the refusal answer
  void SendClientState(const FieldInstance& instance, uint8_t seat) const;
  void OnThrowRequest(FieldInstance& instance, uint8_t seat);
  void Throw(FieldInstance& instance);
  void OnSelectPiece(FieldInstance& instance, uint8_t seat, uint8_t piece);
  void SendTargets(const FieldInstance& instance, uint8_t seat) const;
  void OnChoosePosition(FieldInstance& instance, uint8_t seat, uint8_t node);
  void OnReSelect(const FieldInstance& instance, uint8_t seat) const;
  void OnFinishMovePiece(FieldInstance& instance, uint8_t seat);
  void OnFinishDice(FieldInstance& instance, uint8_t seat, bool automatic);
  void Move(FieldInstance& instance, uint8_t piece, YutThrow thrown);
  void FinishMove(FieldInstance& instance);
  // The rest of a turn that ran out: throw, else move, else pass
  void AutoStep(FieldInstance& instance);
  void PassTurn(FieldInstance& instance);
  void OnTurnTimeOut(FieldInstance& instance);
  // No winner is a draw
  void Finish(FieldInstance& instance, std::optional<uint8_t> winner);
};

MultiYutGameRoom* MultiYutGameRun::Table(const FieldInstance& instance) const {
  mini_room::MiniRoom* room = Room(instance);
  return room != nullptr ? room->multi_yut_game() : nullptr;
}

MultiYutState MultiYutGameRun::ClientState(const MultiYutGameRoom& table,
                                           const uint8_t seat) {
  switch (table.phase) {
    case MultiYutPhase::kOpening:
      return MultiYutState::kInit;
    case MultiYutPhase::kEnded:
      return MultiYutState::kResult;
    default:
      break;
  }
  if (seat != table.current) {
    return MultiYutState::kWaitOppTurn;
  }
  switch (table.phase) {
    case MultiYutPhase::kTurn: {
      const bool can_move = mini_room::CanMoveYut(table, seat);
      if (table.throws_owed > 0) {
        return can_move ? MultiYutState::kCanDiceAndCanSelectPiece
                        : MultiYutState::kCanDice;
      }
      return can_move ? MultiYutState::kCanSelectPiece
                      : MultiYutState::kWaitOppTurn;
    }
    case MultiYutPhase::kChoosing:
      return MultiYutState::kCanChoosePosition;
    case MultiYutPhase::kMoving:
      return MultiYutState::kDuringPieceMove;
    case MultiYutPhase::kDiceAuto:
      return MultiYutState::kWaitAuto;
    default:
      return MultiYutState::kWaitOppTurn;
  }
}

void MultiYutGameRun::SendClientState(const FieldInstance& instance,
                                      const uint8_t seat) const {
  const MultiYutGameRoom* table = Table(instance);
  if (table == nullptr) {
    return;
  }
  SendToSeat(instance, seat,
             yut_packets::MultiYutReSelect(ClientState(*table, seat)));
}

void MultiYutGameRun::OnGameOpen(FieldInstance& instance) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || seats().size() != mini_room::kMultiYutSeats) {
    AbortBoardGame(instance);
    return;
  }
  table->seat_count = mini_room::kMultiYutSeats;
  table->current =
      static_cast<uint8_t>(rng().NextInt(0, mini_room::kMultiYutSeats - 1));
  table->phase = MultiYutPhase::kTurn;
  table->throws_owed = 1;
  for (uint8_t seat = 0; seat < table->seat_count; ++seat) {
    SendToSeat(instance, seat,
               yut_packets::MultiYutUserStart(seat == table->current
                                                  ? MultiYutState::kCanDice
                                                  : MultiYutState::kWaitOppTurn,
                                              kMultiYutTurnSeconds));
  }
  const FieldClock::time_point now = FieldClock::now();
  instance.SetTimer(kMultiYutTimeUpTimer, mini_room::kYutTimeLimit, now);
  instance.SetTimer(kMultiYutTurnTimer,
                    mini_room::kYutTurnTime + mini_room::kYutTimerGrace, now);
  util::LogInfo("[StarPlanet] instance {} Yut started, {} throws first",
                instance.id(), seats()[table->current]);
}

void MultiYutGameRun::OnGameRequest(FieldInstance& instance, const uint8_t seat,
                                    const YutAction action,
                                    net::InPacket& packet) {
  const MultiYutGameRoom* table = Table(instance);
  const bool auto_turn =
      table != nullptr && table->auto_play && table->current == seat;
  switch (action) {
    case YutAction::kBgInitReq:
      return;
    case YutAction::kBgDiceReq:
    case YutAction::kMygSelectPieceReq:
    case YutAction::kMygChoosePositionReq:
    case YutAction::kMygReSelectReq:
      if (auto_turn) {
        return;
      }
      break;
    default:
      break;
  }
  switch (action) {
    case YutAction::kBgDiceReq:
      OnThrowRequest(instance, seat);
      return;
    case YutAction::kMygSelectPieceReq: {
      const uint8_t piece = packet.Decode1();
      OnSelectPiece(instance, seat,
                    packet.failed() ? mini_room::kYutNoPiece : piece);
      return;
    }
    case YutAction::kMygChoosePositionReq: {
      const uint8_t node = packet.Decode1();
      OnChoosePosition(instance, seat,
                       packet.failed() ? mini_room::kYutNoNode : node);
      return;
    }
    case YutAction::kMygFinishMovePieceReq:
      OnFinishMovePiece(instance, seat);
      return;
    case YutAction::kMygFinishDiceReq:
      OnFinishDice(instance, seat, true);
      return;
    case YutAction::kMygFinishDiceNotAutoReq:
      OnFinishDice(instance, seat, false);
      return;
    case YutAction::kMygReSelectReq:
      OnReSelect(instance, seat);
      return;
    default:
      util::LogDebug("[StarPlanet] Yut seat {} sent action {}", seat,
                     std::to_underlying(action));
      SendToSeat(instance, seat,
                 net::packets::wvs_context::SetExclRequestSent());
      return;
  }
}

void MultiYutGameRun::OnThrowRequest(FieldInstance& instance,
                                     const uint8_t seat) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->phase != MultiYutPhase::kTurn ||
      table->current != seat || table->throws_owed == 0 || table->auto_play) {
    SendClientState(instance, seat);
    return;
  }
  table->seats[seat].idle_turns = 0;
  Throw(instance);
}

void MultiYutGameRun::Throw(FieldInstance& instance) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->throws_owed == 0) {
    return;
  }
  const uint8_t seat = table->current;
  const YutThrow thrown = mini_room::RollYutThrow(rng());
  --table->throws_owed;
  if (mini_room::GrantsYutThrow(thrown) &&
      table->held_count + table->throws_owed < mini_room::kYutMaxHeldThrows) {
    ++table->throws_owed;
  }
  mini_room::HoldYutThrow(*table, thrown);
  table->selected = mini_room::kYutNoPiece;
  const bool can_move = mini_room::CanMoveYut(*table, seat);
  MultiYutState next = MultiYutState::kWaitOppTurn;
  if (table->throws_owed == 0 && !can_move) {
    table->held_count = 0;
    table->phase = MultiYutPhase::kDiceEnd;
  } else if (table->auto_play) {
    next = MultiYutState::kWaitAuto;
    table->phase = MultiYutPhase::kDiceAuto;
  } else {
    table->phase = MultiYutPhase::kTurn;
    next = ClientState(*table, seat);
  }
  const uint32_t id = seats()[seat];
  SendToSeat(instance, seat,
             yut_packets::MultiYutDice(thrown, next, id, kMultiYutTurnSeconds,
                                       table->held_throws()));
  SendToSeat(
      instance, OtherYutSeat(seat),
      yut_packets::MultiYutOppDice(thrown, next, id, kMultiYutTurnSeconds));
  const FieldClock::time_point now = FieldClock::now();
  if (mini_room::GrantsYutThrow(thrown) && !table->auto_play) {
    instance.SetTimer(kMultiYutTurnTimer,
                      mini_room::kYutTurnTime + mini_room::kYutTimerGrace, now);
  }
  if (table->phase == MultiYutPhase::kDiceEnd ||
      table->phase == MultiYutPhase::kDiceAuto) {
    instance.SetTimer(kMultiYutWaitTimer, mini_room::kYutAnimationTimeout, now);
  }
  util::LogDebug("[StarPlanet] instance {} Yut: {} threw {}, {} held",
                 instance.id(), id, std::to_underlying(thrown),
                 table->held_count);
}

void MultiYutGameRun::OnSelectPiece(FieldInstance& instance, const uint8_t seat,
                                    const uint8_t piece) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->phase != MultiYutPhase::kTurn ||
      table->current != seat || table->auto_play) {
    SendClientState(instance, seat);
    return;
  }
  std::array<mini_room::MultiYutTarget, kMultiYutMaxTargets> targets{};
  const size_t count = mini_room::YutTargets(*table, seat, piece, targets);
  if (count == 0) {
    util::LogDebug("[StarPlanet] Yut seat {} picked piece {} with no move",
                   seat, piece);
    SendToSeat(instance, seat,
               yut_packets::MultiYutSelectedPiece(
                   MultiYutState::kCanChoosePosition, {}));
    table->phase = MultiYutPhase::kChoosing;
    table->selected = mini_room::kYutNoPiece;
    return;
  }
  table->seats[seat].idle_turns = 0;
  table->selected = piece;
  table->phase = MultiYutPhase::kChoosing;
  SendToSeat(
      instance, seat,
      yut_packets::MultiYutSelectedPiece(MultiYutState::kCanChoosePosition,
                                         std::span(targets).first(count)));
}

void MultiYutGameRun::SendTargets(const FieldInstance& instance,
                                  const uint8_t seat) const {
  const MultiYutGameRoom* table = Table(instance);
  if (table == nullptr) {
    return;
  }
  std::array<mini_room::MultiYutTarget, kMultiYutMaxTargets> targets{};
  const size_t count =
      mini_room::YutTargets(*table, seat, table->selected, targets);
  SendToSeat(
      instance, seat,
      yut_packets::MultiYutSelectedPiece(MultiYutState::kCanChoosePosition,
                                         std::span(targets).first(count)));
}

void MultiYutGameRun::OnChoosePosition(FieldInstance& instance,
                                       const uint8_t seat, const uint8_t node) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->phase != MultiYutPhase::kChoosing ||
      table->current != seat || table->auto_play) {
    SendClientState(instance, seat);
    return;
  }
  const std::optional<YutThrow> thrown =
      node < mini_room::kYutNodeCount
          ? mini_room::YutThrowTo(*table, seat, table->selected, node)
          : std::nullopt;
  if (!thrown) {
    util::LogDebug("[StarPlanet] Yut seat {} chose node {} refused", seat,
                   node);
    SendTargets(instance, seat);
    return;
  }
  table->seats[seat].idle_turns = 0;
  Move(instance, table->selected, *thrown);
}

void MultiYutGameRun::OnReSelect(const FieldInstance& instance,
                                 const uint8_t seat) const {
  MultiYutGameRoom* table = Table(instance);
  if (table != nullptr && table->phase == MultiYutPhase::kChoosing &&
      table->current == seat && !table->auto_play) {
    table->phase = MultiYutPhase::kTurn;
    table->selected = mini_room::kYutNoPiece;
  }
  SendClientState(instance, seat);
}

void MultiYutGameRun::Move(FieldInstance& instance, const uint8_t piece,
                           const YutThrow thrown) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || piece >= mini_room::kMultiYutPieces) {
    return;
  }
  const uint8_t seat = table->current;
  const std::optional<mini_room::YutMove> move =
      mini_room::PlanYutMove(table->seats[seat].pieces[piece], thrown);
  if (!move) {
    return;
  }
  mini_room::SpendYutThrow(*table, thrown);
  table->selected = mini_room::kYutNoPiece;
  const mini_room::YutMoveResult result =
      mini_room::ApplyYutMove(*table, seat, piece, *move);
  const bool caught = result.caught != mini_room::kYutNoPiece;
  if (caught &&
      table->held_count + table->throws_owed < mini_room::kYutMaxHeldThrows) {
    ++table->throws_owed;
  }
  table->phase = MultiYutPhase::kMoving;
  for (uint8_t index = 0; index < table->seat_count; ++index) {
    table->seats[index].move_end_pending = seat_present(index);
  }
  const yut_packets::MultiYutChosenMove chosen{.piece = piece,
                                               .character_id = seats()[seat],
                                               .junction = move->junction,
                                               .target = move->target,
                                               .caught = result.caught,
                                               .joined = result.joined};
  SendToSeat(instance, seat,
             yut_packets::MultiYutChosePosition(chosen, kMultiYutTurnSeconds,
                                                table->held_throws()));
  SendToSeat(
      instance, OtherYutSeat(seat),
      yut_packets::MultiYutOppChosePosition(chosen, table->held_throws()));
  const FieldClock::time_point now = FieldClock::now();
  if (caught && !table->auto_play) {
    instance.SetTimer(kMultiYutTurnTimer,
                      mini_room::kYutTurnTime + mini_room::kYutTimerGrace, now);
  }
  instance.SetTimer(kMultiYutWaitTimer, mini_room::kYutAnimationTimeout, now);
  util::LogDebug(
      "[StarPlanet] instance {} Yut: {} moved piece {} with {} to node {}",
      instance.id(), chosen.character_id, piece, std::to_underlying(thrown),
      move->target);
}

void MultiYutGameRun::OnFinishMovePiece(FieldInstance& instance,
                                        const uint8_t seat) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || seat >= table->seat_count ||
      !table->seats[seat].move_end_pending) {
    return;
  }
  table->seats[seat].move_end_pending = false;
  if (seat == table->current) {
    if (table->phase == MultiYutPhase::kMoving) {
      FinishMove(instance);
    }
    return;
  }
  SendToSeat(instance, seat,
             yut_packets::MultiYutFinishMovePiece(ClientState(*table, seat)));
}

void MultiYutGameRun::FinishMove(FieldInstance& instance) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->phase != MultiYutPhase::kMoving) {
    return;
  }
  instance.CancelTimer(kMultiYutWaitTimer);
  const uint8_t seat = table->current;
  if (table->seats[seat].finished_count() == mini_room::kMultiYutPieces) {
    Finish(instance, seat);
    return;
  }
  table->phase = MultiYutPhase::kTurn;
  if (table->auto_play) {
    SendToSeat(instance, seat,
               yut_packets::MultiYutFinishMovePiece(MultiYutState::kWaitAuto));
    AutoStep(instance);
    return;
  }
  if (table->throws_owed > 0 || mini_room::CanMoveYut(*table, seat)) {
    SendToSeat(instance, seat,
               yut_packets::MultiYutFinishMovePiece(ClientState(*table, seat)));
    return;
  }
  SendToSeat(instance, seat,
             yut_packets::MultiYutFinishMovePiece(MultiYutState::kWaitOppTurn));
  PassTurn(instance);
}

void MultiYutGameRun::OnFinishDice(FieldInstance& instance, const uint8_t seat,
                                   const bool automatic) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->current != seat) {
    return;
  }
  if (table->phase == MultiYutPhase::kDiceEnd && !automatic) {
    instance.CancelTimer(kMultiYutWaitTimer);
    PassTurn(instance);
  } else if (table->phase == MultiYutPhase::kDiceAuto && automatic) {
    instance.CancelTimer(kMultiYutWaitTimer);
    table->phase = MultiYutPhase::kTurn;
    AutoStep(instance);
  }
}

void MultiYutGameRun::AutoStep(FieldInstance& instance) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->phase != MultiYutPhase::kTurn) {
    return;
  }
  if (table->throws_owed > 0) {
    Throw(instance);
    return;
  }
  const uint8_t seat = table->current;
  std::array<uint8_t, mini_room::kMultiYutPieces> order{};
  size_t order_count = 0;
  if (table->selected < mini_room::kMultiYutPieces) {
    order[order_count++] = table->selected;
  }
  for (uint8_t piece = 0; piece < mini_room::kMultiYutPieces; ++piece) {
    if (piece != table->selected) {
      order[order_count++] = piece;
    }
  }
  for (const uint8_t piece : std::span(order).first(order_count)) {
    const mini_room::MultiYutPiece& candidate =
        table->seats[seat].pieces[piece];
    for (const YutThrow thrown : table->held_throws()) {
      if (mini_room::PlanYutMove(candidate, thrown)) {
        Move(instance, piece, thrown);
        return;
      }
    }
  }
  table->held_count = 0;
  SendToSeat(instance, seat,
             yut_packets::MultiYutFinishMovePiece(MultiYutState::kWaitOppTurn));
  PassTurn(instance);
}

void MultiYutGameRun::PassTurn(FieldInstance& instance) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->phase == MultiYutPhase::kEnded) {
    return;
  }
  const uint8_t next = OtherYutSeat(table->current);
  if (!seat_present(next)) {
    Finish(instance, table->current);
    return;
  }
  table->current = next;
  table->phase = MultiYutPhase::kTurn;
  table->throws_owed = 1;
  table->held_count = 0;
  table->selected = mini_room::kYutNoPiece;
  table->auto_play = false;
  SendToSeats(instance, yut_packets::MultiYutYourTurn(seats()[next]));
  instance.SetTimer(kMultiYutTurnTimer,
                    mini_room::kYutTurnTime + mini_room::kYutTimerGrace,
                    FieldClock::now());
}

void MultiYutGameRun::OnTurnTimeOut(FieldInstance& instance) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->phase == MultiYutPhase::kEnded ||
      table->phase == MultiYutPhase::kOpening ||
      table->phase == MultiYutPhase::kDiceEnd || table->auto_play) {
    return;
  }
  const uint8_t seat = table->current;
  mini_room::MultiYutSeat& player = table->seats[seat];
  if (++player.idle_turns >= mini_room::kYutMaxIdleTurns) {
    util::LogInfo("[StarPlanet] instance {} Yut: {} idle for {} turns",
                  instance.id(), seats()[seat], player.idle_turns);
    if (SeatUser(instance, seat) != nullptr) {
      ExitSeat(instance, seat);
    } else {
      OnSeatGone(instance, seat);
    }
    return;
  }
  table->auto_play = true;
  if (table->phase == MultiYutPhase::kChoosing) {
    table->phase = MultiYutPhase::kTurn;
  }
  if (table->phase == MultiYutPhase::kTurn) {
    SendToSeat(instance, seat,
               yut_packets::MultiYutReSelect(MultiYutState::kWaitAuto));
  }
  AutoStep(instance);
}

void MultiYutGameRun::OnSeatGone(FieldInstance& instance, const uint8_t seat) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || seat >= table->seat_count ||
      table->phase == MultiYutPhase::kEnded) {
    return;
  }
  const uint8_t other = OtherYutSeat(seat);
  if (!seat_present(other)) {
    table->phase = MultiYutPhase::kEnded;
    AbortBoardGame(instance);
    return;
  }
  SendToSeat(instance, other,
             yut_packets::MultiYutLeave(
                 other, mini_room::MultiYutLeaveNotice::kFailMsg2));
  Finish(instance, other);
}

void MultiYutGameRun::OnBoardTimer(FieldInstance& instance,
                                   const std::string_view name) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->phase == MultiYutPhase::kEnded) {
    return;
  }
  if (name == kMultiYutTurnTimer) {
    OnTurnTimeOut(instance);
  } else if (name == kMultiYutWaitTimer) {
    if (table->phase == MultiYutPhase::kMoving) {
      FinishMove(instance);
    } else if (table->phase == MultiYutPhase::kDiceEnd) {
      PassTurn(instance);
    } else if (table->phase == MultiYutPhase::kDiceAuto) {
      table->phase = MultiYutPhase::kTurn;
      AutoStep(instance);
    }
  } else if (name == kMultiYutTimeUpTimer) {
    const uint8_t first = table->seats[0].finished_count();
    const uint8_t second = table->seats[1].finished_count();
    util::LogInfo("[StarPlanet] instance {} Yut time up at {} to {}",
                  instance.id(), first, second);
    if (first == second) {
      Finish(instance, std::nullopt);
    } else {
      Finish(instance, static_cast<uint8_t>(first > second ? 0 : 1));
    }
  }
}

void MultiYutGameRun::Finish(FieldInstance& instance,
                             const std::optional<uint8_t> winner) {
  MultiYutGameRoom* table = Table(instance);
  if (table == nullptr || table->phase == MultiYutPhase::kEnded) {
    return;
  }
  table->phase = MultiYutPhase::kEnded;
  instance.CancelTimer(kMultiYutTurnTimer);
  instance.CancelTimer(kMultiYutWaitTimer);
  instance.CancelTimer(kMultiYutTimeUpTimer);
  std::array<int32_t, mini_room::kMultiYutSeats> placements{};
  for (uint8_t seat = 0; seat < table->seat_count; ++seat) {
    mini_room::MultiYutResult result = mini_room::MultiYutResult::kDraw;
    if (!winner) {
      SetPlacement(seats()[seat], 1, true);
    } else if (*winner == seat) {
      placements[seat] = 1;
      result = mini_room::MultiYutResult::kWin;
    } else {
      placements[seat] = 2;
      result = mini_room::MultiYutResult::kLose;
    }
    SendToSeat(instance, seat, yut_packets::MultiYutResultAck(result));
  }
  util::LogInfo("[StarPlanet] instance {} Yut ended, winner {}", instance.id(),
                winner ? seats()[*winner] : 0);
  FinishBoardGame(instance, placements, mini_room::kYutResultTime);
}

std::unique_ptr<StarPlanetRun> MakeMultiYutGameRun(StarPlanetRunStart start) {
  return std::make_unique<MultiYutGameRun>(std::move(start));
}

[[maybe_unused]] const bool kMultiYutGameRunRegistered = RegisterStarPlanetRun(
    constants::StarPlanetMiniGame::kYut, &MakeMultiYutGameRun);

}  // namespace

}  // namespace lonems::game::field::star_planet
