#ifndef LONEMS_GAME_MINI_ROOM_BOARD_GAME_ONE_CARD_H_
#define LONEMS_GAME_MINI_ROOM_BOARD_GAME_ONE_CARD_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "net/packet.h"
#include "util/rng.h"

namespace lonems::game::mini_room {

// OneCardTemplate::Decode 0xA8AF00 u8 color, KMST ECardColor
enum class OneCardColor : uint8_t {
  kRed = 0,
  kYellow = 1,
  kBlue = 2,
  kGreen = 3,
  kBlack = 4,
};

// OneCardTemplate::Decode 0xA8AF00 u8 type, KMST ECardType
enum class OneCardType : uint8_t {
  kNumber1 = 0,
  kNumber2 = 1,
  kNumber3 = 2,
  kNumber4 = 3,
  kNumber5 = 4,
  kNumber6 = 5,
  kAttack2 = 6,
  kAttack3 = 7,
  kChange = 8,
  kOneMore = 9,
  kJump = 10,
  kGoBack = 11,
  kHero = 12,
  kNone = 13,
};

// The face of one card as LP 167 and 168 carry it
struct OneCardTemplate {
  OneCardColor color = OneCardColor::kRed;
  OneCardType type = OneCardType::kNone;

  // OneCardTemplate::Decode 0xA8AF00
  void Encode(net::OutPacket& packet) const;
  friend bool operator==(const OneCardTemplate&,
                         const OneCardTemplate&) = default;
};

// OneCardTemplate::GetCtrlID 0xA88A40: one control per face, black hero too
inline constexpr size_t kOneCardColors = 4;
inline constexpr size_t kOneCardColoredFaces = 13;
inline constexpr size_t kOneCardDeckSize =
    (kOneCardColors * kOneCardColoredFaces) + 1;
// COneCardGameRoomDlg::MatchSlotPositon 0xB912B0 seats two to four players
inline constexpr uint8_t kOneCardMinSeats = 2;
inline constexpr uint8_t kOneCardMaxSeats = 4;
// The losing hand size. OnBankruptEffect 0xB9E5E0 animates 17 positions
inline constexpr uint8_t kOneCardBustHand = 17;
inline constexpr uint8_t kOneCardDealCount = 6;
inline constexpr std::chrono::seconds kOneCardTurnTime{15};
inline constexpr std::chrono::seconds kOneCardColorTime{10};
// The client's gauges run out first, the server's timer a little later
inline constexpr std::chrono::milliseconds kOneCardTimerGrace{1000};
// Turns in a row that ran out before the player is removed with the penalty
inline constexpr uint8_t kOneCardMaxIdleTurns = 3;
// StringPool 12294: the ranking is assigned after 10 minutes
inline constexpr std::chrono::minutes kOneCardTimeLimit{10};
// How long the victory and game over effects show before the exit warp
inline constexpr std::chrono::milliseconds kOneCardResultTime{3000};
// StringPool 12292: Hawkeye gives every other player one card
inline constexpr uint8_t kOneCardHawkeyeDraw = 1;
inline constexpr int32_t kOneCardAttack2Cards = 2;
inline constexpr int32_t kOneCardAttack3Cards = 3;
inline constexpr int32_t kOneCardOzCards = 5;
// COneCardGameRoomDlg::OnButtonClicked 0xB90BC0 waits 1000 ms per emotion
inline constexpr std::chrono::milliseconds kOneCardEmotionInterval{1000};

// The Cygnus knight on each colour's hero card
enum class OneCardHero : uint8_t {
  kOz,
  kHawkeye,
  kMihile,
  kIrena,
  kEckhart,
};

struct OneCardHeld {
  uint32_t sn = 0;
  uint8_t face = 0;
};

enum class OneCardPhase : uint8_t {
  // The room is open, waiting for every seat's UI open ack
  kOpening,
  kTurn,
  // The current seat picks the colour after a change card or Irena
  kChoosingColor,
  kEnded,
};

struct OneCardSeat {
  std::array<OneCardHeld, kOneCardBustHand> hand{};
  uint8_t hand_count = 0;
  bool ui_open = false;
  // Out of the game: busted with too many cards, or left the room
  bool out = false;
  bool busted = false;
  // 1 for the first bust, 0 when not busted
  uint8_t bust_order = 0;
  // Mihile's shield waits for the next attack aimed at this seat
  bool shield = false;
  uint8_t idle_turns = 0;
  std::chrono::steady_clock::time_point last_emotion;

