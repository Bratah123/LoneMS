#include "game/mini_room/board_game/tenth_anni_board_game.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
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
#include "net/packets/mini_room/mini_room_packet.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/tenth_board_game_info.h"

namespace lonems::game::mini_room {

namespace {

int32_t ApplyTenthAnniDiscount(const int32_t cost, const int32_t percent) {
  const int64_t kept = util::kPercent - std::clamp<int64_t>(percent, 0, 100);
  return static_cast<int32_t>(int64_t{cost} * kept / util::kPercent);
}

uint16_t ClampTenthAnniU16(const int64_t value) {
  return static_cast<uint16_t>(
      std::clamp<int64_t>(value, 0, std::numeric_limits<uint16_t>::max()));
}

}  // namespace

int32_t TenthAnniMonsterPoints(const wz::TenthBoardGameInfo& info,
                               const TenthAnniBoardGameRoom& room,
                               const uint8_t cell) {
  if (cell >= kTenthAnniCells || !room.cells[cell].owned()) {
    return 0;
  }
  const wz::TenthBoardCell& data = info.cells()[cell];
  int32_t points = 0;
  for (size_t level = 0;
       level <= room.cells[cell].reinforce && level < data.levels; ++level) {
    points += data.tame_damage[level];
  }
  return points;
}

int32_t TenthAnniTotal(const wz::TenthBoardGameInfo& info,
                       const TenthAnniBoardGameRoom& room, const uint8_t seat) {
  int32_t total = room.players[seat].hearts;
  for (uint8_t cell = 0; cell < kTenthAnniCells; ++cell) {
    if (room.cells[cell].owner == seat) {
      total += TenthAnniMonsterPoints(info, room, cell);
    }
  }
  return total;
}

int32_t TenthAnniDiscount(const wz::TenthBoardGameInfo& info,
                          const TenthAnniBoardGameRoom& room,
                          const uint8_t seat) {
  int32_t discount = 0;
  for (uint8_t cell = 0; cell < kTenthAnniCells; ++cell) {
    if (room.cells[cell].owner == seat) {
      discount = std::max(discount, info.cells()[cell].discount);
    }
  }
  return discount;
}

int32_t TenthAnniTameCost(const wz::TenthBoardGameInfo& info,
                          const TenthAnniBoardGameRoom& room,
                          const uint8_t seat, const uint8_t cell) {
  return ApplyTenthAnniDiscount(info.cells()[cell].tame_damage[0],
                                TenthAnniDiscount(info, room, seat));
}

bool TenthAnniCanEnhance(const wz::TenthBoardGameInfo& info,
                         const TenthAnniBoardGameRoom& room,
                         const uint8_t cell) {
  const wz::TenthBoardCell& data = info.cells()[cell];
  const TenthAnniCellState& state = room.cells[cell];
  return state.owned() && !data.no_upgrade &&
         state.reinforce < kTenthAnniMaxReinforce &&
         state.reinforce + 1 < data.levels;
}

int32_t TenthAnniReinforceCost(const wz::TenthBoardGameInfo& info,
                               const TenthAnniBoardGameRoom& room,
                               const uint8_t seat, const uint8_t cell) {
  if (!TenthAnniCanEnhance(info, room, cell)) {
    return 0;
  }
  return ApplyTenthAnniDiscount(
      info.cells()[cell].tame_damage[room.cells[cell].reinforce + 1],
      TenthAnniDiscount(info, room, seat));
}

int32_t TenthAnniTakeOverCost(const wz::TenthBoardGameInfo& info,
                              const TenthAnniBoardGameRoom& room,
                              const uint8_t seat, const uint8_t cell) {
  const auto cost = static_cast<int32_t>(
      TenthAnniMonsterPoints(info, room, cell) * info.etc().take_over_rate);
  return ApplyTenthAnniDiscount(cost, TenthAnniDiscount(info, room, seat));
}

TenthAnniHpBlock TakeTenthAnniHp(const wz::TenthBoardGameInfo& info,
                                 TenthAnniBoardGameRoom& room) {
  TenthAnniHpBlock block{};
  for (uint8_t seat = 0; seat < kTenthAnniSeats; ++seat) {
    TenthAnniPlayer& player = room.players[seat];
    block[seat] = {
        .delta = static_cast<int16_t>(
            std::clamp<int32_t>(player.hearts - player.shown_hearts,
                                std::numeric_limits<int16_t>::min(),
                                std::numeric_limits<int16_t>::max())),
        .hp = ClampTenthAnniU16(player.hearts),
        .total = ClampTenthAnniU16(TenthAnniTotal(info, room, seat))};
    player.shown_hearts = player.hearts;
  }
  return block;
}

uint8_t TenthAnniAlive(const TenthAnniBoardGameRoom& room) {
  return static_cast<uint8_t>(std::ranges::count_if(
      room.players,
      [](const TenthAnniPlayer& player) { return !player.dead; }));
}

}  // namespace lonems::game::mini_room

namespace lonems::game::field::star_planet {

namespace {

namespace tenth_anni_packets = net::packets::board_game;
using constants::MiniRoomAction;
using mini_room::TenthAnniAtPos;
using mini_room::TenthAnniBoardGameRoom;
using mini_room::TenthAnniCard;
using mini_room::TenthAnniPhase;
using mini_room::TenthAnniPlayer;
using mini_room::TenthAnniPrompt;
using mini_room::TenthAnniSpecialEffect;
using mini_room::TenthAnniState;
using mini_room::TenthAnniTameFlag;

constexpr std::string_view kTenthAnniOpenTimer = "tenthAnniOpen";
constexpr std::string_view kTenthAnniDiceTimer = "tenthAnniDice";
constexpr std::string_view kTenthAnniWalkTimer = "tenthAnniWalk";
constexpr std::string_view kTenthAnniPromptTimer = "tenthAnniPrompt";
constexpr std::string_view kTenthAnniSelectTimer = "tenthAnniSelect";
constexpr std::string_view kTenthAnniTimeUpTimer = "tenthAnniTimeUp";
// The clients never send 76 after a complete LP 20, so the room starts itself
constexpr std::chrono::seconds kTenthAnniOpenDelay{2};
// The client's gauges run out first, the server's timer a little later
constexpr std::chrono::milliseconds kTenthAnniTimerGrace{1000};
// The longest dice and walk animation before the turn seat's 8D
constexpr std::chrono::seconds kTenthAnniWalkTimeout{10};
// Turns in a row that ran out before the player is removed with the penalty
constexpr uint8_t kTenthAnniMaxIdleTurns = 3;
// Official v158 notes: one round is 10 minutes
constexpr std::chrono::minutes kTenthAnniTimeLimit{10};
constexpr std::chrono::milliseconds kTenthAnniResultTime{3000};
// Official v160 notes: a power up doubles a monster's attack for five turns
constexpr uint8_t kTenthAnniPowerUpTurns = 5;
constexpr int32_t kTenthAnniPowerUpMultiplier = 2;
// Official v160 notes: the 1st and 2nd placed each give 100 to the 3rd
constexpr int32_t kTenthAnniGiveHp = 100;
// Official v158 notes: Moon Bunny starts fully enhanced when tamed
constexpr int32_t kTenthAnniFullTameMob = 9300061;
constexpr int32_t kTenthAnniDiceFaces = 6;
// HealCell, TrapCell, ... turn: illust 0 is the owner landing, 1 another
constexpr int32_t kTenthAnniBossOwnerTurn = 1;
constexpr int32_t kTenthAnniBossVisitorTurn = 2;
// HealCell target 0 heals whoever landed, 1 the cell's owner
constexpr int32_t kTenthAnniHealVisitor = 0;
// OnEffectAck 0xD8E960: GIVE_MONSTER with slot -1 shows no monster to give
constexpr int32_t kTenthAnniNoEffectSlot = -1;

TenthAnniTameFlag TenthAnniAcceptFlag(const TenthAnniCard card) {
  switch (card) {
    case TenthAnniCard::kReinforce:
      return TenthAnniTameFlag::kReinforce;
    case TenthAnniCard::kTakeOver:
      return TenthAnniTameFlag::kTakeOver;
    case TenthAnniCard::kUpgrade:
      return TenthAnniTameFlag::kUpgrade;
    case TenthAnniCard::kDowngrade:
      return TenthAnniTameFlag::kDowngrade;
    case TenthAnniCard::kResetCell:
      return TenthAnniTameFlag::kResetCell;
    case TenthAnniCard::kChange:
      return TenthAnniTameFlag::kChange;
    case TenthAnniCard::kPowerUp:
      return TenthAnniTameFlag::kPowerUp;
    default:
      return TenthAnniTameFlag::kDecline;
  }
}

std::chrono::milliseconds TenthAnniLimit(const int32_t millis) {
  return std::chrono::milliseconds(std::max(millis, 0)) + kTenthAnniTimerGrace;
}

// CTenthAnniBoardGameDlg, Star Planet game 4 (Star Monsteropoly)
class TenthAnniBoardGameRun final : public BoardGameRun {
 public:
  explicit TenthAnniBoardGameRun(StarPlanetRunStart start)
      : BoardGameRun(std::move(start),
                     constants::MiniRoomType::kTenthAnniBoardGame,
                     mini_room::kTenthAnniSeats) {}

