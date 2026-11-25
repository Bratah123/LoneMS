#include "game/mini_room/board_game/one_card.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/character/character_records.h"
#include "game/constants/social/mini_room_constants.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field_instance.h"
#include "game/field/star_planet/board_game_run.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/mini_room/mini_room.h"
#include "game/star_planet/star_planet.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packets/mini_room/board_game_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"

namespace lonems::game::mini_room {

namespace {

constexpr uint8_t kOneCardColoredDeck =
    static_cast<uint8_t>(kOneCardColors * kOneCardColoredFaces);

bool IsOneCardNumber(const OneCardType type) {
  return std::to_underlying(type) <= std::to_underlying(OneCardType::kNumber6);
}

uint32_t TakeOneCardSn(OneCardGameRoom& room) {
  if (room.next_sn == 0) {
    room.next_sn = 1;
  }
  return room.next_sn++;
}

void ShuffleOneCards(std::span<uint8_t> cards, util::Rng& rng) {
  for (size_t index = cards.size(); index > 1; --index) {
    const auto other =
        static_cast<size_t>(rng.NextInt(0, static_cast<int32_t>(index - 1)));
    std::swap(cards[index - 1], cards[other]);
  }
}

}  // namespace

void OneCardTemplate::Encode(net::OutPacket& packet) const {
  packet.Encode1(std::to_underlying(color));
  packet.Encode1(std::to_underlying(type));
}

OneCardTemplate OneCardFace(const uint8_t face) {
  if (face >= kOneCardColoredDeck) {
    return {.color = OneCardColor::kBlack, .type = OneCardType::kHero};
  }
  return {.color = static_cast<OneCardColor>(face / kOneCardColoredFaces),
          .type = static_cast<OneCardType>(face % kOneCardColoredFaces)};
}

std::optional<OneCardHero> HeroOf(const OneCardTemplate card) {
  if (card.type != OneCardType::kHero) {
    return std::nullopt;
  }
  switch (card.color) {
    case OneCardColor::kRed:
      return OneCardHero::kOz;
    case OneCardColor::kYellow:
      return OneCardHero::kHawkeye;
    case OneCardColor::kBlue:
      return OneCardHero::kMihile;
    case OneCardColor::kGreen:
      return OneCardHero::kIrena;
    case OneCardColor::kBlack:
      return OneCardHero::kEckhart;
  }
  return std::nullopt;
}

int32_t OneCardAttackOf(const OneCardTemplate card) {
  switch (card.type) {
    case OneCardType::kAttack2:
      return kOneCardAttack2Cards;
    case OneCardType::kAttack3:
      return kOneCardAttack3Cards;
    case OneCardType::kHero:
      return HeroOf(card) == OneCardHero::kOz ? kOneCardOzCards : 0;
    default:
      return 0;
  }
}

bool CanPlayOneCard(const OneCardGameRoom& room, const OneCardTemplate card) {
  const std::optional<OneCardHero> hero = HeroOf(card);
  if (hero == OneCardHero::kEckhart) {
    return true;
  }
  if (room.attack > 0) {
    return hero == OneCardHero::kMihile ||
           (room.attack_value > 0 &&
            OneCardAttackOf(card) >= room.attack_value);
  }
  return card.color == room.color || card.type == room.type;
}

size_t OneCardPlayable(const OneCardGameRoom& room, const uint8_t seat,
                       const std::span<uint32_t> out) {
  size_t count = 0;
  for (const OneCardHeld& held : room.seats[seat].cards()) {
    if (count < out.size() && CanPlayOneCard(room, OneCardFace(held.face))) {
      out[count++] = held.sn;
    }
  }
  return count;
}

int32_t OneCardDrawCount(const OneCardGameRoom& room) {
  return room.attack > 0 ? room.attack : 1;
}

bool CanDrawOneCard(const OneCardGameRoom& room, const uint8_t seat) {
  const OneCardSeat& player = room.seats[seat];
  if ((room.attack > 0 && player.shield) ||
      player.hand_count + OneCardDrawCount(room) < kOneCardBustHand) {
    return true;
  }
  std::array<uint32_t, kOneCardBustHand> playable{};
  return OneCardPlayable(room, seat, playable) == 0;
}

void DealOneCards(OneCardGameRoom& room, util::Rng& rng,
                  const uint8_t seat_count) {
  room.seat_count = std::min(seat_count, kOneCardMaxSeats);
  room.pile_count = static_cast<uint8_t>(kOneCardDeckSize);
  for (uint8_t face = 0; face < room.pile_count; ++face) {
    room.pile[face] = face;
  }
  ShuffleOneCards(std::span(room.pile).first(room.pile_count), rng);
  room.grave_count = 0;
  bool reshuffled = false;
  for (uint8_t round = 0; round < kOneCardDealCount; ++round) {
    for (uint8_t seat = 0; seat < room.seat_count; ++seat) {
      OneCardSeat& player = room.seats[seat];
      if (player.out) {
        continue;
      }
      if (const std::optional<OneCardHeld> card =
              DrawOneCard(room, rng, reshuffled)) {
        player.hand[player.hand_count++] = *card;
      }
    }
  }
  for (uint8_t index = room.pile_count; index > 0; --index) {
    const uint8_t face = room.pile[index - 1];
    if (IsOneCardNumber(OneCardFace(face).type)) {
      std::swap(room.pile[index - 1], room.pile[room.pile_count - 1]);
      break;
    }
  }
  const uint8_t top = room.pile[--room.pile_count];
  PutOneCard(room, top, false);
  room.color = OneCardFace(top).color;
  room.type = OneCardFace(top).type;
}

std::optional<OneCardHeld> DrawOneCard(OneCardGameRoom& room, util::Rng& rng,
                                       bool& reshuffled) {
  if (room.pile_count == 0 && room.grave_count > 1) {
    const uint8_t under = room.grave_count - 1;
    std::copy_n(room.grave.begin(), under, room.pile.begin());
    room.pile_count = under;
    room.grave[0] = room.grave[under];
    room.grave_count = 1;
    ShuffleOneCards(std::span(room.pile).first(room.pile_count), rng);
    reshuffled = true;
  }
  if (room.pile_count == 0) {
    return std::nullopt;
  }
  return OneCardHeld{.sn = TakeOneCardSn(room),
                     .face = room.pile[--room.pile_count]};
}

std::optional<OneCardHeld> TakeOneCard(OneCardSeat& seat, const uint32_t sn) {
  const auto cards = std::span(seat.hand).first(seat.hand_count);
  const auto found = std::ranges::find(cards, sn, &OneCardHeld::sn);
  if (sn == 0 || found == cards.end()) {
    return std::nullopt;
  }
  const OneCardHeld card = *found;
  std::shift_left(found, cards.end(), 1);
  --seat.hand_count;
  return card;
}

void PutOneCard(OneCardGameRoom& room, const uint8_t face,
                const bool below_top) {
  if (room.grave_count >= kOneCardDeckSize) {
    return;
  }
  if (below_top && room.grave_count > 0) {
    room.grave[room.grave_count] = room.grave[room.grave_count - 1];
    room.grave[room.grave_count - 1] = face;
  } else {
    room.grave[room.grave_count] = face;
  }
  ++room.grave_count;
}

void ReturnOneCardHand(OneCardGameRoom& room, OneCardSeat& seat) {
  const uint8_t count = seat.hand_count;
  if (count == 0 ||
      std::cmp_greater(room.pile_count + count, kOneCardDeckSize)) {
    seat.hand_count = 0;
    return;
  }
  std::copy_backward(room.pile.begin(), room.pile.begin() + room.pile_count,
                     room.pile.begin() + room.pile_count + count);
  for (uint8_t index = 0; index < count; ++index) {
    room.pile[index] = seat.hand[index].face;
  }
  room.pile_count = static_cast<uint8_t>(room.pile_count + count);
  seat.hand_count = 0;
}

uint8_t NextOneCardSeat(const OneCardGameRoom& room, const uint8_t from) {
  if (room.seat_count == 0) {
    return from;
  }
  uint8_t seat = from;
  for (uint8_t step = 0; step < room.seat_count; ++step) {
    seat = room.clockwise ? static_cast<uint8_t>((seat + 1) % room.seat_count)
                          : static_cast<uint8_t>((seat + room.seat_count - 1) %
                                                 room.seat_count);
    if (!room.seats[seat].out) {
      return seat;
    }
  }
  return from;
}

uint8_t ActiveOneCardSeats(const OneCardGameRoom& room) {
  return static_cast<uint8_t>(
      std::ranges::count_if(std::span(room.seats).first(room.seat_count),
                            [](const OneCardSeat& seat) { return !seat.out; }));
}

}  // namespace lonems::game::mini_room

