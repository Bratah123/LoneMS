#ifndef LONEMS_GAME_MINI_ROOM_BOARD_GAME_TENTH_ANNI_BOARD_GAME_H_
#define LONEMS_GAME_MINI_ROOM_BOARD_GAME_TENTH_ANNI_BOARD_GAME_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace lonems::wz {
class TenthBoardGameInfo;
}  // namespace lonems::wz

namespace lonems::game::mini_room {

// CTenthAnniBoardGameDlg::OnUserStart 0xD8B9E0 loops i < 3: the three teams
inline constexpr uint8_t kTenthAnniSeats = 3;
// CTenthAnniBoardGameDlg::OnMouseButton 0xD8AF10 accepts cells 0 to 29
inline constexpr uint8_t kTenthAnniCells = 30;
inline constexpr uint8_t kTenthAnniMaxReinforce = 3;
// OnTame 0xD8DD60: otherSlot 3 clears a cell, the neutral team
inline constexpr uint8_t kTenthAnniNoTeam = 3;

// m_eState +9340, KMST E_TABG_GAME_STATE
enum class TenthAnniState : uint8_t {
  // DecodeState 0xD776E0 ignores 0 and keeps the slot's state
  kKeep = 0,
  kInit = 1,
  kCanDice = 2,
  kDuringDice = 3,
  kDuringPieceMove = 4,
  kAtPos = 5,
  kCanMoveAnywhere = 6,
  kWaitMoveAnywhere = 7,
  kCanReinforce = 8,
  kCanTakeOver = 9,
  kWaitTame = 10,
  kWaitOppTurn = 11,
  kIsDead = 12,
  kResult = 13,
  kCanUpgrade = 14,
  kCanDowngrade = 15,
  kCanResetCell = 16,
  kCanChange = 17,
  kCanPowerUp = 18,
};

// LP 1094/142 kind, CTenthAnniBoardGameDlg::OnAtPos 0xD91210
enum class TenthAnniAtPos : uint8_t {
  kCannotTame = 0,
  kCanTame = 1,
  kCannotUpgrade = 2,
  kCanUpgrade = 3,
  kMaxLevel = 4,
  kCannotTakeOver = 5,
  kCannotTakeOverMaxLevel = 6,
  kCanTakeOver = 7,
  kSpecialCard = 8,
  // StateSound/9 is starMarble/goal
  kStart = 9,
  // Reads nothing, opens nothing: the landing illustration only
  kNothing = 10,
};

// LP 1094/144 and CP 321/143 flag, KMST E_TABG_FLAG_TAME
enum class TenthAnniTameFlag : uint8_t {
  kTame = 0,
  kReinforce = 1,
  kTakeOver = 2,
  kDecline = 3,
  kUpgrade = 4,
  kDowngrade = 5,
  kResetCell = 6,
  kChange = 7,
  kPowerUp = 8,
  // OnTame 0xD8DD60 sets the cell and shows no effect
  kRefresh = 9,
  kGiveMonster = 10,
};

// KMST E_TABG_SPECIAL_CARD_TYPE. 1-8 are also the CP 147 and LP 148 kinds
enum class TenthAnniCard : uint8_t {
  kDefence = 0,
  kMove = 1,
  kReinforce = 2,
  kTakeOver = 3,
  kUpgrade = 4,
  kDowngrade = 5,
  kResetCell = 6,
  kChange = 7,
  kPowerUp = 8,
  kGiveHp = 9,
  kGiveMonster = 10,
};
inline constexpr uint8_t kTenthAnniCardTypes = 11;

// LP 1094/154 type, OnSpecialEffect 0xD7F6D0 (KMST positions)
enum class TenthAnniSpecialEffect : uint32_t {
  // TenthBoardGameUI/magnusMark
  kMagnusMeteor = 0,
  // TenthBoardGameUI/magnusMark2
  kMagnusGas = 3,
  // TenthBoardGameUI/hillaMark
  kHillaMark = 4,
};

// LP 1094/123, KMST E_BG_RESULT_TYPE. OnResult 0xD8AC80 shows 5 and 6 as lost
enum class TenthAnniResult : uint8_t {
  kFirst = 4,
  kSecond = 5,
  kThird = 6,
};

enum class TenthAnniPhase : uint8_t {
  // The room is open, 119 not sent yet
  kOpening,
  kDice,
  // 122 or 148/1 sent, waiting for the turn seat's 8D
  kWalking,
  // A monster dialog is open on the turn seat, waiting for 8F
  kPrompt,
  // The turn seat picks a cell with 93
  kSelectCell,
  kEnded,
};

// The question the turn seat's monster dialog answers with 8F
struct TenthAnniPrompt {
  TenthAnniTameFlag accept = TenthAnniTameFlag::kTame;
  uint8_t cell = 0;
  uint16_t value = 0;
  // 8F carries the cell after the flag (every prompt but a landing tame)
  bool has_cell = false;
  // CHANGE: 8F carries the first cell's low byte before the cell
  bool has_first = false;
  uint8_t first = 0;
};

struct TenthAnniPlayer {
  int32_t hearts = 0;
  // Hearts at the last HP block, for its delta
  int32_t shown_hearts = 0;
  uint8_t position = 0;
  bool dead = false;
  bool left = false;
  // 1 for the first player out, 0 while alive
  uint8_t death_order = 0;
  bool shield = false;
  uint8_t stun_turns = 0;
  bool move_anywhere = false;
  uint8_t idle_turns = 0;
  // Hilla's reserved attack: turns until it hits, its damage, marked cells
  uint8_t hilla_turns = 0;
  int32_t hilla_damage = 0;
  uint32_t hilla_cells = 0;
};

struct TenthAnniCellState {
  uint8_t owner = kTenthAnniNoTeam;
  uint8_t reinforce = 0;
  // Owner turns the doubled attack still lasts
  uint8_t power_turns = 0;
  bool meteor = false;
  bool gas = false;