 protected:
  [[nodiscard]] mini_room::MiniRoomDetail MakeRoomDetail() const override {
    return TenthAnniBoardGameRoom{};
  }
  void OnGameOpen(FieldInstance& instance) override;
  void OnGameRequest(FieldInstance& instance, uint8_t seat,
                     MiniRoomAction action, net::InPacket& packet) override;
  void OnSeatGone(FieldInstance& instance, uint8_t seat) override;
  void OnBoardTimer(FieldInstance& instance, std::string_view name) override;

 private:
  [[nodiscard]] TenthAnniBoardGameRoom* Board(
      const FieldInstance& instance) const;
  [[nodiscard]] static const wz::TenthBoardGameInfo& Info() {
    return wz::TenthBoardGameInfo::Get();
  }
  void Start(FieldInstance& instance);
  void OnDiceRequest(FieldInstance& instance, uint8_t seat);
  void Roll(FieldInstance& instance);
  void Land(FieldInstance& instance);
  void ResolveMonster(FieldInstance& instance, uint8_t seat, uint8_t cell);
  // Meteor and gas marks on the landing cell
  [[nodiscard]] bool ApplyHazards(FieldInstance& instance, uint8_t seat,
                                  uint8_t cell);
  // Boss nodes of the cell for who landed. False once the game ended
  [[nodiscard]] bool ApplyBossEffects(FieldInstance& instance, uint8_t seat,
                                      uint8_t cell);
  void MarkRandomCells(FieldInstance& instance, uint8_t count, uint8_t landed,
                       bool gas);
  void DrawCard(FieldInstance& instance, uint8_t seat);
  void OfferCells(FieldInstance& instance, uint8_t seat, TenthAnniCard card);
  void GiveHp(FieldInstance& instance, uint8_t seat);
  void GiveMonster(FieldInstance& instance, uint8_t seat);
  void OnTameRequest(FieldInstance& instance, uint8_t seat,
                     net::InPacket& packet);
  void ApplyPrompt(FieldInstance& instance, uint8_t seat,
                   const TenthAnniPrompt& prompt);
  void OnSelectCellRequest(FieldInstance& instance, uint8_t seat,
                           net::InPacket& packet);
  void OpenPrompt(FieldInstance& instance, const TenthAnniPrompt& prompt);
  // The turn's action is over: another roll after doubles, else the next seat
  void EndAction(FieldInstance& instance);
  void NextTurn(FieldInstance& instance);
  void BeginTurn(FieldInstance& instance, uint8_t seat, bool fresh);
  // Counters that run on every new turn. False once the game ended
  [[nodiscard]] bool TickTurn(FieldInstance& instance, uint8_t seat);
  void OnIdle(FieldInstance& instance);
  void SendHp(FieldInstance& instance);
  void ClearHillaMarks(const FieldInstance& instance, TenthAnniPlayer& player);
  // Kills every seat out of hearts. True once the game ended
  [[nodiscard]] bool CheckDeaths(FieldInstance& instance);
  void Die(FieldInstance& instance, uint8_t seat);
  void SendStates(const FieldInstance& instance,
                  std::optional<uint8_t> only) const;
  // The actor's 142 to the actor, the bare landing effect to the others
  void SendAtPos(const FieldInstance& instance, uint8_t seat,
                 const net::OutPacket& actor) const;
  void SendTame(FieldInstance& instance, TenthAnniTameFlag flag, uint8_t owner,
                uint8_t cell, uint32_t other);
  static void CancelTurnTimers(FieldInstance& instance);
  void Rank(FieldInstance& instance);
};

TenthAnniBoardGameRoom* TenthAnniBoardGameRun::Board(
    const FieldInstance& instance) const {
  mini_room::MiniRoom* room = Room(instance);
  return room != nullptr ? room->tenth_anni_board_game() : nullptr;
}

void TenthAnniBoardGameRun::OnGameOpen(FieldInstance& instance) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr || Info().loaded_cells() != mini_room::kTenthAnniCells) {
    util::LogWarn("[StarPlanet] instance {}: Monsteropoly has no board",
                  instance.id());
    AbortBoardGame(instance);
    return;
  }
  board->phase = TenthAnniPhase::kOpening;
  instance.SetTimer(kTenthAnniOpenTimer, kTenthAnniOpenDelay,
                    FieldClock::now());
}

void TenthAnniBoardGameRun::OnGameRequest(FieldInstance& instance,
                                          const uint8_t seat,
                                          const MiniRoomAction action,
                                          net::InPacket& packet) {
  switch (action) {
    case MiniRoomAction::kBgInitReq: {
      const TenthAnniBoardGameRoom* board = Board(instance);
      if (board != nullptr && board->phase == TenthAnniPhase::kOpening) {
        Start(instance);
      }
      return;
    }
    case MiniRoomAction::kBgDiceReq:
      OnDiceRequest(instance, seat);
      return;
    case MiniRoomAction::kTabgAtPosReq: {
      const TenthAnniBoardGameRoom* board = Board(instance);
      if (board != nullptr && board->phase == TenthAnniPhase::kWalking &&
          board->turn == seat) {
        Land(instance);
      }
      return;
    }
    case MiniRoomAction::kTabgTameReq:
      OnTameRequest(instance, seat, packet);
      return;
    case MiniRoomAction::kTabgSelectCellReq:
      OnSelectCellRequest(instance, seat, packet);
      return;
    case MiniRoomAction::kTabgPayReq:
      return;
    default:
      util::LogDebug("[StarPlanet] Monsteropoly seat {} sent action {}", seat,
                     std::to_underlying(action));
      return;
  }
}