namespace lonems::game::field::star_planet {

namespace {

namespace one_card_packets = net::packets::board_game;
namespace one_card_screens = net::packets::board_game::one_card_screen;
using constants::MiniRoomAction;
using mini_room::OneCardColor;
using mini_room::OneCardGameRoom;
using mini_room::OneCardHeld;
using mini_room::OneCardHero;
using mini_room::OneCardPhase;
using mini_room::OneCardSeat;
using mini_room::OneCardTemplate;
using mini_room::OneCardType;

constexpr std::string_view kOneCardOpenTimer = "oneCardOpen";
constexpr std::string_view kOneCardTurnTimer = "oneCardTurn";
constexpr std::string_view kOneCardColorTimer = "oneCardColor";
constexpr std::string_view kOneCardTimeUpTimer = "oneCardTimeUp";
// OnPutCardResult 0xB9DD80: character 0 takes no card from any fan
constexpr uint32_t kOneCardTableCharacter = 0;
// PlaceGrave 0xB99230 drops the serial from the own hand, none for the table
constexpr uint32_t kOneCardTableSn = 0;
// StringPool 12295, loaded by no client code
constexpr std::string_view kOneCardIdleDrawText =
    "You did nothing, so you drew a card and ended your turn.";
// StringPool 12294, loaded by no client code
constexpr std::string_view kOneCardTimeUpText =
    "The ranking will assigned because 10 minutes have passed.";
// StringPool 12299, loaded by no client code
constexpr std::string_view kOneCardTooFewText =
    "The game will end due to a lack of participants.";
constexpr std::array<OneCardColor, 4> kOneCardChangeColors{
    OneCardColor::kRed, OneCardColor::kYellow, OneCardColor::kBlue,
    OneCardColor::kGreen};
// COneCardButton::ChangeColor 0xB9BDB0 has Irena art in red, yellow, blue only
constexpr std::array<OneCardColor, 3> kOneCardIrenaColors{
    OneCardColor::kRed, OneCardColor::kYellow, OneCardColor::kBlue};

std::string_view OneCardHeroScreen(const OneCardHero hero) {
  switch (hero) {
    case OneCardHero::kOz:
      return one_card_screens::kOz;
    case OneCardHero::kHawkeye:
      return one_card_screens::kHawkeye;
    case OneCardHero::kMihile:
      return one_card_screens::kMihile;
    case OneCardHero::kIrena:
      return one_card_screens::kIrena;
    case OneCardHero::kEckhart:
      return one_card_screens::kEckhart;
  }
  return one_card_screens::kOz;
}

uint8_t ClampOneCardCount(const int32_t count) {
  return static_cast<uint8_t>(std::clamp(count, 0, 255));
}

// COneCardGameRoomDlg, Star Planet game 1
class OneCardRun final : public BoardGameRun {
 public:
  explicit OneCardRun(StarPlanetRunStart start)
      : BoardGameRun(std::move(start),
                     constants::MiniRoomType::kOneCardGameRoom,
                     mini_room::kOneCardMinSeats) {}

