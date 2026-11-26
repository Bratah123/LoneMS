#include "game/field/star_planet/world_event.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/field/pool/npc_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/npc/npc.h"
#include "game/star_planet/star_planet_data.h"
#include "game/star_planet/star_planet_rewards.h"
#include "net/client_socket.h"
#include "net/packet.h"
#include "net/packets/field/field_state_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"

namespace lonems::game::field::star_planet {

namespace {

namespace fsp = net::packets::field_state;
namespace spc = constants;
using game::star_planet::StarPlanetClaimResult;
using game::star_planet::StarPlanetData;
using std::chrono::milliseconds;
using std::chrono::seconds;

// Star Bingo and RPS start after the invited players loaded the event field
constexpr seconds kWorldEventStartDelay{10};
// The result shown before the field state closes
constexpr seconds kWorldEventResultDelay{5};
constexpr int32_t kHundredBingoRound = 1;
// One bingo claim per player in this time, so a spammed button is refused
constexpr milliseconds kHundredBingoClaimInterval{2000};
// The ranks after first place that take the second bingo prize
constexpr int32_t kHundredBingoSecondTierLastRank = 10;
// The round number on the window before the first round starts
constexpr seconds kHundredRpsRoundIntro{2};
// CFieldState_HundredRps::OnGameState 0x898D40 counts 3999 ms down
constexpr milliseconds kHundredRpsCountDown{4000};
// The client selects for 10 s. One more second covers the network
constexpr seconds kHundredRpsSelectTime{11};
constexpr seconds kHundredRpsResultTime{4};
constexpr int32_t kHundredRpsHandCount = 3;
constexpr int32_t kHundredRpsFirstRound = 1;
// Rounds survived that take the second RPS prize
constexpr int32_t kHundredRpsSecondTierRounds = 3;
constexpr seconds kPhotoPoseInterval{10};
constexpr int32_t kPhotoPoseCount = 4;
// Npc.wz 1540107 and 1540108 hold summon, vanish and pose1 to pose4
constexpr std::string_view kPhotoVanishAction = "vanish";
// Plaza 340000010 floor footholds at y 514, x 199 to 536. Not seen in game
constexpr int32_t kWorldEventNpcY = 500;
constexpr int32_t kFrillyX = 260;
constexpr int32_t kRyanX = 380;
constexpr int32_t kSierraX = 480;

[[nodiscard]] constexpr uint32_t BingoLineMask(const size_t line) {
  uint32_t mask = 0;
  for (size_t index = 0; index < kBingoCardSide; ++index) {
    size_t cell = 0;
    if (line < kBingoCardSide) {
      cell = (line * kBingoCardSide) + index;
    } else if (line < 2 * kBingoCardSide) {
      cell = (index * kBingoCardSide) + (line - kBingoCardSide);
    } else if (line == 2 * kBingoCardSide) {
      cell = (index * kBingoCardSide) + index;
    } else {
      cell = (index * kBingoCardSide) + (kBingoCardSide - 1 - index);
    }
    mask |= 1U << cell;
  }
  return mask;
}

constexpr std::array<uint32_t, kBingoLineCount> kBingoLineMasks = [] {
  std::array<uint32_t, kBingoLineCount> masks{};
  for (size_t line = 0; line < kBingoLineCount; ++line) {
    masks[line] = BingoLineMask(line);
  }
  return masks;
}();

[[nodiscard]] constexpr fsp::HundredBingoLine BingoLineType(const size_t line) {
  if (line < kBingoCardSide) {
    return fsp::HundredBingoLine::kRow;
  }
  if (line < 2 * kBingoCardSide) {
    return fsp::HundredBingoLine::kColumn;
  }
  return line == 2 * kBingoCardSide ? fsp::HundredBingoLine::kDiagonal
                                    : fsp::HundredBingoLine::kAntiDiagonal;
}

template <size_t N>
void WorldEventShuffle(std::array<int32_t, N>& values, util::Rng& rng) {
  for (size_t index = values.size(); index > 1; --index) {
    const auto other =
        static_cast<size_t>(rng.NextInt(0, static_cast<int32_t>(index) - 1));
    std::swap(values[index - 1], values[other]);
  }
}

void WorldEventSendTo(const Field& field, const uint32_t character_id,
                      const net::OutPacket& packet) {
  const user::User* user = field.user_pool().Find(character_id);
  if (user != nullptr && user->has_socket()) {
    user->socket().SendPacket(packet);
  }
}

[[nodiscard]] fsp::HundredRpsResult WorldEventRpsResult(
    const fsp::HundredRpsSelect user, const fsp::HundredRpsSelect host) {
  if (user == fsp::HundredRpsSelect::kNone) {
    return fsp::HundredRpsResult::kLose;
  }
  const int32_t diff = (std::to_underlying(user) - std::to_underlying(host) +
                        kHundredRpsHandCount) %
                       kHundredRpsHandCount;
  if (diff == 0) {
    return fsp::HundredRpsResult::kDraw;
  }
  return diff == 1 ? fsp::HundredRpsResult::kWin : fsp::HundredRpsResult::kLose;
}

void AddWorldEventNpc(Field& field, const int32_t template_id,
                      const int32_t x) {
  if (field.npc_pool().FindByTemplate(template_id) != nullptr) {
    return;
  }
  const auto added = field.npc_pool().Add(
      field.field_template(),
      ScriptNpcSpawn{.template_id = template_id, .x = x, .y = kWorldEventNpcY},
      field.user_pool());
  if (!added) {
    util::LogWarn("[StarPlanet] world event NPC {} not added to field {}",
                  template_id, field.field_id());
  }
}

void RemoveWorldEventNpc(Field& field, const int32_t template_id) {
  const npc::Npc* npc = field.npc_pool().FindByTemplate(template_id);
  if (npc != nullptr) {
    field.npc_pool().Remove(npc->object_id(), field.user_pool());
  }
}

}  // namespace

HundredBingo::HundredBingo(const std::span<const uint32_t> players,
                           const StarPlanetData& rules, util::Rng& rng)
    : max_numbers_(std::clamp(rules.bingo_max_numbers, 1, kBingoNumberCount)),
      winner_cap_(std::max(rules.bingo_winners, 1)),
      star_points_(rules.bingo_star_points),
      draw_interval_(seconds{std::max(rules.bingo_draw_seconds, 1)}) {
  for (size_t index = 0; index < order_.size(); ++index) {
    order_[index] = static_cast<int32_t>(index) + 1;
  }
  WorldEventShuffle(order_, rng);
  cards_.reserve(players.size());
  for (const uint32_t character_id : players) {
    Card card;
    card.character_id = character_id;
    for (size_t column = 0; column < kBingoCardSide; ++column) {
      std::array<int32_t, kBingoNumbersPerColumn> pool{};
      for (size_t index = 0; index < pool.size(); ++index) {
        pool[index] =
            static_cast<int32_t>((column * kBingoNumbersPerColumn) + index + 1);
      }
      WorldEventShuffle(pool, rng);
      for (size_t row = 0; row < kBingoCardSide; ++row) {
        card.numbers[(row * kBingoCardSide) + column] = pool[row];
      }
    }
    cards_.push_back(card);
  }
}

void HundredBingo::Begin(const Field& field, const FieldClock::time_point now) {
  for (const Card& card : cards_) {
    WorldEventSendTo(field, card.character_id,
                     fsp::HundredBingoStartGame(card.numbers));
  }
  SendToPlayers(
      field, fsp::HundredBingoGameStatePacket(
                 fsp::HundredBingoGameState::kRoundStart, kHundredBingoRound));
  playing_ = true;
  next_draw_ = now + draw_interval_;
}

bool HundredBingo::Update(const Field& field, util::Rng&,
                          const FieldClock::time_point now) {
  const bool all_ranked = std::ranges::all_of(
      cards_, [](const Card& card) { return !card.present || card.rank != 0; });
  if (!playing_ || winners_ >= winner_cap_ || !HasPlayers() || all_ranked) {
    return false;
  }
  if (now < next_draw_) {
    return true;
  }
  if (drawn_count_ >= max_numbers_) {
    return false;
  }
  const int32_t number = order_[static_cast<size_t>(drawn_count_)];
  drawn_[static_cast<size_t>(number)] = true;
  ++drawn_count_;
  next_draw_ = now + draw_interval_;
  SendToPlayers(
      field, fsp::HundredBingoHostNumber(number, max_numbers_ - drawn_count_));
  return true;
}

void HundredBingo::OnFinish(const Field& field) {
  playing_ = false;
  SendToPlayers(
      field, fsp::HundredBingoGameStatePacket(
                 fsp::HundredBingoGameState::kRoundFinish, kHundredBingoRound));
}

void HundredBingo::OnClose(const Field& field) const {
  SendToPlayers(
      field, fsp::HundredBingoGameStatePacket(fsp::HundredBingoGameState::kEnd,
                                              kHundredBingoRound));
}

void HundredBingo::OnUserLeave(const uint32_t character_id) {
  if (Card* card = Find(character_id)) {
    card->present = false;
  }
}

bool HundredBingo::IsPlayer(const uint32_t character_id) const {
  return std::ranges::any_of(cards_, [character_id](const Card& card) {
    return card.present && card.character_id == character_id;
  });
}

bool HundredBingo::HasPlayers() const {
  return std::ranges::any_of(cards_,
                             [](const Card& card) { return card.present; });
}

void HundredBingo::AddAwards(std::vector<WorldEventAward>& awards) const {
  for (const Card& card : cards_) {
    if (!card.present) {
      continue;
    }
    int32_t points = 0;
    if (card.rank == 1) {
      points = star_points_[0];
    } else if (card.rank > 1 && card.rank <= kHundredBingoSecondTierLastRank) {
      points = star_points_[1];
    } else if (card.rank > kHundredBingoSecondTierLastRank) {
      points = star_points_[2];
    }
    awards.push_back({.character_id = card.character_id,
                      .star_points = points,
                      .first_place = card.rank == 1});
  }
}

void HundredBingo::OnCheckNumber(const user::User& user, const uint32_t cell,
                                 const uint32_t number) {
  Card* card = Find(user.character_id());
  if (!playing_ || card == nullptr || cell >= kBingoCardCells ||
      number > static_cast<uint32_t>(kBingoNumberCount)) {
    return;
  }
  const uint32_t cell_bit = 1U << cell;
  if (std::cmp_not_equal(card->numbers[cell], number) || !drawn_[number] ||
      (card->marked & cell_bit) != 0) {
    return;
  }
  card->marked |= cell_bit;
  std::array<fsp::HundredBingoLine, kBingoLineCount> completed{};
  size_t count = 0;
  for (size_t line = 0; line < kBingoLineCount; ++line) {
    const uint32_t mask = kBingoLineMasks[line];
    if ((mask & cell_bit) != 0 && (card->marked & mask) == mask) {
      card->lines |= 1U << line;
      completed[count++] = BingoLineType(line);
    }
  }
  if (user.has_socket()) {
    user.socket().SendPacket(fsp::HundredBingoCheckNumberAck(
        static_cast<int32_t>(cell), static_cast<int32_t>(number),
        std::span(completed).first(count)));
  }
}

void HundredBingo::OnCheckBingo(const Field& field, const user::User& user,
                                const uint32_t round,
                                const FieldClock::time_point now) {
  Card* card = Find(user.character_id());
  if (card == nullptr) {
    return;
  }
  const std::string& name =
      user.character_data().character_stat().character_name;
  const bool too_soon = now < card->last_claim + kHundredBingoClaimInterval;
  card->last_claim = now;
  if (!playing_ || std::cmp_not_equal(round, kHundredBingoRound) || too_soon ||
      card->rank != 0 || card->lines == 0 || winners_ >= winner_cap_) {
    if (user.has_socket()) {
      user.socket().SendPacket(fsp::HundredBingoAddRank(
          fsp::HundredBingoRankResult::kRefused, user.character_id(), name,
          kHundredBingoRound));
    }
    return;
  }
  card->rank = ++winners_;
  util::LogInfo("[StarPlanet] bingo rank {} character {}", card->rank,
                user.character_id());
  SendToPlayers(field, fsp::HundredBingoAddRank(
                           fsp::HundredBingoRankResult::kAccepted,
                           user.character_id(), name, kHundredBingoRound));
}

HundredBingo::Card* HundredBingo::Find(const uint32_t character_id) {
  const auto it =
      std::ranges::find_if(cards_, [character_id](const Card& card) {
        return card.present && card.character_id == character_id;
      });
  return it == cards_.end() ? nullptr : &*it;
}

void HundredBingo::SendToPlayers(const Field& field,
                                 const net::OutPacket& packet) const {
  field.user_pool().FlushBroadcasts();
  const user::User* first = nullptr;
  size_t recipients = 0;
  for (const Card& card : cards_) {
    if (!card.present) {
      continue;
    }
    const user::User* user = field.user_pool().Find(card.character_id);
    if (user != nullptr && user->has_socket()) {
      user->socket().SendBroadcastPacket(packet);
      first = first == nullptr ? user : first;
      ++recipients;
    }
  }
  if (first != nullptr) {
    first->socket().LogBroadcast(packet, recipients);
  }
}

HundredRps::HundredRps(const std::span<const uint32_t> players,
                       const StarPlanetData& rules)
    : max_rounds_(std::max(rules.hundred_rps_max_rounds, 1)),
      star_points_(rules.hundred_rps_star_points) {
  players_.reserve(players.size());
  for (const uint32_t character_id : players) {
    players_.push_back({.character_id = character_id});
  }
}

void HundredRps::Begin(const Field& field, const FieldClock::time_point now) {
  SendToPlayers(field,
                fsp::HundredRpsStart(kHundredRpsFirstRound, max_rounds_));
  StartRound(field, kHundredRpsFirstRound, now);
}

bool HundredRps::Update(const Field& field, util::Rng& rng,
                        const FieldClock::time_point now) {
  if (AliveCount() == 0) {
    return false;
  }
  if (now < step_end_) {
    return true;
  }
  switch (step_) {
    case Step::kWaiting:
      return true;
    case Step::kRound:
      SendToPlayers(field, fsp::HundredRpsGameStatePacket(
                               fsp::HundredRpsGameState::kCountDown, round_));
      step_ = Step::kCountDown;
      step_end_ = now + kHundredRpsCountDown;
      return true;
    case Step::kCountDown:
      SendToPlayers(field, fsp::HundredRpsGameStatePacket(
                               fsp::HundredRpsGameState::kSelect, round_));
      step_ = Step::kSelect;
      step_end_ = now + kHundredRpsSelectTime;
      return true;
    case Step::kSelect:
      Resolve(field, rng, now);
      return true;
    case Step::kResult:
      if (last_round_) {
        return false;
      }
      StartRound(field, round_ + 1, now);
      return true;
  }
  return false;
}

void HundredRps::OnFinish(const Field& field) const {
  SendToPlayers(field, fsp::HundredRpsGameStatePacket(
                           fsp::HundredRpsGameState::kNoMoreInput, round_));
}

void HundredRps::OnClose(const Field& field) const {
  SendToPlayers(field, fsp::HundredRpsGameStatePacket(
                           fsp::HundredRpsGameState::kEnd, round_));
}

void HundredRps::SendJoin(const user::User& user) const {
  if (!user.has_socket()) {
    return;
  }
  std::vector<fsp::HundredRpsUserView> views;
  views.reserve(players_.size());
  for (const Player& player : players_) {
    if (player.alive && player.present) {
      views.push_back({.character_id = player.character_id,
                       .state = fsp::HundredRpsUserState::kPlaying,
                       .select = player.select});
    }
  }
  user.socket().SendPacket(fsp::HundredRpsEnterIntrusionUser(views));
}

void HundredRps::OnUserLeave(const uint32_t character_id) {
  for (Player& player : players_) {
    if (player.character_id == character_id) {
      player.present = false;
    }
  }
}

bool HundredRps::IsPlayer(const uint32_t character_id) const {
  return std::ranges::any_of(players_, [character_id](const Player& player) {
    return player.present && player.character_id == character_id;
  });
}

bool HundredRps::HasPlayers() const { return AliveCount() > 0; }

void HundredRps::AddAwards(std::vector<WorldEventAward>& awards) const {
  const bool sole_survivor = AliveCount() == 1;
  for (const Player& player : players_) {
    if (!player.present) {
      continue;
    }
    const bool first = sole_survivor && player.alive;
    int32_t points = star_points_[2];
    if (first) {
      points = star_points_[0];
    } else if (player.alive ||
               player.rounds_won >= kHundredRpsSecondTierRounds) {
      points = star_points_[1];
    }
    awards.push_back({.character_id = player.character_id,
                      .star_points = points,
                      .first_place = first});
  }
}

void HundredRps::OnSelect(const Field& field, const user::User& user,
                          const uint32_t select) {
  if (step_ != Step::kSelect ||
      select >= static_cast<uint32_t>(kHundredRpsHandCount)) {
    return;
  }
  const auto it = std::ranges::find_if(players_, [&user](const Player& player) {
    return player.character_id == user.character_id();
  });
  if (it == players_.end() || !it->alive || !it->present ||
      it->select != fsp::HundredRpsSelect::kNone) {
    return;
  }
  it->select = static_cast<fsp::HundredRpsSelect>(select);
  field.user_pool().Broadcast(
      fsp::HundredRpsSelectEffect({.character_id = it->character_id,
                                   .state = fsp::HundredRpsUserState::kPlaying,
                                   .select = it->select}));
}

void HundredRps::StartRound(const Field& field, const int32_t round,
                            const FieldClock::time_point now) {
  round_ = round;
  for (Player& player : players_) {
    player.select = fsp::HundredRpsSelect::kNone;
  }
  SendToPlayers(field, fsp::HundredRpsGameStatePacket(
                           fsp::HundredRpsGameState::kRound, round));
  step_ = Step::kRound;
  step_end_ = now + kHundredRpsRoundIntro;
}

void HundredRps::Resolve(const Field& field, util::Rng& rng,
                         const FieldClock::time_point now) {
  const auto host = static_cast<fsp::HundredRpsSelect>(
      rng.NextInt(0, kHundredRpsHandCount - 1));
  int32_t total = 0;
  int32_t survivors = 0;
  int32_t hands = 0;
  for (const Player& player : players_) {
    if (player.alive && player.present) {
      ++total;
      if (player.select != fsp::HundredRpsSelect::kNone) {
        ++hands;
      }
      if (WorldEventRpsResult(player.select, host) !=
          fsp::HundredRpsResult::kLose) {
        ++survivors;
      }
    }
  }
  const bool void_round = survivors == 0;
  if (void_round) {
    survivors = hands;
  }
  last_round_ = survivors <= 1 || round_ >= max_rounds_;
  for (Player& player : players_) {
    if (!player.alive || !player.present) {
      continue;
    }
    fsp::HundredRpsResult result = WorldEventRpsResult(player.select, host);
    if (void_round && player.select != fsp::HundredRpsSelect::kNone) {
      result = fsp::HundredRpsResult::kDraw;
    }
    if (result == fsp::HundredRpsResult::kLose) {
      player.alive = false;
    } else {
      ++player.rounds_won;
    }
    WorldEventSendTo(field, player.character_id,
                     fsp::HundredRpsResultPacket(host, player.select, result,
                                                 last_round_ || !player.alive));
  }
  SendToPlayers(field, fsp::HundredRpsRoundResult(round_, survivors, total));
  util::LogInfo("[StarPlanet] RPS round {} host {} survivors {} of {}", round_,
                std::to_underlying(host), survivors, total);
  step_ = Step::kResult;
  step_end_ = now + kHundredRpsResultTime;
}

void HundredRps::SendToPlayers(const Field& field,
                               const net::OutPacket& packet) const {
  field.user_pool().FlushBroadcasts();
  const user::User* first = nullptr;
  size_t recipients = 0;
  for (const Player& player : players_) {
    if (!player.present) {
      continue;
    }
    const user::User* user = field.user_pool().Find(player.character_id);
    if (user != nullptr && user->has_socket()) {
      user->socket().SendBroadcastPacket(packet);
      first = first == nullptr ? user : first;
      ++recipients;
    }
  }
  if (first != nullptr) {
    first->socket().LogBroadcast(packet, recipients);
  }
}

int32_t HundredRps::AliveCount() const {
  return static_cast<int32_t>(std::ranges::count_if(
      players_,
      [](const Player& player) { return player.alive && player.present; }));
}

PhotographyGame::PhotographyGame(const StarPlanetData& rules,
                                 const FieldClock::time_point now)
    : celebrities_{{{.template_id = spc::kStarPlanetRyanNpc},
                    {.template_id = spc::kStarPlanetSierraNpc}}},
      star_points_(rules.photo_op_star_points),
      end_(now + std::chrono::minutes{std::max(rules.photo_op_minutes, 1)}) {}

void PhotographyGame::Begin(Field& field, const FieldClock::time_point now) {
  SpawnCelebrities(field);
  next_pose_ = now;
}

bool PhotographyGame::Update(Field* field, util::Rng& rng,
                             const FieldClock::time_point now) {
  if (now >= end_) {
    return false;
  }
  if (field == nullptr || now < next_pose_) {
    return true;
  }
  for (Celebrity& celebrity : celebrities_) {
    celebrity.pose = rng.NextInt(1, kPhotoPoseCount);
  }
  SpawnCelebrities(*field);
  next_pose_ = now + kPhotoPoseInterval;
  SendPoses(*field, now);
  return true;
}

void PhotographyGame::OnFinish(Field& field) const {
  const auto duration =
      static_cast<int32_t>(milliseconds{kWorldEventResultDelay}.count());
  for (const Celebrity& celebrity : celebrities_) {
    field.user_pool().Broadcast(fsp::PhotographyNpcAction(
        celebrity.template_id, kPhotoVanishAction, duration));
  }
}

void PhotographyGame::OnClose(const Field& field) {
  field.user_pool().Broadcast(
      fsp::PhotographyGameStatePacket(fsp::PhotographyGameState::kRestoreBgm));
}

void PhotographyGame::RemoveCelebrities(Field& field) const {
  for (const Celebrity& celebrity : celebrities_) {
    RemoveWorldEventNpc(field, celebrity.template_id);
  }
}

void PhotographyGame::SendJoin(Field& field, const user::User& user,
                               const FieldClock::time_point now) const {
  SpawnCelebrities(field);
  if (!user.has_socket()) {
    return;
  }
  const auto remaining = std::chrono::duration_cast<milliseconds>(
      std::max(next_pose_ - now, FieldClock::duration::zero()));
  for (const Celebrity& celebrity : celebrities_) {
    user.socket().SendPacket(fsp::PhotographyNpcAction(
        celebrity.template_id, std::format("pose{}", celebrity.pose),
        static_cast<int32_t>(remaining.count())));
  }
}

std::expected<int32_t, StarPlanetClaimResult> PhotographyGame::TakePhoto(
    const user::User& user, const int32_t npc_template_id) {
  const auto* const celebrity =
      std::ranges::find(celebrities_, npc_template_id, &Celebrity::template_id);
  if (celebrity == celebrities_.end()) {
    return std::unexpected(StarPlanetClaimResult::kNotFound);
  }
  if (std::ranges::contains(photographed_, user.character_id())) {
    return std::unexpected(StarPlanetClaimResult::kAlreadyClaimed);
  }
  photographed_.push_back(user.character_id());
  const auto pose =
      static_cast<size_t>(std::clamp(celebrity->pose, 1, kPhotoPoseCount) - 1);
  return star_points_[pose];
}

void PhotographyGame::SpawnCelebrities(Field& field) {
  AddWorldEventNpc(field, spc::kStarPlanetRyanNpc, kRyanX);
  AddWorldEventNpc(field, spc::kStarPlanetSierraNpc, kSierraX);
}

void PhotographyGame::SendPoses(const Field& field,
                                const FieldClock::time_point now) const {
  const auto duration =
      std::chrono::duration_cast<milliseconds>(next_pose_ - now);
  for (const Celebrity& celebrity : celebrities_) {
    field.user_pool().Broadcast(fsp::PhotographyNpcAction(
        celebrity.template_id, std::format("pose{}", celebrity.pose),
        static_cast<int32_t>(duration.count())));
  }
}

StarPlanetWorldEvent::StarPlanetWorldEvent(
    const StarPlanetWorldEventKind kind, const int32_t field_id,
    const std::span<const uint32_t> players, const StarPlanetData& rules,
    util::Rng& rng, const FieldClock::time_point now)
    : kind_(kind),
      field_id_(field_id),
      start_at_(kind == StarPlanetWorldEventKind::kPhotography
                    ? now
                    : now + kWorldEventStartDelay),
      game_(std::in_place_type<PhotographyGame>, rules, now) {
  if (kind == StarPlanetWorldEventKind::kHundredBingo) {
    game_.emplace<HundredBingo>(players, rules, rng);
  } else if (kind == StarPlanetWorldEventKind::kHundredRps) {
    game_.emplace<HundredRps>(players, rules);
  }
}

bool StarPlanetWorldEvent::IsPlayer(const uint32_t character_id) const {
  return std::visit(
      [character_id](const auto& game) { return game.IsPlayer(character_id); },
      game_);
}

bool StarPlanetWorldEvent::HoldsField() const {
  return kind_ != StarPlanetWorldEventKind::kPhotography;
}

bool StarPlanetWorldEvent::Update(Field* field, util::Rng& rng,
                                  const FieldClock::time_point now) {
  if (auto* photo = std::get_if<PhotographyGame>(&game_)) {
    if (phase_ == Phase::kWaiting && field != nullptr) {
      photo->Begin(*field, now);
      phase_ = Phase::kPlaying;
    }
    if (phase_ != Phase::kFinishing && !photo->Update(field, rng, now)) {
      if (field != nullptr) {
        photo->OnFinish(*field);
      }
      phase_ = Phase::kFinishing;
      end_at_ = now + kWorldEventResultDelay;
    }
    return phase_ != Phase::kFinishing || now < end_at_;
  }
  if (field == nullptr) {
    return false;
  }
  switch (phase_) {
    case Phase::kWaiting:
      if (now >= start_at_) {
        std::visit(
            [field, now](auto& game) {
              if constexpr (!std::is_same_v<std::decay_t<decltype(game)>,
                                            PhotographyGame>) {
                game.Begin(*field, now);
              }
            },
            game_);
        phase_ = Phase::kPlaying;
      }
      return true;
    case Phase::kPlaying: {
      const bool running = std::visit(
          [field, &rng, now](auto& game) {
            if constexpr (std::is_same_v<std::decay_t<decltype(game)>,
                                         PhotographyGame>) {
              return false;
            } else {
              return game.Update(*field, rng, now);
            }
          },
          game_);
      if (!running) {
        std::visit(
            [field](auto& game) {
              if constexpr (!std::is_same_v<std::decay_t<decltype(game)>,
                                            PhotographyGame>) {
                game.OnFinish(*field);
              }
            },
            game_);
        phase_ = Phase::kFinishing;
        end_at_ = now + kWorldEventResultDelay;
      }
      return true;
    }
    case Phase::kFinishing:
      return now < end_at_;
  }
  return false;
}

void StarPlanetWorldEvent::OnUserEnter(Field& field, const user::User& user,
                                       const FieldClock::time_point now) {
  if (!user.has_socket()) {
    return;
  }
  if (HoldsField()) {
    user.socket().SendPacket(fsp::StarPlanetScreenWorldEventShow(state_type()));
  }
  user.socket().SendPacket(fsp::FieldStateCreate(state_type()));
  if (phase_ == Phase::kWaiting) {
    return;
  }
  if (auto* photo = std::get_if<PhotographyGame>(&game_)) {
    if (phase_ == Phase::kPlaying) {
      photo->SendJoin(field, user, now);
    }
  } else if (const auto* rps = std::get_if<HundredRps>(&game_)) {
    rps->SendJoin(user);
  }
}

void StarPlanetWorldEvent::OnUserLeave(const uint32_t character_id) {
  std::visit([character_id](auto& game) { game.OnUserLeave(character_id); },
             game_);
}

std::vector<WorldEventAward> StarPlanetWorldEvent::Close(Field* field,
                                                         const bool completed) {
  if (field != nullptr) {
    if (auto* photo = std::get_if<PhotographyGame>(&game_)) {
      PhotographyGame::OnClose(*field);
      photo->RemoveCelebrities(*field);
    } else {
      std::visit(
          [field](const auto& game) {
            if constexpr (!std::is_same_v<std::decay_t<decltype(game)>,
                                          PhotographyGame>) {
              game.OnClose(*field);
            }
          },
          game_);
    }
    field->user_pool().Broadcast(fsp::FieldStateRemove());
    if (HoldsField()) {
      field->user_pool().Broadcast(fsp::StarPlanetScreenWorldEventHide());
    }
  }
  std::vector<WorldEventAward> awards;
  if (completed && phase_ != Phase::kWaiting) {
    std::visit(
        [&awards](const auto& game) {
          if constexpr (!std::is_same_v<std::decay_t<decltype(game)>,
                                        PhotographyGame>) {
            game.AddAwards(awards);
          }
        },
        game_);
  }
  return awards;
}

void StarPlanetWorldEvent::OnBingoCheckNumber(const user::User& user,
                                              const uint32_t cell,
                                              const uint32_t number) {
  if (auto* bingo = std::get_if<HundredBingo>(&game_)) {
    bingo->OnCheckNumber(user, cell, number);
  }
}

void StarPlanetWorldEvent::OnBingoCheckBingo(const Field& field,
                                             const user::User& user,
                                             const uint32_t round,
                                             const FieldClock::time_point now) {
  if (auto* bingo = std::get_if<HundredBingo>(&game_)) {
    bingo->OnCheckBingo(field, user, round, now);
  }
}

void StarPlanetWorldEvent::OnRpsSelect(const Field& field,
                                       const user::User& user,
                                       const uint32_t select) {
  if (auto* rps = std::get_if<HundredRps>(&game_)) {
    rps->OnSelect(field, user, select);
  }
}

std::expected<int32_t, StarPlanetClaimResult> StarPlanetWorldEvent::TakePhoto(
    const user::User& user, const int32_t npc_template_id) {
  auto* photo = std::get_if<PhotographyGame>(&game_);
  if (photo == nullptr || phase_ != Phase::kPlaying) {
    return std::unexpected(StarPlanetClaimResult::kClosed);
  }
  return photo->TakePhoto(user, npc_template_id);
}

fsp::FieldStateType StarPlanetWorldEvent::state_type() const {
  switch (kind_) {
    case StarPlanetWorldEventKind::kHundredBingo:
      return fsp::FieldStateType::kHundredBingo;
    case StarPlanetWorldEventKind::kHundredRps:
      return fsp::FieldStateType::kHundredRps;
    case StarPlanetWorldEventKind::kPhotography:
    case StarPlanetWorldEventKind::kLuckyTicket:
      break;
  }
  return fsp::FieldStateType::kPhotographyGame;
}

LuckyTicket::LuckyTicket(const StarPlanetData& rules,
                         const FieldClock::time_point now)
    : mark_percent_(std::clamp(rules.lucky_mark_percent, 0, util::kPercent32)),
      blessed_percent_(
          std::clamp(rules.lucky_mark_blessed_percent, 0, util::kPercent32)),
      end_(now +
           std::chrono::minutes{std::max(rules.lucky_ticket_minutes, 1)}) {}

void LuckyTicket::SpawnFrilly(Field& field) {
  AddWorldEventNpc(field, spc::kStarPlanetFrillyNpc, kFrillyX);
}

void LuckyTicket::RemoveFrilly(Field& field) {
  RemoveWorldEventNpc(field, spc::kStarPlanetFrillyNpc);
}

std::expected<LuckyTicketDraw, StarPlanetClaimResult> LuckyTicket::Draw(
    const uint32_t character_id, const bool blessed, const bool trial,
    util::Rng& rng) {
  if (std::ranges::contains(drawn_, character_id)) {
    return std::unexpected(StarPlanetClaimResult::kAlreadyClaimed);
  }
  drawn_.push_back(character_id);
  const Pending pending{.character_id = character_id,
                        .marks = RollMarks(blessed, rng),
                        .can_redraw = trial};
  pending_.push_back(pending);
  return LuckyTicketDraw{.marks = pending.marks,
                         .can_redraw = pending.can_redraw};
}

std::expected<int32_t, StarPlanetClaimResult> LuckyTicket::Redraw(
    const uint32_t character_id, const bool blessed, util::Rng& rng) {
  const auto it =
      std::ranges::find(pending_, character_id, &Pending::character_id);
  if (it == pending_.end()) {
    return std::unexpected(StarPlanetClaimResult::kNotFound);
  }
  if (!it->can_redraw) {
    return std::unexpected(StarPlanetClaimResult::kNotEligible);
  }
  it->can_redraw = false;
  it->marks = RollMarks(blessed, rng);
  return it->marks;
}

std::expected<int32_t, StarPlanetClaimResult> LuckyTicket::Claim(
    const uint32_t character_id) {
  const auto it =
      std::ranges::find(pending_, character_id, &Pending::character_id);
  if (it == pending_.end()) {
    return std::unexpected(StarPlanetClaimResult::kNotFound);
  }
  const int32_t marks = it->marks;
  pending_.erase(it);
  return marks;
}

int32_t LuckyTicket::RollMarks(const bool blessed, util::Rng& rng) const {
  const int32_t percent = blessed ? blessed_percent_ : mark_percent_;
  int32_t marks = 0;
  for (int32_t mark = 0; mark < kLuckyTicketMarkCount; ++mark) {
    if (rng.Roll(percent, util::kPercent32)) {
      ++marks;
    }
  }
  return marks;
}

}  // namespace lonems::game::field::star_planet