void TenthAnniBoardGameRun::Start(FieldInstance& instance) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr || board->phase != TenthAnniPhase::kOpening) {
    return;
  }
  instance.CancelTimer(kTenthAnniOpenTimer);
  const wz::TenthBoardEtc& etc = Info().etc();
  for (uint8_t seat = 0; seat < mini_room::kTenthAnniSeats; ++seat) {
    TenthAnniPlayer& player = board->players[seat];
    player = {.hearts = etc.hp, .shown_hearts = etc.hp};
    if (seat >= seats().size() || !seat_present(seat)) {
      player.left = true;
      player.dead = true;
    }
  }
  if (mini_room::TenthAnniAlive(*board) < 2) {
    AbortBoardGame(instance);
    return;
  }
  const auto first = static_cast<uint8_t>(
      std::ranges::find_if(
          board->players,
          [](const TenthAnniPlayer& player) { return !player.dead; }) -
      board->players.begin());
  std::array<mini_room::TenthAnniSlotStart, mini_room::kTenthAnniSeats> slots{};
  for (uint8_t seat = 0; seat < mini_room::kTenthAnniSeats; ++seat) {
    const TenthAnniPlayer& player = board->players[seat];
    TenthAnniState state = TenthAnniState::kWaitOppTurn;
    if (player.dead) {
      state = TenthAnniState::kIsDead;
    } else if (seat == first) {
      state = TenthAnniState::kCanDice;
    }
    slots[seat] = {
        .state = state,
        .hp = static_cast<uint16_t>(std::clamp(player.hearts, 0, 0xFFFF)),
        .slot = seat,
        .character_id = seat < seats().size() ? seats()[seat] : 0};
  }
  SendToSeats(instance, tenth_anni_packets::TenthAnniUserStart(slots, first));
  for (uint8_t seat = 0; seat < mini_room::kTenthAnniSeats; ++seat) {
    if (board->players[seat].dead) {
      SendToSeats(instance,
                  tenth_anni_packets::TenthAnniDie(
                      seat, mini_room::TakeTenthAnniHp(Info(), *board)));
    }
  }
  board->turn = first;
  board->phase = TenthAnniPhase::kDice;
  instance.SetTimer(kTenthAnniTimeUpTimer, kTenthAnniTimeLimit,
                    FieldClock::now());
  instance.SetTimer(kTenthAnniDiceTimer, TenthAnniLimit(etc.time_limit_to_dice),
                    FieldClock::now());
  util::LogInfo("[StarPlanet] instance {} Monsteropoly started with {} players",
                instance.id(), mini_room::TenthAnniAlive(*board));
}

void TenthAnniBoardGameRun::OnDiceRequest(FieldInstance& instance,
                                          const uint8_t seat) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  if (board->phase != TenthAnniPhase::kDice || board->turn != seat) {
    util::LogDebug("[StarPlanet] Monsteropoly seat {} rolled out of turn",
                   seat);
    SendStates(instance, seat);
    return;
  }
  board->players[seat].idle_turns = 0;
  Roll(instance);
}

void TenthAnniBoardGameRun::Roll(FieldInstance& instance) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  instance.CancelTimer(kTenthAnniDiceTimer);
  const auto dice1 =
      static_cast<uint8_t>(rng().NextInt(1, kTenthAnniDiceFaces));
  const auto dice2 =
      static_cast<uint8_t>(rng().NextInt(1, kTenthAnniDiceFaces));
  TenthAnniPlayer& player = board->players[board->turn];
  const uint8_t from = player.position;
  const int32_t steps = from + dice1 + dice2;
  player.position = static_cast<uint8_t>(steps % mini_room::kTenthAnniCells);
  board->passed_start = steps >= int32_t{mini_room::kTenthAnniCells};
  board->rolled_double = dice1 == dice2;
  if (board->rolled_double) {
    ++board->doubles;
  }
  board->phase = TenthAnniPhase::kWalking;
  SendToSeats(instance, tenth_anni_packets::TenthAnniDice(
                            dice1, dice2, board->turn, from, player.position));
  instance.SetTimer(kTenthAnniWalkTimer, kTenthAnniWalkTimeout,
                    FieldClock::now());
}

void TenthAnniBoardGameRun::Land(FieldInstance& instance) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr || board->phase != TenthAnniPhase::kWalking) {
    return;
  }
  instance.CancelTimer(kTenthAnniWalkTimer);
  const uint8_t seat = board->turn;
  TenthAnniPlayer& player = board->players[seat];
  const uint8_t cell = player.position;
  bool changed = false;
  if (board->passed_start) {
    board->passed_start = false;
    player.hearts += Info().etc().pay;
    changed = true;
  }
  changed = ApplyHazards(instance, seat, cell) || changed;
  if (changed) {
    SendHp(instance);
    if (CheckDeaths(instance)) {
      return;
    }
  }
  board = Board(instance);
  if (board == nullptr) {
    return;
  }
  if (board->players[seat].dead) {
    EndAction(instance);
    return;
  }
  const wz::TenthBoardCell& data = Info().cells()[cell];
  switch (data.kind) {
    case wz::TenthBoardCellKind::kStart:
      SendToSeats(instance, tenth_anni_packets::TenthAnniAtPos(
                                seat, TenthAnniAtPos::kStart));
      EndAction(instance);
      return;
    case wz::TenthBoardCellKind::kHeartArea:
      board->players[seat].hearts += data.hp_area;
      SendToSeats(instance, tenth_anni_packets::TenthAnniAtPos(
                                seat, TenthAnniAtPos::kNothing));
      SendHp(instance);
      if (!CheckDeaths(instance)) {
        EndAction(instance);
      }
      return;
    case wz::TenthBoardCellKind::kSpecialCard:
      DrawCard(instance, seat);
      return;
    case wz::TenthBoardCellKind::kMonster:
      ResolveMonster(instance, seat, cell);
      return;
  }
}

bool TenthAnniBoardGameRun::ApplyHazards(FieldInstance& instance,
                                         const uint8_t seat,
                                         const uint8_t cell) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return false;
  }
  const std::span<const wz::TenthBoardCell, mini_room::kTenthAnniCells> cells =
      Info().cells();
  const auto magnus =
      std::ranges::find_if(cells, [](const wz::TenthBoardCell& data) {
        return data.reserve_area_damage.present;
      });
  if (magnus == cells.end()) {
    return false;
  }
  const auto magnus_cell = static_cast<size_t>(magnus - cells.begin());
  if (board->cells[magnus_cell].owner == seat) {
    return false;
  }
  mini_room::TenthAnniCellState& state = board->cells[cell];
  TenthAnniPlayer& player = board->players[seat];
  const std::array<uint8_t, 1> landed{cell};
  bool hurt = false;
  if (state.meteor) {
    state.meteor = false;
    player.hearts -= magnus->reserve_area_damage.value;
    hurt = true;
    SendToSeats(instance,
                tenth_anni_packets::TenthAnniSpecialEffect(
                    TenthAnniSpecialEffect::kMagnusMeteor, false, landed));
  }
  if (state.gas) {
    state.gas = false;
    player.stun_turns = static_cast<uint8_t>(std::max<int32_t>(
        player.stun_turns, std::clamp(magnus->random_trap.value, 0, 0xFF)));
    SendToSeats(instance,
                tenth_anni_packets::TenthAnniSpecialEffect(
                    TenthAnniSpecialEffect::kMagnusGas, false, landed));
  }
  return hurt;
}