 protected:
  [[nodiscard]] mini_room::MiniRoomDetail MakeRoomDetail() const override {
    return OneCardGameRoom{};
  }
  void OnGameOpen(FieldInstance& instance) override;
  void OnGameRequest(FieldInstance& instance, uint8_t seat,
                     MiniRoomAction action, net::InPacket& packet) override;
  void OnSeatGone(FieldInstance& instance, uint8_t seat) override;
  void OnBoardTimer(FieldInstance& instance, std::string_view name) override;

 private:
  [[nodiscard]] OneCardGameRoom* Table(const FieldInstance& instance) const;
  [[nodiscard]] bool SeatActive(const OneCardGameRoom& table,
                                uint8_t seat) const;
  void OnUiOpen(FieldInstance& instance, uint8_t seat);
  void OnPutCard(FieldInstance& instance, uint8_t seat, uint32_t sn);
  void OnGetCard(FieldInstance& instance, uint8_t seat);
  void OnChangeColor(FieldInstance& instance, uint8_t seat, uint8_t color);
  void OnEmotion(FieldInstance& instance, uint8_t seat, uint32_t button);
  void OnTurnTimeOut(FieldInstance& instance);
  void Start(FieldInstance& instance);
  void BeginTurn(FieldInstance& instance);
  // The current turn as 170, to one seat or to all
  void SendTurn(const FieldInstance& instance,
                std::optional<uint8_t> only) const;
  void RefusePut(const FieldInstance& instance, uint8_t seat) const;
  void ApplyCard(FieldInstance& instance, uint8_t seat, OneCardTemplate card);
  void EndTurn(FieldInstance& instance, uint8_t seat, bool skip, bool again);
  void StartColorChoice(FieldInstance& instance, uint8_t seat, bool irena);
  void ApplyColor(FieldInstance& instance, OneCardColor color);
  // The attack stack or one card, or Mihile's shield taking the attack
  void TakeDraw(FieldInstance& instance, uint8_t seat);
  void DrawCards(FieldInstance& instance, uint8_t seat, int32_t count);
  void Bust(FieldInstance& instance, uint8_t seat);
  void EndIfTooFew(FieldInstance& instance);
  // Ranks by cards left, then turn order from the winner or current seat
  void Rank(FieldInstance& instance, std::optional<uint8_t> winner);
  void SendText(const FieldInstance& instance, std::optional<uint8_t> seat,
                std::string_view text) const;

  std::chrono::steady_clock::time_point turn_deadline_;
};

OneCardGameRoom* OneCardRun::Table(const FieldInstance& instance) const {
  mini_room::MiniRoom* room = Room(instance);
  return room != nullptr ? room->one_card() : nullptr;
}

bool OneCardRun::SeatActive(const OneCardGameRoom& table,
                            const uint8_t seat) const {
  return seat < table.seat_count && !table.seats[seat].out &&
         seat_present(seat);
}

void OneCardRun::OnGameOpen(FieldInstance& instance) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr) {
    AbortBoardGame(instance);
    return;
  }
  table->seat_count = static_cast<uint8_t>(
      std::min<size_t>(seats().size(), mini_room::kOneCardMaxSeats));
  table->phase = OneCardPhase::kOpening;
  instance.SetTimer(kOneCardOpenTimer,
                    std::chrono::seconds(data().enter_grace_seconds),
                    FieldClock::now());
}