  [[nodiscard]] std::span<const OneCardHeld> cards() const {
    return std::span(hand).first(hand_count);
  }
};

// COneCardGameRoomDlg (type 16) table state. The run sends every packet
struct OneCardGameRoom {
  std::array<OneCardSeat, kOneCardMaxSeats> seats{};
  uint8_t seat_count = 0;
  // Draw pile, drawn from the back
  std::array<uint8_t, kOneCardDeckSize> pile{};
  uint8_t pile_count = 0;
  // Played cards, the top at the back
  std::array<uint8_t, kOneCardDeckSize> grave{};
  uint8_t grave_count = 0;
  OneCardPhase phase = OneCardPhase::kOpening;
  uint8_t current = 0;
  bool clockwise = true;
  // The colour and type the next card must match
  OneCardColor color = OneCardColor::kRed;
  OneCardType type = OneCardType::kNone;
  // Cards the current seat draws unless it answers the attack
  int32_t attack = 0;
  // The last attack card's own value, the least a defence must carry
  int32_t attack_value = 0;
  // The colour choice in progress: Irena may not pick green
  bool choosing_irena = false;
  // The colour of the last 169: the Irena art or the change card art
  bool color_from_irena = false;
  bool color_chosen = false;
  uint8_t busts = 0;
  uint32_t next_sn = 1;
};

[[nodiscard]] OneCardTemplate OneCardFace(uint8_t face);
[[nodiscard]] std::optional<OneCardHero> HeroOf(OneCardTemplate card);
// Cards an attack card adds to the stack, 0 for any other card
[[nodiscard]] int32_t OneCardAttackOf(OneCardTemplate card);
// Whether the card may be put on the table now
[[nodiscard]] bool CanPlayOneCard(const OneCardGameRoom& room,
                                  OneCardTemplate card);
// The seat's playable serials, at most its hand
[[nodiscard]] size_t OneCardPlayable(const OneCardGameRoom& room, uint8_t seat,
                                     std::span<uint32_t> out);
// What a draw now gives: the attack stack, else one card
[[nodiscard]] int32_t OneCardDrawCount(const OneCardGameRoom& room);
// False only when a playable card exists and drawing would bust
[[nodiscard]] bool CanDrawOneCard(const OneCardGameRoom& room, uint8_t seat);
// Shuffles the deck, deals each seat and turns the first number card up
void DealOneCards(OneCardGameRoom& room, util::Rng& rng, uint8_t seat_count);
// Refills an empty pile from the grave under the top card (reshuffled)
[[nodiscard]] std::optional<OneCardHeld> DrawOneCard(OneCardGameRoom& room,
                                                     util::Rng& rng,
                                                     bool& reshuffled);
[[nodiscard]] std::optional<OneCardHeld> TakeOneCard(OneCardSeat& seat,
                                                     uint32_t sn);
// Puts the card on the grave, on top or under the top card
void PutOneCard(OneCardGameRoom& room, uint8_t face, bool below_top);
// A seat that leaves the game returns its hand to the bottom of the pile
void ReturnOneCardHand(OneCardGameRoom& room, OneCardSeat& seat);
// The next seat still in the game from the given seat, in turn direction
[[nodiscard]] uint8_t NextOneCardSeat(const OneCardGameRoom& room,
                                      uint8_t from);
[[nodiscard]] uint8_t ActiveOneCardSeats(const OneCardGameRoom& room);

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_BOARD_GAME_ONE_CARD_H_