void TenthAnniBoardGameRun::ResolveMonster(FieldInstance& instance,
                                           const uint8_t seat,
                                           const uint8_t cell) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  const wz::TenthBoardGameInfo& info = Info();
  const wz::TenthBoardCell& data = info.cells()[cell];
  const mini_room::TenthAnniCellState& state = board->cells[cell];
  const int32_t hearts = board->players[seat].hearts;
  TenthAnniPrompt prompt{.cell = cell, .has_cell = true};
  if (!state.owned()) {
    const int32_t cost = mini_room::TenthAnniTameCost(info, *board, seat, cell);
    if (cost >= hearts) {
      SendAtPos(instance, seat,
                tenth_anni_packets::TenthAnniAtPos(
                    seat, TenthAnniAtPos::kCannotTame));
      EndAction(instance);
      return;
    }
    prompt.accept = TenthAnniTameFlag::kTame;
    prompt.value = static_cast<uint16_t>(std::min(cost, 0xFFFF));
    prompt.has_cell = false;
    SendAtPos(instance, seat,
              tenth_anni_packets::TenthAnniAtPosPrompt(
                  seat, TenthAnniAtPos::kCanTame, prompt.value));
    OpenPrompt(instance, prompt);
    return;
  }
  if (state.owner == seat) {
    const int32_t cost =
        mini_room::TenthAnniReinforceCost(info, *board, seat, cell);
    const bool can_enhance = mini_room::TenthAnniCanEnhance(info, *board, cell);
    if (!can_enhance) {
      SendAtPos(
          instance, seat,
          tenth_anni_packets::TenthAnniAtPos(seat, TenthAnniAtPos::kMaxLevel));
    } else if (cost >= hearts) {
      SendAtPos(instance, seat,
                tenth_anni_packets::TenthAnniAtPos(
                    seat, TenthAnniAtPos::kCannotUpgrade));
    }
    if (!ApplyBossEffects(instance, seat, cell)) {
      return;
    }
    if (!can_enhance || cost >= hearts) {
      EndAction(instance);
      return;
    }
    prompt.accept = TenthAnniTameFlag::kReinforce;
    prompt.value = static_cast<uint16_t>(std::min(cost, 0xFFFF));
    SendAtPos(instance, seat,
              tenth_anni_packets::TenthAnniAtPosPrompt(
                  seat, TenthAnniAtPos::kCanUpgrade, prompt.value));
    OpenPrompt(instance, prompt);
    return;
  }
  const uint8_t owner = state.owner;
  TenthAnniPlayer& player = board->players[seat];
  int32_t toll = data.mob_damage[std::min<size_t>(
      state.reinforce, std::max<size_t>(data.levels, 1) - 1)];
  if (state.power_turns > 0) {
    toll *= kTenthAnniPowerUpMultiplier;
  }
  if (player.shield) {
    player.shield = false;
    toll = 0;
    SendToSeats(instance, tenth_anni_packets::TenthAnniDestroyedShield(seat));
  }
  const int32_t paid = std::clamp(toll, 0, std::max(player.hearts, 0));
  player.hearts -= paid;
  board->players[owner].hearts += paid;
  util::LogDebug("[StarPlanet] Monsteropoly seat {} paid {} to {} at cell {}",
                 seat, paid, owner, cell);
  SendHp(instance);
  if (CheckDeaths(instance)) {
    return;
  }
  if (!ApplyBossEffects(instance, seat, cell)) {
    return;
  }
  board = Board(instance);
  if (board == nullptr) {
    return;
  }
  if (board->players[seat].dead) {
    SendToSeats(instance, tenth_anni_packets::TenthAnniAtPos(
                              seat, TenthAnniAtPos::kNothing));
    EndAction(instance);
    return;
  }
  if (board->cells[cell].reinforce >= mini_room::kTenthAnniMaxReinforce) {
    SendAtPos(instance, seat,
              tenth_anni_packets::TenthAnniAtPosState(
                  seat, TenthAnniAtPos::kCannotTakeOverMaxLevel,
                  TenthAnniState::kKeep));
    EndAction(instance);
    return;
  }
  const int32_t cost =
      mini_room::TenthAnniTakeOverCost(info, *board, seat, cell);
  if (cost >= board->players[seat].hearts) {
    SendAtPos(
        instance, seat,
        tenth_anni_packets::TenthAnniAtPosState(
            seat, TenthAnniAtPos::kCannotTakeOver, TenthAnniState::kKeep));
    EndAction(instance);
    return;
  }
  prompt.accept = TenthAnniTameFlag::kTakeOver;
  prompt.value = static_cast<uint16_t>(std::min(cost, 0xFFFF));
  SendAtPos(instance, seat,
            tenth_anni_packets::TenthAnniAtPosPrompt(
                seat, TenthAnniAtPos::kCanTakeOver, prompt.value));
  OpenPrompt(instance, prompt);
}

bool TenthAnniBoardGameRun::ApplyBossEffects(FieldInstance& instance,
                                             const uint8_t seat,
                                             const uint8_t cell) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return false;
  }
  const wz::TenthBoardCell& data = Info().cells()[cell];
  if (data.boss_id == 0) {
    return true;
  }
  const uint8_t owner = board->cells[cell].owner;
  const int32_t landed_turn =
      owner == seat ? kTenthAnniBossOwnerTurn : kTenthAnniBossVisitorTurn;
  const auto fires = [landed_turn](const wz::TenthBoardBossEffect& effect) {
    return effect.present && effect.turn == landed_turn;
  };
  bool hearts_changed = false;
  if (fires(data.heal)) {
    const uint8_t healed =
        data.heal.target == kTenthAnniHealVisitor ? seat : owner;
    if (healed < mini_room::kTenthAnniSeats && !board->players[healed].dead) {
      board->players[healed].hearts += data.heal.value;
      hearts_changed = true;
    }
  }
  if (fires(data.area_damage)) {
    for (uint8_t other = 0; other < mini_room::kTenthAnniSeats; ++other) {
      TenthAnniPlayer& victim = board->players[other];
      if (other != owner && !victim.dead) {
        victim.hearts -= data.area_damage.value;
        hearts_changed = true;
      }
    }
  }
  TenthAnniPlayer& player = board->players[seat];
  if (fires(data.teleport)) {
    player.move_anywhere = true;
  }
  if (fires(data.trap)) {
    player.stun_turns = static_cast<uint8_t>(std::max<int32_t>(
        player.stun_turns, std::clamp(data.trap.value, 0, 0xFF)));
  }
  if (fires(data.reserve_damage) && player.hilla_turns == 0) {
    player.hilla_turns =
        static_cast<uint8_t>(std::clamp(data.reserve_damage.delay, 1, 0xFF));
    player.hilla_damage = data.reserve_damage.value;
    std::array<uint8_t, mini_room::kTenthAnniCells> marked{};
    size_t marked_count = 0;
    player.hilla_cells = 0;
    for (uint8_t other = 0; other < mini_room::kTenthAnniCells; ++other) {
      if (board->cells[other].owner == seat) {
        player.hilla_cells |= uint32_t{1} << other;
        marked[marked_count++] = other;
      }
    }
    if (marked_count > 0) {
      SendToSeats(instance, tenth_anni_packets::TenthAnniSpecialEffect(
                                TenthAnniSpecialEffect::kHillaMark, true,
                                std::span(marked).first(marked_count)));
    }
  }
  if (fires(data.reserve_area_damage)) {
    MarkRandomCells(
        instance,
        static_cast<uint8_t>(std::clamp<int32_t>(
            data.reserve_area_damage.count, 0, mini_room::kTenthAnniCells)),
        cell, false);
  }
  if (fires(data.random_trap)) {
    MarkRandomCells(instance,
                    static_cast<uint8_t>(std::clamp<int32_t>(
                        data.random_trap.count, 0, mini_room::kTenthAnniCells)),
                    cell, true);
  }
  if (!hearts_changed) {
    return true;
  }
  SendHp(instance);
  return !CheckDeaths(instance);
}