void OneCardRun::OnGameRequest(FieldInstance& instance, const uint8_t seat,
                               const MiniRoomAction action,
                               net::InPacket& packet) {
  switch (action) {
    case MiniRoomAction::kOneCardUiOpenAck:
      if (packet.remaining() == 0) {
        OnUiOpen(instance, seat);
      }
      return;
    case MiniRoomAction::kOneCardRequest: {
      const auto request =
          static_cast<one_card_packets::OneCardRequest>(packet.Decode1());
      if (request == one_card_packets::OneCardRequest::kPutCard) {
        const uint32_t sn = packet.Decode4();
        if (packet.failed() || packet.remaining() != 0) {
          RefusePut(instance, seat);
          return;
        }
        OnPutCard(instance, seat, sn);
      } else if (request == one_card_packets::OneCardRequest::kGetCard) {
        OnGetCard(instance, seat);
      } else if (request == one_card_packets::OneCardRequest::kChangeColor) {
        const uint8_t color = packet.Decode1();
        OnChangeColor(
            instance, seat,
            packet.failed() ? std::to_underlying(OneCardColor::kBlack) : color);
      } else {
        RefusePut(instance, seat);
      }
      return;
    }
    case MiniRoomAction::kOneCardEmotionRequest: {
      std::ignore = packet.Decode4();
      const uint32_t button = packet.Decode4();
      OnEmotion(instance, seat, packet.failed() ? 0 : button);
      return;
    }
    default:
      util::LogDebug("[StarPlanet] One Card seat {} sent action {}", seat,
                     std::to_underlying(action));
      SendToSeat(instance, seat,
                 net::packets::wvs_context::SetExclRequestSent());
      return;
  }
}

void OneCardRun::OnUiOpen(FieldInstance& instance, const uint8_t seat) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr || table->phase != OneCardPhase::kOpening ||
      seat >= table->seat_count) {
    return;
  }
  table->seats[seat].ui_open = true;
  for (uint8_t index = 0; index < table->seat_count; ++index) {
    if (seat_present(index) && !table->seats[index].ui_open) {
      return;
    }
  }
  Start(instance);
}

void OneCardRun::Start(FieldInstance& instance) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr || table->phase != OneCardPhase::kOpening) {
    return;
  }
  instance.CancelTimer(kOneCardOpenTimer);
  std::array<one_card_packets::OneCardSlotScore, mini_room::kOneCardMaxSeats>
      scores{};
  size_t score_count = 0;
  for (uint8_t seat = 0; seat < table->seat_count; ++seat) {
    const user::User* user = SeatUser(instance, seat);
    table->seats[seat].out = !seat_present(seat) || user == nullptr;
    if (user == nullptr) {
      continue;
    }
    const character::StarPlanetGameRecord* record =
        game::star_planet::FindStarPlanetGame(
            user->character_data().records(),
            constants::StarPlanetMiniGame::kOneCard);
    scores[score_count++] = {
        .character_id = user->character_id(),
        .play_count = record != nullptr ? record->play_count : 0,
        .win_count = record != nullptr ? record->win_count : 0,
        .customizing = record != nullptr ? record->option_selected : 0};
  }
  if (ActiveOneCardSeats(*table) < mini_room::kOneCardMinSeats) {
    AbortBoardGame(instance);
    return;
  }
  SendToSeats(instance, one_card_packets::OneCardStart(
                            std::span(scores).first(score_count)));
  mini_room::DealOneCards(*table, rng(), table->seat_count);
  SendToSeats(instance, one_card_packets::OneCardDeckEffect(
                            one_card_packets::OneCardEffect::kShuffle));
  for (uint8_t seat = 0; seat < table->seat_count; ++seat) {
    const OneCardSeat& player = table->seats[seat];
    if (player.out) {
      continue;
    }
    const uint32_t id = seats()[seat];
    SendToSeat(instance, seat,
               one_card_packets::OneCardGetCardResult(id, player.cards()));
    SendToSeats(
        instance,
        one_card_packets::OneCardGetCardResultHidden(id, player.hand_count),
        seat);
  }
  const uint8_t top = table->grave[table->grave_count - 1];
  SendToSeats(instance, one_card_packets::OneCardPutCardResult(
                            kOneCardTableCharacter, kOneCardTableSn,
                            mini_room::OneCardFace(top), false));
  table->phase = OneCardPhase::kTurn;
  table->clockwise = true;
  table->current = mini_room::NextOneCardSeat(*table, table->seat_count - 1);
  instance.SetTimer(kOneCardTimeUpTimer, mini_room::kOneCardTimeLimit,
                    FieldClock::now());
  util::LogInfo("[StarPlanet] instance {} One Card dealt to {} players",
                instance.id(), ActiveOneCardSeats(*table));
  BeginTurn(instance);
}

void OneCardRun::BeginTurn(FieldInstance& instance) {
  turn_deadline_ =
      std::chrono::steady_clock::now() + mini_room::kOneCardTurnTime;
  SendTurn(instance, std::nullopt);
  instance.SetTimer(kOneCardTurnTimer,
                    mini_room::kOneCardTurnTime + mini_room::kOneCardTimerGrace,
                    FieldClock::now());
}