  [[nodiscard]] bool owned() const { return owner < kTenthAnniSeats; }
};

// One slot of the HP block, OnChangedHP 0xD8E7A0 -> SortOrder 0xD8D980
struct TenthAnniHp {
  int16_t delta = 0;
  uint16_t hp = 0;
  uint16_t total = 0;
};
using TenthAnniHpBlock = std::array<TenthAnniHp, kTenthAnniSeats>;

// One slot of LP 1094/119, CTenthAnniBoardGameDlg::OnUserStart 0xD8B9E0
struct TenthAnniSlotStart {
  TenthAnniState state = TenthAnniState::kKeep;
  uint16_t hp = 0;
  // GetAvatarForView 0xD765F0 indexes the avatars with it: the slot
  uint8_t slot = 0;
  uint32_t character_id = 0;
};

// CTenthAnniBoardGameDlg (type 12) table state. The run sends every packet
struct TenthAnniBoardGameRoom {
  std::array<TenthAnniPlayer, kTenthAnniSeats> players{};
  std::array<TenthAnniCellState, kTenthAnniCells> cells{};
  TenthAnniPhase phase = TenthAnniPhase::kOpening;
  uint8_t turn = 0;
  // Doubles rolled in a row this turn
  uint8_t doubles = 0;
  bool rolled_double = false;
  bool passed_start = false;
  uint8_t deaths = 0;
  TenthAnniPrompt prompt;
  // The card being played and the cells offered for it
  TenthAnniCard card = TenthAnniCard::kDefence;
  std::array<uint8_t, kTenthAnniCells> choices{};
  uint8_t choice_count = 0;
  // CHANGE: the own cell clicked first, kTenthAnniCells for none
  uint8_t change_first = kTenthAnniCells;
  // A timeout this turn already counted toward the idle limit
  bool idle_counted = false;

  [[nodiscard]] std::span<const uint8_t> offered() const {
    return std::span(choices).first(choice_count);
  }
};

// Monster Points of a cell: the tame and enhance costs of its levels
[[nodiscard]] int32_t TenthAnniMonsterPoints(const wz::TenthBoardGameInfo& info,
                                             const TenthAnniBoardGameRoom& room,
                                             uint8_t cell);
// Hearts plus Monster Points, what the client ranks by
[[nodiscard]] int32_t TenthAnniTotal(const wz::TenthBoardGameInfo& info,
                                     const TenthAnniBoardGameRoom& room,
                                     uint8_t seat);
// HaveDiscount percent of the cells the seat owns
[[nodiscard]] int32_t TenthAnniDiscount(const wz::TenthBoardGameInfo& info,
                                        const TenthAnniBoardGameRoom& room,
                                        uint8_t seat);
[[nodiscard]] int32_t TenthAnniTameCost(const wz::TenthBoardGameInfo& info,
                                        const TenthAnniBoardGameRoom& room,
                                        uint8_t seat, uint8_t cell);
// 0 when the cell cannot be enhanced further
[[nodiscard]] int32_t TenthAnniReinforceCost(const wz::TenthBoardGameInfo& info,
                                             const TenthAnniBoardGameRoom& room,
                                             uint8_t seat, uint8_t cell);
// etc/takeOverRate times the Monster Points
[[nodiscard]] int32_t TenthAnniTakeOverCost(const wz::TenthBoardGameInfo& info,
                                            const TenthAnniBoardGameRoom& room,
                                            uint8_t seat, uint8_t cell);
[[nodiscard]] bool TenthAnniCanEnhance(const wz::TenthBoardGameInfo& info,
                                       const TenthAnniBoardGameRoom& room,
                                       uint8_t cell);
// The HP block for every slot, taking each delta since the last block
[[nodiscard]] TenthAnniHpBlock TakeTenthAnniHp(
    const wz::TenthBoardGameInfo& info, TenthAnniBoardGameRoom& room);
[[nodiscard]] uint8_t TenthAnniAlive(const TenthAnniBoardGameRoom& room);

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_BOARD_GAME_TENTH_ANNI_BOARD_GAME_H_