void TenthAnniBoardGameRun::MarkRandomCells(FieldInstance& instance,
                                            const uint8_t count,
                                            const uint8_t landed,
                                            const bool gas) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  std::array<uint8_t, mini_room::kTenthAnniCells> free{};
  size_t free_count = 0;
  for (uint8_t cell = 0; cell < mini_room::kTenthAnniCells; ++cell) {
    const mini_room::TenthAnniCellState& state = board->cells[cell];
    if (cell != landed && !state.meteor && !state.gas &&
        Info().cells()[cell].kind != wz::TenthBoardCellKind::kStart) {
      free[free_count++] = cell;
    }
  }
  const size_t picked = std::min<size_t>(count, free_count);
  for (size_t index = 0; index < picked; ++index) {
    const auto other = static_cast<size_t>(rng().NextInt(
        static_cast<int32_t>(index), static_cast<int32_t>(free_count - 1)));
    std::swap(free[index], free[other]);
    mini_room::TenthAnniCellState& state = board->cells[free[index]];
    (gas ? state.gas : state.meteor) = true;
  }
  if (picked > 0) {
    SendToSeats(instance, tenth_anni_packets::TenthAnniSpecialEffect(
                              gas ? TenthAnniSpecialEffect::kMagnusGas
                                  : TenthAnniSpecialEffect::kMagnusMeteor,
                              true, std::span(free).first(picked)));
  }
}

void TenthAnniBoardGameRun::DrawCard(FieldInstance& instance,
                                     const uint8_t seat) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  const auto card = static_cast<TenthAnniCard>(
      rng().NextInt(0, mini_room::kTenthAnniCardTypes - 1));
  util::LogDebug("[StarPlanet] Monsteropoly seat {} drew card {}", seat,
                 std::to_underlying(card));
  board->card = card;
  switch (card) {
    case TenthAnniCard::kDefence:
      board->players[seat].shield = true;
      SendToSeats(instance,
                  tenth_anni_packets::TenthAnniAtPosShield(seat, seat));
      EndAction(instance);
      return;
    case TenthAnniCard::kMove:
      SendToSeat(instance, seat,
                 tenth_anni_packets::TenthAnniAtPosMove(
                     seat, TenthAnniState::kCanMoveAnywhere));
      SendToSeats(instance, tenth_anni_packets::TenthAnniEffect(card, seat));
      board->phase = TenthAnniPhase::kSelectCell;
      instance.SetTimer(kTenthAnniSelectTimer,
                        TenthAnniLimit(Info().etc().time_limit_to_select_cell),
                        FieldClock::now());
      return;
    case TenthAnniCard::kGiveHp:
      SendToSeat(instance, seat,
                 tenth_anni_packets::TenthAnniAtPosCard(seat, card));
      SendToSeats(instance, tenth_anni_packets::TenthAnniEffect(card, seat));
      GiveHp(instance, seat);
      return;
    case TenthAnniCard::kGiveMonster:
      SendToSeat(instance, seat,
                 tenth_anni_packets::TenthAnniAtPosCard(seat, card));
      GiveMonster(instance, seat);
      return;
    default:
      OfferCells(instance, seat, card);
      return;
  }
}

void TenthAnniBoardGameRun::OfferCells(FieldInstance& instance,
                                       const uint8_t seat,
                                       const TenthAnniCard card) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  const wz::TenthBoardGameInfo& info = Info();
  const int32_t hearts = board->players[seat].hearts;
  board->choice_count = 0;
  board->change_first = mini_room::kTenthAnniCells;
  bool own_offered = false;
  bool other_offered = false;
  for (uint8_t cell = 0; cell < mini_room::kTenthAnniCells; ++cell) {
    const mini_room::TenthAnniCellState& state = board->cells[cell];
    const bool own = state.owner == seat;
    const bool other = state.owned() && !own;
    bool offered = false;
    switch (card) {
      case TenthAnniCard::kReinforce:
        offered = own && mini_room::TenthAnniCanEnhance(info, *board, cell) &&
                  mini_room::TenthAnniReinforceCost(info, *board, seat, cell) <
                      hearts;
        break;
      case TenthAnniCard::kTakeOver:
        offered =
            other && state.reinforce < mini_room::kTenthAnniMaxReinforce &&
            mini_room::TenthAnniTakeOverCost(info, *board, seat, cell) < hearts;
        break;
      case TenthAnniCard::kUpgrade:
        offered = own && mini_room::TenthAnniCanEnhance(info, *board, cell);
        break;
      case TenthAnniCard::kDowngrade:
        offered = other && state.reinforce > 0;
        break;
      case TenthAnniCard::kResetCell:
        offered = other;
        break;
      case TenthAnniCard::kChange:
        offered = own || other;
        break;
      case TenthAnniCard::kPowerUp:
        offered = own;
        break;
      default:
        break;
    }
    if (offered) {
      board->choices[board->choice_count++] = cell;
      own_offered = own_offered || own;
      other_offered = other_offered || other;
    }
  }
  if (card == TenthAnniCard::kChange && (!own_offered || !other_offered)) {
    board->choice_count = 0;
  }
  SendToSeat(
      instance, seat,
      tenth_anni_packets::TenthAnniAtPosCells(seat, card, board->offered()));
  if (board->choice_count == 0) {
    EndAction(instance);
    return;
  }
  SendToSeats(instance, tenth_anni_packets::TenthAnniEffect(card, seat));
  board->phase = TenthAnniPhase::kSelectCell;
  instance.SetTimer(kTenthAnniSelectTimer,
                    TenthAnniLimit(info.etc().time_limit_to_select_cell),
                    FieldClock::now());
}

void TenthAnniBoardGameRun::GiveHp(FieldInstance& instance,
                                   const uint8_t seat) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  std::optional<uint8_t> last;
  for (uint8_t other = 0; other < mini_room::kTenthAnniSeats; ++other) {
    if (!board->players[other].dead &&
        (!last || mini_room::TenthAnniTotal(Info(), *board, other) <
                      mini_room::TenthAnniTotal(Info(), *board, *last))) {
      last = other;
    }
  }
  if (last) {
    for (uint8_t other = 0; other < mini_room::kTenthAnniSeats; ++other) {
      TenthAnniPlayer& giver = board->players[other];
      if (other == *last || giver.dead) {
        continue;
      }
      const int32_t given =
          std::clamp(kTenthAnniGiveHp, 0, std::max(giver.hearts, 0));
      giver.hearts -= given;
      board->players[*last].hearts += given;
    }
  }
  util::LogDebug("[StarPlanet] Monsteropoly seat {} gave hearts to {}", seat,
                 last.value_or(mini_room::kTenthAnniNoTeam));
  SendHp(instance);
  if (!CheckDeaths(instance)) {
    EndAction(instance);
  }
}

void TenthAnniBoardGameRun::GiveMonster(FieldInstance& instance,
                                        const uint8_t seat) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  const wz::TenthBoardGameInfo& info = Info();
  std::optional<uint8_t> first;
  std::optional<uint8_t> last;
  for (uint8_t other = 0; other < mini_room::kTenthAnniSeats; ++other) {
    if (board->players[other].dead) {
      continue;
    }
    const int32_t total = mini_room::TenthAnniTotal(info, *board, other);
    if (!first || total > mini_room::TenthAnniTotal(info, *board, *first)) {
      first = other;
    }
    if (!last || total < mini_room::TenthAnniTotal(info, *board, *last)) {
      last = other;
    }
  }
  std::array<uint8_t, mini_room::kTenthAnniCells> owned{};
  size_t owned_count = 0;
  const uint8_t richest = first.value_or(mini_room::kTenthAnniNoTeam);
  const uint8_t poorest = last.value_or(mini_room::kTenthAnniNoTeam);
  if (richest != poorest) {
    for (uint8_t cell = 0; cell < mini_room::kTenthAnniCells; ++cell) {
      if (board->cells[cell].owner == richest) {
        owned[owned_count++] = cell;
      }
    }
  }
  if (owned_count == 0) {
    SendToSeats(instance,
                tenth_anni_packets::TenthAnniEffect(TenthAnniCard::kGiveMonster,
                                                    kTenthAnniNoEffectSlot));
    EndAction(instance);
    return;
  }
  const uint8_t cell = owned[static_cast<size_t>(
      rng().NextInt(0, static_cast<int32_t>(owned_count) - 1))];
  board->cells[cell].owner = poorest;
  board->cells[cell].power_turns = 0;
  SendToSeats(instance, tenth_anni_packets::TenthAnniEffect(
                            TenthAnniCard::kGiveMonster, seat));
  SendTame(instance, TenthAnniTameFlag::kGiveMonster, richest, cell, poorest);
  EndAction(instance);
}