void OneCardRun::SendTurn(const FieldInstance& instance,
                          const std::optional<uint8_t> only) const {
  const OneCardGameRoom* table = Table(instance);
  if (table == nullptr || table->phase != OneCardPhase::kTurn) {
    return;
  }
  const uint8_t current = table->current;
  const auto left = std::chrono::ceil<std::chrono::seconds>(
      turn_deadline_ - std::chrono::steady_clock::now());
  const auto seconds = static_cast<uint8_t>(std::clamp<int64_t>(
      left.count(), 1, mini_room::kOneCardTurnTime.count()));
  std::array<uint32_t, mini_room::kOneCardBustHand> playable{};
  const size_t count = mini_room::OneCardPlayable(*table, current, playable);
  const bool can_draw = mini_room::CanDrawOneCard(*table, current);
  const uint32_t id = seats()[current];
  if (!only || *only == current) {
    SendToSeat(instance, current,
               one_card_packets::OneCardUserPossibleAction(
                   seconds, id, can_draw, table->clockwise,
                   std::span(playable).first(count)));
  }
  const net::OutPacket others = one_card_packets::OneCardUserPossibleAction(
      seconds, id, can_draw, table->clockwise, {});
  if (only) {
    if (*only != current) {
      SendToSeat(instance, *only, others);
    }
    return;
  }
  SendToSeats(instance, others, current);
}

void OneCardRun::RefusePut(const FieldInstance& instance,
                           const uint8_t seat) const {
  SendToSeat(instance, seat, net::packets::wvs_context::SetExclRequestSent());
  SendTurn(instance, seat);
}

void OneCardRun::OnPutCard(FieldInstance& instance, const uint8_t seat,
                           const uint32_t sn) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr || table->phase != OneCardPhase::kTurn ||
      table->current != seat || !SeatActive(*table, seat)) {
    RefusePut(instance, seat);
    return;
  }
  OneCardSeat& player = table->seats[seat];
  const auto cards = player.cards();
  const auto found = std::ranges::find(cards, sn, &OneCardHeld::sn);
  if (found == cards.end() ||
      !mini_room::CanPlayOneCard(*table, mini_room::OneCardFace(found->face))) {
    util::LogDebug("[StarPlanet] One Card seat {} put {} refused", seat, sn);
    RefusePut(instance, seat);
    return;
  }
  const std::optional<OneCardHeld> taken = mini_room::TakeOneCard(player, sn);
  if (!taken) {
    RefusePut(instance, seat);
    return;
  }
  const OneCardHeld card = *taken;
  player.idle_turns = 0;
  instance.CancelTimer(kOneCardTurnTimer);
  const OneCardTemplate face = mini_room::OneCardFace(card.face);
  const std::optional<OneCardHero> hero = mini_room::HeroOf(face);
  const bool below_top = hero == OneCardHero::kEckhart;
  mini_room::PutOneCard(*table, card.face, below_top);
  if (!below_top) {
    table->color_chosen = false;
  }
  SendToSeats(instance, one_card_packets::OneCardPutCardResult(
                            seats()[seat], card.sn, face, below_top));
  if (hero) {
    SendToSeats(instance, one_card_packets::OneCardScreenEffect(
                              OneCardHeroScreen(*hero)));
  }
  ApplyCard(instance, seat, face);
}

void OneCardRun::ApplyCard(FieldInstance& instance, const uint8_t seat,
                           const OneCardTemplate card) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr) {
    return;
  }
  const std::optional<OneCardHero> hero = mini_room::HeroOf(card);
  const uint32_t id = seats()[seat];
  if (hero != OneCardHero::kEckhart) {
    table->color = card.color;
    table->type = card.type;
  }
  if (const int32_t attack = mini_room::OneCardAttackOf(card); attack > 0) {
    table->attack += attack;
    table->attack_value = attack;
    SendToSeats(instance, one_card_packets::OneCardFlameEffect(
                              ClampOneCardCount(attack)));
  }
  bool skip = false;
  bool again = false;
  std::optional<bool> choose_irena;
  switch (card.type) {
    case OneCardType::kJump:
      skip = true;
      break;
    case OneCardType::kOneMore:
      again = true;
      break;
    case OneCardType::kGoBack:
      table->clockwise = !table->clockwise;
      SendToSeats(instance, one_card_packets::OneCardScreenEffect(
                                one_card_screens::kReverseTurn));
      break;
    case OneCardType::kChange:
      choose_irena = false;
      break;
    default:
      break;
  }
  if (hero == OneCardHero::kMihile) {
    SendToSeats(instance, one_card_packets::OneCardShieldEffect(
                              one_card_packets::OneCardEffect::kDefense, id));
    table->seats[seat].shield = table->attack == 0;
    if (table->attack > 0) {
      table->attack = 0;
      table->attack_value = 0;
      SendToSeats(instance,
                  one_card_packets::OneCardShieldEffect(
                      one_card_packets::OneCardEffect::kBreakDefense, id));
    }
  } else if (hero == OneCardHero::kHawkeye) {
    for (uint8_t other = 0; other < table->seat_count; ++other) {
      if (other != seat && SeatActive(*table, other)) {
        DrawCards(instance, other, mini_room::kOneCardHawkeyeDraw);
        table = Table(instance);
        if (table == nullptr || table->phase == OneCardPhase::kEnded) {
          return;
        }
      }
    }
  } else if (hero == OneCardHero::kIrena) {
    OneCardSeat& player = table->seats[seat];
    std::array<OneCardHeld, mini_room::kOneCardBustHand> greens{};
    size_t green_count = 0;
    for (const OneCardHeld& held : player.cards()) {
      if (mini_room::OneCardFace(held.face).color == OneCardColor::kGreen) {
        greens[green_count++] = held;
      }
    }
    for (const OneCardHeld& green : std::span(greens).first(green_count)) {
      std::ignore = mini_room::TakeOneCard(player, green.sn);
      mini_room::PutOneCard(*table, green.face, true);
      SendToSeats(instance,
                  one_card_packets::OneCardPutCardResult(
                      id, green.sn, mini_room::OneCardFace(green.face), true));
    }
    choose_irena = true;
  }
  const OneCardSeat& player = table->seats[seat];
  if (player.hand_count == 0) {
    Rank(instance, seat);
    return;
  }
  if (player.hand_count == 1) {
    SendToSeats(instance, one_card_packets::OneCardScreenEffect(
                              one_card_screens::kLastCard));
  }
  if (choose_irena) {
    StartColorChoice(instance, seat, *choose_irena);
    return;
  }
  EndTurn(instance, seat, skip, again);
}

void OneCardRun::EndTurn(FieldInstance& instance, const uint8_t seat,
                         const bool skip, const bool again) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr || table->phase == OneCardPhase::kEnded) {
    return;
  }
  uint8_t next = seat;
  if (!again || table->seats[seat].out) {
    next = mini_room::NextOneCardSeat(*table, seat);
    if (skip) {
      next = mini_room::NextOneCardSeat(*table, next);
    }
  }
  table->current = next;
  table->phase = OneCardPhase::kTurn;
  BeginTurn(instance);
}

void OneCardRun::StartColorChoice(FieldInstance& instance, const uint8_t seat,
                                  const bool irena) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr) {
    return;
  }
  table->phase = OneCardPhase::kChoosingColor;
  table->choosing_irena = irena;
  const std::span<const OneCardColor> colors =
      irena ? std::span<const OneCardColor>(kOneCardIrenaColors)
            : std::span<const OneCardColor>(kOneCardChangeColors);
  SendToSeat(
      instance, seat,
      one_card_packets::OneCardChangeColorRequest(
          static_cast<uint32_t>(mini_room::kOneCardColorTime.count()), colors));
  instance.SetTimer(
      kOneCardColorTimer,
      mini_room::kOneCardColorTime + mini_room::kOneCardTimerGrace,
      FieldClock::now());
}

void OneCardRun::OnChangeColor(FieldInstance& instance, const uint8_t seat,
                               const uint8_t color) {
  OneCardGameRoom* table = Table(instance);
  const auto chosen = static_cast<OneCardColor>(color);
  const bool allowed =
      table != nullptr && table->phase == OneCardPhase::kChoosingColor &&
      table->current == seat &&
      std::ranges::contains(
          table->choosing_irena
              ? std::span<const OneCardColor>(kOneCardIrenaColors)
              : std::span<const OneCardColor>(kOneCardChangeColors),
          chosen);
  if (!allowed) {
    if (table != nullptr && table->color_chosen) {
      SendToSeat(instance, seat,
                 one_card_packets::OneCardChangeColorResult(
                     table->color_from_irena, table->color));
    } else {
      SendToSeat(instance, seat,
                 net::packets::wvs_context::SetExclRequestSent());
    }
    return;
  }
  table->seats[seat].idle_turns = 0;
  ApplyColor(instance, chosen);
}

void OneCardRun::ApplyColor(FieldInstance& instance, const OneCardColor color) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr) {
    return;
  }
  instance.CancelTimer(kOneCardColorTimer);
  table->color = color;
  table->color_chosen = true;
  table->color_from_irena = table->choosing_irena;
  SendToSeats(instance, one_card_packets::OneCardChangeColorResult(
                            table->choosing_irena, color));
  table->phase = OneCardPhase::kTurn;
  EndTurn(instance, table->current, false, false);
}

void OneCardRun::OnGetCard(FieldInstance& instance, const uint8_t seat) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr || table->phase != OneCardPhase::kTurn ||
      table->current != seat || !SeatActive(*table, seat) ||
      !mini_room::CanDrawOneCard(*table, seat)) {
    SendTurn(instance, seat);
    return;
  }
  table->seats[seat].idle_turns = 0;
  instance.CancelTimer(kOneCardTurnTimer);
  TakeDraw(instance, seat);
  EndTurn(instance, seat, false, false);
}

void OneCardRun::TakeDraw(FieldInstance& instance, const uint8_t seat) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr) {
    return;
  }
  OneCardSeat& player = table->seats[seat];
  if (table->attack > 0 && player.shield) {
    player.shield = false;
    table->attack = 0;
    table->attack_value = 0;
    SendToSeats(instance, one_card_packets::OneCardShieldEffect(
                              one_card_packets::OneCardEffect::kBreakDefense,
                              seats()[seat]));
    return;
  }
  const int32_t count = mini_room::OneCardDrawCount(*table);
  table->attack = 0;
  table->attack_value = 0;
  DrawCards(instance, seat, count);
}