void TenthAnniBoardGameRun::OpenPrompt(FieldInstance& instance,
                                       const TenthAnniPrompt& prompt) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  instance.CancelTimer(kTenthAnniSelectTimer);
  board->prompt = prompt;
  board->phase = TenthAnniPhase::kPrompt;
  instance.SetTimer(kTenthAnniPromptTimer,
                    TenthAnniLimit(Info().etc().time_limit_to_tame),
                    FieldClock::now());
}

void TenthAnniBoardGameRun::OnTameRequest(FieldInstance& instance,
                                          const uint8_t seat,
                                          net::InPacket& packet) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr || board->phase != TenthAnniPhase::kPrompt ||
      board->turn != seat) {
    util::LogDebug("[StarPlanet] Monsteropoly seat {} answered no prompt",
                   seat);
    return;
  }
  const TenthAnniPrompt prompt = board->prompt;
  const auto flag = static_cast<TenthAnniTameFlag>(packet.Decode1());
  if (packet.failed()) {
    return;
  }
  if (flag != prompt.accept) {
    instance.CancelTimer(kTenthAnniPromptTimer);
    board->players[seat].idle_turns = 0;
    EndAction(instance);
    return;
  }
  const uint8_t first = prompt.has_first ? packet.Decode1() : prompt.first;
  const uint8_t cell = prompt.has_cell ? packet.Decode1() : prompt.cell;
  if (packet.failed() || packet.remaining() != 0 || first != prompt.first ||
      cell != prompt.cell) {
    util::LogDebug("[StarPlanet] Monsteropoly seat {} sent a bad 8F", seat);
    return;
  }
  instance.CancelTimer(kTenthAnniPromptTimer);
  board->players[seat].idle_turns = 0;
  ApplyPrompt(instance, seat, prompt);
}

void TenthAnniBoardGameRun::ApplyPrompt(FieldInstance& instance,
                                        const uint8_t seat,
                                        const TenthAnniPrompt& prompt) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  const wz::TenthBoardGameInfo& info = Info();
  const uint8_t cell = prompt.cell;
  mini_room::TenthAnniCellState& state = board->cells[cell];
  TenthAnniPlayer& player = board->players[seat];
  const bool own = state.owner == seat;
  const bool other = state.owned() && !own;
  switch (prompt.accept) {
    case TenthAnniTameFlag::kTame: {
      const int32_t cost =
          mini_room::TenthAnniTameCost(info, *board, seat, cell);
      if (state.owned() || cost >= player.hearts) {
        break;
      }
      player.hearts -= cost;
      state.owner = seat;
      state.reinforce = 0;
      if (info.cells()[cell].mob_code == kTenthAnniFullTameMob) {
        state.reinforce = static_cast<uint8_t>(std::min<int32_t>(
            mini_room::kTenthAnniMaxReinforce,
            std::max<int32_t>(info.cells()[cell].levels - 1, 0)));
      }
      SendTame(instance, prompt.accept, seat, cell, seat);
      break;
    }
    case TenthAnniTameFlag::kReinforce: {
      const int32_t cost =
          mini_room::TenthAnniReinforceCost(info, *board, seat, cell);
      if (!own || cost <= 0 || cost >= player.hearts) {
        break;
      }
      player.hearts -= cost;
      ++state.reinforce;
      SendTame(instance, prompt.accept, seat, cell, seat);
      break;
    }
    case TenthAnniTameFlag::kTakeOver: {
      const int32_t cost =
          mini_room::TenthAnniTakeOverCost(info, *board, seat, cell);
      if (!other || state.reinforce >= mini_room::kTenthAnniMaxReinforce ||
          cost >= player.hearts) {
        break;
      }
      const uint8_t previous = state.owner;
      player.hearts -= cost;
      board->players[previous].hearts += cost;
      state.owner = seat;
      state.power_turns = 0;
      SendTame(instance, prompt.accept, seat, cell, previous);
      break;
    }
    case TenthAnniTameFlag::kUpgrade:
      if (own && mini_room::TenthAnniCanEnhance(info, *board, cell)) {
        ++state.reinforce;
        SendTame(instance, prompt.accept, seat, cell, seat);
      }
      break;
    case TenthAnniTameFlag::kDowngrade:
      if (other && state.reinforce > 0) {
        --state.reinforce;
        SendTame(instance, prompt.accept, seat, cell, state.owner);
      }
      break;
    case TenthAnniTameFlag::kResetCell:
      if (other) {
        state.owner = mini_room::kTenthAnniNoTeam;
        state.reinforce = 0;
        state.power_turns = 0;
        SendTame(instance, prompt.accept, seat, cell,
                 mini_room::kTenthAnniNoTeam);
      }
      break;
    case TenthAnniTameFlag::kChange: {
      const uint8_t mine = prompt.first;
      if (mine >= mini_room::kTenthAnniCells || !other ||
          board->cells[mine].owner != seat) {
        break;
      }
      const uint8_t previous = state.owner;
      board->cells[mine].owner = previous;
      board->cells[mine].power_turns = 0;
      state.owner = seat;
      state.power_turns = 0;
      SendTame(instance, prompt.accept, seat, mine, previous);
      SendTame(instance, prompt.accept, seat, cell, seat);
      break;
    }
    case TenthAnniTameFlag::kPowerUp:
      if (own) {
        state.power_turns = kTenthAnniPowerUpTurns;
        SendTame(instance, prompt.accept, seat, cell, seat);
      }
      break;
    default:
      break;
  }
  EndAction(instance);
}

void TenthAnniBoardGameRun::OnSelectCellRequest(FieldInstance& instance,
                                                const uint8_t seat,
                                                net::InPacket& packet) {
  const auto kind = static_cast<TenthAnniCard>(packet.Decode1());
  const uint8_t cell = packet.Decode1();
  TenthAnniBoardGameRoom* board = Board(instance);
  if (packet.failed() || packet.remaining() != 0 || board == nullptr ||
      board->phase != TenthAnniPhase::kSelectCell || board->turn != seat ||
      kind != board->card || cell >= mini_room::kTenthAnniCells) {
    util::LogDebug("[StarPlanet] Monsteropoly seat {} picked cell {} refused",
                   seat, cell);
    return;
  }
  TenthAnniPlayer& player = board->players[seat];
  if (kind == TenthAnniCard::kMove) {
    if (cell == player.position) {
      return;
    }
    instance.CancelTimer(kTenthAnniSelectTimer);
    player.idle_turns = 0;
    const uint8_t from = player.position;
    player.position = cell;
    board->passed_start = cell < from;
    board->phase = TenthAnniPhase::kWalking;
    SendToSeats(instance,
                tenth_anni_packets::TenthAnniSelectCellMove(from, cell));
    instance.SetTimer(kTenthAnniWalkTimer, kTenthAnniWalkTimeout,
                      FieldClock::now());
    return;
  }
  if (!std::ranges::contains(board->offered(), cell)) {
    return;
  }
  player.idle_turns = 0;
  const wz::TenthBoardGameInfo& info = Info();
  TenthAnniPrompt prompt{
      .accept = TenthAnniAcceptFlag(kind), .cell = cell, .has_cell = true};
  if (kind == TenthAnniCard::kChange) {
    if (board->cells[cell].owner == seat) {
      board->change_first = cell;
      return;
    }
    if (board->change_first >= mini_room::kTenthAnniCells) {
      return;
    }
    prompt.value = board->change_first;
    prompt.has_first = true;
    prompt.first = board->change_first;
  } else if (kind == TenthAnniCard::kReinforce) {
    prompt.value = static_cast<uint16_t>(std::min(
        mini_room::TenthAnniReinforceCost(info, *board, seat, cell), 0xFFFF));
  } else if (kind == TenthAnniCard::kTakeOver) {
    prompt.value = static_cast<uint16_t>(std::min(
        mini_room::TenthAnniTakeOverCost(info, *board, seat, cell), 0xFFFF));
  }
  SendToSeat(
      instance, seat,
      tenth_anni_packets::TenthAnniSelectCellPrompt(kind, prompt.value, cell));
  OpenPrompt(instance, prompt);
}