void OneCardRun::DrawCards(FieldInstance& instance, const uint8_t seat,
                           const int32_t count) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr) {
    return;
  }
  OneCardSeat& player = table->seats[seat];
  std::array<OneCardHeld, mini_room::kOneCardBustHand> drawn{};
  size_t drawn_count = 0;
  bool reshuffled = false;
  while (std::cmp_less(drawn_count, count) &&
         player.hand_count < mini_room::kOneCardBustHand) {
    const std::optional<OneCardHeld> card =
        mini_room::DrawOneCard(*table, rng(), reshuffled);
    if (!card) {
      break;
    }
    player.hand[player.hand_count++] = *card;
    drawn[drawn_count++] = *card;
  }
  if (reshuffled) {
    SendToSeats(instance, one_card_packets::OneCardDeckEffect(
                              one_card_packets::OneCardEffect::kShuffle));
  }
  if (drawn_count > 0) {
    const uint32_t id = seats()[seat];
    SendToSeat(instance, seat,
               one_card_packets::OneCardGetCardResult(
                   id, std::span(drawn).first(drawn_count)));
    SendToSeats(instance,
                one_card_packets::OneCardGetCardResultHidden(
                    id, static_cast<uint8_t>(drawn_count)),
                seat);
  }
  if (player.hand_count >= mini_room::kOneCardBustHand) {
    Bust(instance, seat);
  }
}

void OneCardRun::Bust(FieldInstance& instance, const uint8_t seat) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr) {
    return;
  }
  OneCardSeat& player = table->seats[seat];
  player.out = true;
  player.busted = true;
  player.shield = false;
  player.bust_order = ++table->busts;
  mini_room::ReturnOneCardHand(*table, player);
  SendToSeats(instance,
              one_card_packets::OneCardBankruptEffect(seats()[seat], false));
  util::LogInfo("[StarPlanet] instance {} One Card: {} busted", instance.id(),
                seats()[seat]);
  EndIfTooFew(instance);
}

void OneCardRun::EndIfTooFew(FieldInstance& instance) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr || table->phase == OneCardPhase::kEnded ||
      ActiveOneCardSeats(*table) >= mini_room::kOneCardMinSeats) {
    return;
  }
  SendText(instance, std::nullopt, kOneCardTooFewText);
  std::optional<uint8_t> last;
  for (uint8_t seat = 0; seat < table->seat_count; ++seat) {
    if (!table->seats[seat].out) {
      last = seat;
    }
  }
  Rank(instance, last);
}

void OneCardRun::OnEmotion(FieldInstance& instance, const uint8_t seat,
                           const uint32_t button) {
  OneCardGameRoom* table = Table(instance);
  const auto now = std::chrono::steady_clock::now();
  if (table == nullptr || seat >= table->seat_count ||
      button < one_card_packets::kOneCardEmotionButtonFirst ||
      button >= one_card_packets::kOneCardEmotionButtonFirst +
                    one_card_packets::kOneCardEmotionCount ||
      now - table->seats[seat].last_emotion <
          mini_room::kOneCardEmotionInterval) {
    SendToSeat(instance, seat, net::packets::wvs_context::SetExclRequestSent());
    return;
  }
  table->seats[seat].last_emotion = now;
  SendToSeats(instance,
              one_card_packets::OneCardEmotionResult(
                  seats()[seat],
                  button - one_card_packets::kOneCardEmotionButtonFirst));
}

void OneCardRun::OnSeatGone(FieldInstance& instance, const uint8_t seat) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr || seat >= table->seat_count ||
      table->phase == OneCardPhase::kEnded || table->seats[seat].out) {
    return;
  }
  OneCardSeat& player = table->seats[seat];
  const bool was_current = table->current == seat;
  player.out = true;
  player.shield = false;
  mini_room::ReturnOneCardHand(*table, player);
  if (table->phase == OneCardPhase::kOpening) {
    if (ActiveOneCardSeats(*table) < mini_room::kOneCardMinSeats) {
      AbortBoardGame(instance);
      return;
    }
    OnUiOpen(instance, seat);
    return;
  }
  SendToSeats(instance,
              one_card_packets::OneCardBankruptEffect(seats()[seat], true),
              seat);
  if (ActiveOneCardSeats(*table) < mini_room::kOneCardMinSeats) {
    EndIfTooFew(instance);
    return;
  }
  if (!was_current) {
    return;
  }
  if (table->phase == OneCardPhase::kChoosingColor) {
    const std::span<const OneCardColor> colors =
        table->choosing_irena
            ? std::span<const OneCardColor>(kOneCardIrenaColors)
            : std::span<const OneCardColor>(kOneCardChangeColors);
    ApplyColor(instance, colors[static_cast<size_t>(rng().NextInt(
                             0, static_cast<int32_t>(colors.size()) - 1))]);
    return;
  }
  instance.CancelTimer(kOneCardTurnTimer);
  EndTurn(instance, seat, false, false);
}

void OneCardRun::OnBoardTimer(FieldInstance& instance,
                              const std::string_view name) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr) {
    return;
  }
  if (name == kOneCardOpenTimer) {
    Start(instance);
  } else if (name == kOneCardTurnTimer && table->phase == OneCardPhase::kTurn) {
    OnTurnTimeOut(instance);
  } else if (name == kOneCardColorTimer &&
             table->phase == OneCardPhase::kChoosingColor) {
    const std::span<const OneCardColor> colors =
        table->choosing_irena
            ? std::span<const OneCardColor>(kOneCardIrenaColors)
            : std::span<const OneCardColor>(kOneCardChangeColors);
    ApplyColor(instance, colors[static_cast<size_t>(rng().NextInt(
                             0, static_cast<int32_t>(colors.size()) - 1))]);
  } else if (name == kOneCardTimeUpTimer &&
             table->phase != OneCardPhase::kEnded &&
             table->phase != OneCardPhase::kOpening) {
    SendText(instance, std::nullopt, kOneCardTimeUpText);
    Rank(instance, std::nullopt);
  }
}

void OneCardRun::OnTurnTimeOut(FieldInstance& instance) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr) {
    return;
  }
  const uint8_t seat = table->current;
  OneCardSeat& player = table->seats[seat];
  if (++player.idle_turns >= mini_room::kOneCardMaxIdleTurns) {
    util::LogInfo("[StarPlanet] instance {} One Card: {} idle for {} turns",
                  instance.id(), seats()[seat], player.idle_turns);
    if (SeatUser(instance, seat) != nullptr) {
      ExitSeat(instance, seat);
    } else {
      OnSeatGone(instance, seat);
    }
    return;
  }
  SendText(instance, seat, kOneCardIdleDrawText);
  TakeDraw(instance, seat);
  EndTurn(instance, seat, false, false);
}

void OneCardRun::Rank(FieldInstance& instance,
                      const std::optional<uint8_t> winner) {
  OneCardGameRoom* table = Table(instance);
  if (table == nullptr || table->phase == OneCardPhase::kEnded) {
    return;
  }
  table->phase = OneCardPhase::kEnded;
  instance.CancelTimer(kOneCardTurnTimer);
  instance.CancelTimer(kOneCardColorTimer);
  instance.CancelTimer(kOneCardTimeUpTimer);
  const uint8_t anchor = winner.value_or(table->current);
  const auto distance = [&](const uint8_t seat) {
    const int32_t count = table->seat_count;
    const int32_t steps = table->clockwise ? seat - anchor : anchor - seat;
    return ((steps % count) + count) % count;
  };
  const auto ahead = [&](const uint8_t left, const uint8_t right) {
    const OneCardSeat& a = table->seats[left];
    const OneCardSeat& b = table->seats[right];
    if (a.out != b.out) {
      return !a.out;
    }
    if (!a.out) {
      return a.hand_count != b.hand_count ? a.hand_count < b.hand_count
                                          : distance(left) < distance(right);
    }
    return a.bust_order > b.bust_order;
  };
  std::array<int32_t, mini_room::kOneCardMaxSeats> placements{};
  uint8_t first = 0;
  for (uint8_t seat = 0; seat < table->seat_count; ++seat) {
    const OneCardSeat& player = table->seats[seat];
    if (player.out && !player.busted) {
      continue;
    }
    int32_t place = 1;
    for (uint8_t other = 0; other < table->seat_count; ++other) {
      const OneCardSeat& rival = table->seats[other];
      if (other != seat && (!rival.out || rival.busted) && ahead(other, seat)) {
        ++place;
      }
    }
    placements[seat] = place;
    if (place == 1) {
      first = seat;
    }
  }
  const net::OutPacket victory =
      one_card_packets::OneCardScreenEffect(one_card_screens::kVictory);
  const net::OutPacket game_over =
      one_card_packets::OneCardScreenEffect(one_card_screens::kGameOver);
  for (uint8_t seat = 0; seat < table->seat_count; ++seat) {
    if (placements[seat] > 0) {
      SendToSeat(instance, seat, placements[seat] == 1 ? victory : game_over);
    }
  }
  util::LogInfo("[StarPlanet] instance {} One Card ended, first {}",
                instance.id(), seats()[first]);
  FinishBoardGame(instance, std::span(placements).first(table->seat_count),
                  mini_room::kOneCardResultTime);
}

void OneCardRun::SendText(const FieldInstance& instance,
                          const std::optional<uint8_t> seat,
                          const std::string_view text) const {
  const net::OutPacket packet = net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kGameDesc, text);
  if (seat) {
    SendToSeat(instance, *seat, packet);
  } else {
    SendToSeats(instance, packet);
  }
}

std::unique_ptr<StarPlanetRun> MakeOneCardRun(StarPlanetRunStart start) {
  return std::make_unique<OneCardRun>(std::move(start));
}

[[maybe_unused]] const bool kOneCardRunRegistered = RegisterStarPlanetRun(
    constants::StarPlanetMiniGame::kOneCard, &MakeOneCardRun);

}  // namespace

}  // namespace lonems::game::field::star_planet