void TenthAnniBoardGameRun::EndAction(FieldInstance& instance) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr || board->phase == TenthAnniPhase::kEnded ||
      board->phase == TenthAnniPhase::kOpening) {
    return;
  }
  CancelTurnTimers(instance);
  if (mini_room::TenthAnniAlive(*board) <= 1) {
    Rank(instance);
    return;
  }
  const TenthAnniPlayer& player = board->players[board->turn];
  if (!player.dead && board->rolled_double && player.stun_turns == 0 &&
      std::cmp_less(board->doubles, Info().etc().max_double)) {
    BeginTurn(instance, board->turn, false);
    return;
  }
  NextTurn(instance);
}

void TenthAnniBoardGameRun::NextTurn(FieldInstance& instance) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  uint8_t seat = board->turn;
  // Every stun is at most 255 turns, so 256 laps reach a free seat
  constexpr int32_t kLaps = std::numeric_limits<uint8_t>::max() + 1;
  for (int32_t step = 0; step < kLaps * mini_room::kTenthAnniSeats; ++step) {
    seat = static_cast<uint8_t>((seat + 1) % mini_room::kTenthAnniSeats);
    TenthAnniPlayer& player = board->players[seat];
    if (player.dead) {
      continue;
    }
    if (player.stun_turns > 0) {
      --player.stun_turns;
      continue;
    }
    BeginTurn(instance, seat, true);
    return;
  }
  Rank(instance);
}

void TenthAnniBoardGameRun::BeginTurn(FieldInstance& instance,
                                      const uint8_t seat, const bool fresh) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  board->turn = seat;
  if (fresh) {
    board->doubles = 0;
    board->rolled_double = false;
    board->idle_counted = false;
    if (!TickTurn(instance, seat)) {
      return;
    }
    board = Board(instance);
    if (board == nullptr) {
      return;
    }
    if (board->players[seat].dead) {
      NextTurn(instance);
      return;
    }
  }
  const wz::TenthBoardEtc& etc = Info().etc();
  TenthAnniPlayer& player = board->players[seat];
  if (player.move_anywhere) {
    player.move_anywhere = false;
    board->card = TenthAnniCard::kMove;
    board->phase = TenthAnniPhase::kSelectCell;
    SendStates(instance, std::nullopt);
    instance.SetTimer(kTenthAnniSelectTimer,
                      TenthAnniLimit(etc.time_limit_to_select_cell),
                      FieldClock::now());
    return;
  }
  board->phase = TenthAnniPhase::kDice;
  SendStates(instance, std::nullopt);
  instance.SetTimer(kTenthAnniDiceTimer, TenthAnniLimit(etc.time_limit_to_dice),
                    FieldClock::now());
}

bool TenthAnniBoardGameRun::TickTurn(FieldInstance& instance,
                                     const uint8_t seat) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return false;
  }
  for (mini_room::TenthAnniCellState& state : board->cells) {
    if (state.owner == seat && state.power_turns > 0) {
      --state.power_turns;
    }
  }
  bool hurt = false;
  for (TenthAnniPlayer& player : board->players) {
    if (player.hilla_turns == 0) {
      continue;
    }
    --player.hilla_turns;
    if (player.hilla_turns > 0) {
      continue;
    }
    ClearHillaMarks(instance, player);
    if (!player.dead) {
      player.hearts -= player.hilla_damage;
      hurt = true;
    }
  }
  if (!hurt) {
    return true;
  }
  SendHp(instance);
  return !CheckDeaths(instance);
}

void TenthAnniBoardGameRun::ClearHillaMarks(const FieldInstance& instance,
                                            TenthAnniPlayer& player) {
  std::array<uint8_t, mini_room::kTenthAnniCells> marked{};
  size_t marked_count = 0;
  for (uint8_t cell = 0; cell < mini_room::kTenthAnniCells; ++cell) {
    if (((player.hilla_cells >> cell) & 1U) != 0) {
      marked[marked_count++] = cell;
    }
  }
  player.hilla_cells = 0;
  if (marked_count > 0) {
    SendToSeats(instance, tenth_anni_packets::TenthAnniSpecialEffect(
                              TenthAnniSpecialEffect::kHillaMark, false,
                              std::span(marked).first(marked_count)));
  }
}

void TenthAnniBoardGameRun::SendHp(FieldInstance& instance) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  SendToSeats(instance, tenth_anni_packets::TenthAnniChangedHp(
                            mini_room::TakeTenthAnniHp(Info(), *board)));
}

bool TenthAnniBoardGameRun::CheckDeaths(FieldInstance& instance) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return true;
  }
  for (uint8_t seat = 0; seat < mini_room::kTenthAnniSeats; ++seat) {
    if (!board->players[seat].dead && board->players[seat].hearts <= 0) {
      Die(instance, seat);
    }
  }
  if (mini_room::TenthAnniAlive(*board) > 1) {
    return false;
  }
  Rank(instance);
  return true;
}

void TenthAnniBoardGameRun::Die(FieldInstance& instance, const uint8_t seat) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr || board->players[seat].dead) {
    return;
  }
  TenthAnniPlayer& player = board->players[seat];
  const auto placement =
      static_cast<int32_t>(mini_room::TenthAnniAlive(*board));
  const bool eliminated = !player.left;
  player.dead = true;
  player.hearts = std::max(player.hearts, 0);
  player.death_order = ++board->deaths;
  player.shield = false;
  player.hilla_turns = 0;
  ClearHillaMarks(instance, player);
  for (mini_room::TenthAnniCellState& state : board->cells) {
    if (state.owner == seat) {
      state.owner = mini_room::kTenthAnniNoTeam;
      state.reinforce = 0;
      state.power_turns = 0;
    }
  }
  SendToSeats(instance, tenth_anni_packets::TenthAnniDie(
                            seat, mini_room::TakeTenthAnniHp(Info(), *board)));
  util::LogInfo("[StarPlanet] instance {} Monsteropoly: {} is out",
                instance.id(), seat < seats().size() ? seats()[seat] : 0);
  if (eliminated && seat < seats().size()) {
    SettleMember(instance, seats()[seat], placement);
  }
}

void TenthAnniBoardGameRun::SendStates(
    const FieldInstance& instance, const std::optional<uint8_t> only) const {
  const TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  TenthAnniState turn_state = TenthAnniState::kKeep;
  if (board->phase == TenthAnniPhase::kDice) {
    turn_state = TenthAnniState::kCanDice;
  } else if (board->phase == TenthAnniPhase::kSelectCell &&
             board->card == TenthAnniCard::kMove) {
    turn_state = TenthAnniState::kCanMoveAnywhere;
  }
  std::array<TenthAnniState, mini_room::kTenthAnniSeats> states{};
  for (uint8_t seat = 0; seat < mini_room::kTenthAnniSeats; ++seat) {
    if (board->players[seat].dead) {
      states[seat] = TenthAnniState::kIsDead;
    } else if (seat == board->turn) {
      states[seat] = turn_state;
    } else {
      states[seat] = TenthAnniState::kWaitOppTurn;
    }
  }
  const net::OutPacket packet =
      tenth_anni_packets::TenthAnniChangedState(states, board->turn);
  if (only) {
    SendToSeat(instance, *only, packet);
  } else {
    SendToSeats(instance, packet);
  }
}

void TenthAnniBoardGameRun::SendAtPos(const FieldInstance& instance,
                                      const uint8_t seat,
                                      const net::OutPacket& actor) const {
  SendToSeat(instance, seat, actor);
  SendToSeats(
      instance,
      tenth_anni_packets::TenthAnniAtPos(seat, TenthAnniAtPos::kNothing), seat);
}

void TenthAnniBoardGameRun::SendTame(FieldInstance& instance,
                                     const TenthAnniTameFlag flag,
                                     const uint8_t owner, const uint8_t cell,
                                     const uint32_t other) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  SendToSeats(instance, tenth_anni_packets::TenthAnniTame(
                            flag, owner, cell, board->cells[cell].reinforce,
                            other, mini_room::TakeTenthAnniHp(Info(), *board)));
}

void TenthAnniBoardGameRun::CancelTurnTimers(FieldInstance& instance) {
  instance.CancelTimer(kTenthAnniDiceTimer);
  instance.CancelTimer(kTenthAnniWalkTimer);
  instance.CancelTimer(kTenthAnniPromptTimer);
  instance.CancelTimer(kTenthAnniSelectTimer);
}

void TenthAnniBoardGameRun::OnSeatGone(FieldInstance& instance,
                                       const uint8_t seat) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr || seat >= mini_room::kTenthAnniSeats ||
      board->phase == TenthAnniPhase::kEnded || board->players[seat].left) {
    return;
  }
  if (board->phase == TenthAnniPhase::kOpening) {
    board->players[seat].left = true;
    return;
  }
  SendToSeats(instance, net::packets::mini_room::Leave(seat), seat);
  if (board->players[seat].dead) {
    return;
  }
  board->players[seat].left = true;
  Die(instance, seat);
  board = Board(instance);
  if (board == nullptr) {
    return;
  }
  if (mini_room::TenthAnniAlive(*board) <= 1) {
    Rank(instance);
    return;
  }
  if (board->turn == seat) {
    EndAction(instance);
  }
}

void TenthAnniBoardGameRun::OnIdle(FieldInstance& instance) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  const uint8_t seat = board->turn;
  TenthAnniPlayer& player = board->players[seat];
  if (board->idle_counted) {
    return;
  }
  board->idle_counted = true;
  if (++player.idle_turns < kTenthAnniMaxIdleTurns) {
    return;
  }
  util::LogInfo("[StarPlanet] instance {} Monsteropoly: {} idle for {} turns",
                instance.id(), seat < seats().size() ? seats()[seat] : 0,
                player.idle_turns);
  if (SeatUser(instance, seat) != nullptr) {
    ExitSeat(instance, seat);
  } else {
    OnSeatGone(instance, seat);
  }
}

void TenthAnniBoardGameRun::OnBoardTimer(FieldInstance& instance,
                                         const std::string_view name) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr) {
    return;
  }
  const TenthAnniPhase phase = board->phase;
  const uint8_t turn = board->turn;
  if (name == kTenthAnniOpenTimer) {
    Start(instance);
  } else if (name == kTenthAnniTimeUpTimer && phase != TenthAnniPhase::kEnded &&
             phase != TenthAnniPhase::kOpening) {
    Rank(instance);
  } else if (name == kTenthAnniWalkTimer && phase == TenthAnniPhase::kWalking) {
    Land(instance);
  } else if ((name == kTenthAnniDiceTimer && phase == TenthAnniPhase::kDice) ||
             (name == kTenthAnniPromptTimer &&
              phase == TenthAnniPhase::kPrompt) ||
             (name == kTenthAnniSelectTimer &&
              phase == TenthAnniPhase::kSelectCell)) {
    OnIdle(instance);
    board = Board(instance);
    if (board == nullptr || board->phase != phase || board->turn != turn ||
        board->players[turn].dead) {
      return;
    }
    if (phase == TenthAnniPhase::kDice) {
      Roll(instance);
    } else {
      EndAction(instance);
    }
  }
}

void TenthAnniBoardGameRun::Rank(FieldInstance& instance) {
  TenthAnniBoardGameRoom* board = Board(instance);
  if (board == nullptr || board->phase == TenthAnniPhase::kEnded) {
    return;
  }
  board->phase = TenthAnniPhase::kEnded;
  CancelTurnTimers(instance);
  instance.CancelTimer(kTenthAnniTimeUpTimer);
  const wz::TenthBoardGameInfo& info = Info();
  const auto ahead = [&](const uint8_t left, const uint8_t right) {
    const TenthAnniPlayer& a = board->players[left];
    const TenthAnniPlayer& b = board->players[right];
    if (a.dead != b.dead) {
      return !a.dead;
    }
    if (a.dead) {
      return a.death_order > b.death_order;
    }
    const int32_t total_a = mini_room::TenthAnniTotal(info, *board, left);
    const int32_t total_b = mini_room::TenthAnniTotal(info, *board, right);
    if (total_a != total_b) {
      return total_a > total_b;
    }
    if (a.hearts != b.hearts) {
      return a.hearts > b.hearts;
    }
    return left < right;
  };
  std::array<int32_t, mini_room::kTenthAnniSeats> placements{};
  for (uint8_t seat = 0; seat < mini_room::kTenthAnniSeats; ++seat) {
    if (board->players[seat].left) {
      continue;
    }
    int32_t place = 1;
    for (uint8_t other = 0; other < mini_room::kTenthAnniSeats; ++other) {
      if (other != seat && !board->players[other].left && ahead(other, seat)) {
        ++place;
      }
    }
    placements[seat] = place;
  }
  SendToSeats(instance, tenth_anni_packets::TenthAnniHpSync(
                            mini_room::TakeTenthAnniHp(info, *board)));
  constexpr std::array<mini_room::TenthAnniResult, mini_room::kTenthAnniSeats>
      kResults{mini_room::TenthAnniResult::kFirst,
               mini_room::TenthAnniResult::kSecond,
               mini_room::TenthAnniResult::kThird};
  for (uint8_t seat = 0; seat < mini_room::kTenthAnniSeats; ++seat) {
    if (placements[seat] > 0) {
      SendToSeat(instance, seat,
                 tenth_anni_packets::TenthAnniResultAck(
                     kResults[static_cast<size_t>(placements[seat] - 1)]));
    }
  }
  util::LogInfo(
      "[StarPlanet] instance {} Monsteropoly ended, places {} / {} / {}",
      instance.id(), placements[0], placements[1], placements[2]);
  FinishBoardGame(
      instance,
      std::span(placements)
          .first(std::min<size_t>(seats().size(), mini_room::kTenthAnniSeats)),
      kTenthAnniResultTime);
}

std::unique_ptr<StarPlanetRun> MakeTenthAnniBoardGameRun(
    StarPlanetRunStart start) {
  return std::make_unique<TenthAnniBoardGameRun>(std::move(start));
}

[[maybe_unused]] const bool kTenthAnniBoardGameRunRegistered =
    RegisterStarPlanetRun(constants::StarPlanetMiniGame::kMonsteropoly,
                          &MakeTenthAnniBoardGameRun);

}  // namespace

}  // namespace lonems::game::field::star_planet
