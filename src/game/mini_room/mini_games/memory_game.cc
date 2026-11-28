#include <cstdint>
#include <span>
#include <utility>

#include "game/field/field.h"
#include "game/field/pool/mini_room_pool.h"
#include "net/packets/mini_room/mini_games/mini_game_packet.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"

namespace lonems::game::mini_room {
namespace memory_packets = net::packets::mini_room;

std::span<const int32_t> MemoryGameBoard::Deal(const uint8_t count,
                                               util::Rng& rng) {
  const auto deck = std::span(faces).first(count);
  for (uint8_t i = 0; i < count; ++i) {
    deck[i] = i / 2;
  }
  for (int32_t i = count - 1; i > 0; --i) {
    std::swap(deck[i], deck[rng.NextInt(0, i)]);
  }
  matched = 0;
  score = {};
  return deck;
}

bool MemoryGameBoard::Available(const uint8_t position,
                                const uint8_t count) const {
  return position < count && (matched & (uint32_t{1} << position)) == 0;
}

MemoryCardResult MemoryGameBoard::ResolvePair(const uint8_t first,
                                              const uint8_t second,
                                              const uint8_t slot) {
  if (faces[first] != faces[second]) {
    return MemoryCardResult::kMiss;
  }
  matched |= (uint32_t{1} << first) | (uint32_t{1} << second);
  ++score[slot];
  return MemoryCardResult::kMatch;
}

MemoryPickPhase MemoryGameRoom::PickPhase(
    const MiniRoomClock::time_point now) const {
  if (now < deadline - constants::kMemoryTurnTime) {
    return MemoryPickPhase::kDisplaying;
  }
  return first_position ? MemoryPickPhase::kSecond : MemoryPickPhase::kFirst;
}

void MiniRoomPool::UpdateMemoryGameAvatar(const user::User& user) const {
  const MiniRoom* room = Find(user.mini_room().mini_room_sn());
  if (room != nullptr && room->type() == MiniRoomType::kMemoryGame) {
    if (const auto slot = room->SlotOf(user.character_id())) {
      SendToRoom(*room, memory_packets::Avatar(*slot, user));
    }
  }
}

bool MiniRoomPool::StartMemoryGame(MiniRoom& room, MemoryGameRoom& game,
                                   const MiniRoomClock::time_point now) const {
  util::Rng* rng = field_.rng();
  if (rng == nullptr) {
    util::LogError("[MiniRoom] missing RNG for Memory Game {}", room.sn());
    return false;
  }
  const uint8_t count = constants::kMemoryCardCounts[room.spec()];
  const auto faces = game.board.Deal(count, *rng);
  game.first_position.reset();
  game.deadline = now + constants::kMemoryPreviewPerCard * count +
                  constants::kMemoryPreviewTail + constants::kMemoryTurnTime;
  SendToRoom(room, memory_packets::MemoryGameUserStart(
                       OtherMiniGameSlot(game.turn), faces));
  return true;
}

void MiniRoomPool::PassMemoryTurn(MiniRoom& room, MemoryGameRoom& game,
                                  const MiniRoomClock::time_point now) {
  CancelMiniGameTie(room, game);
  game.turn = OtherMiniGameSlot(game.turn);
  game.first_position.reset();
  game.tie_asked = {};
  game.deadline = now + constants::kMemoryTurnTime;
  SendToRoom(room, memory_packets::MiniGameTimeOver(game.turn));
}

void MiniRoomPool::OnMemoryTurnUpCard(user::User& user, const bool first,
                                      const uint8_t position,
                                      const MiniRoomClock::time_point now) {
  if (!user.mini_room().TryMiniRoomRequest(now)) {
    return;
  }
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  MemoryGameRoom* game = room == nullptr ? nullptr : room->memory_game();
  if (game == nullptr || !game->game_on()) {
    return;
  }
  if (now >= game->deadline) {
    PassMemoryTurn(*room, *game, now);
    return;
  }
  const uint8_t count = constants::kMemoryCardCounts[room->spec()];
  const auto requested_phase =
      first ? MemoryPickPhase::kFirst : MemoryPickPhase::kSecond;
  if (slot != game->turn || game->PickPhase(now) != requested_phase ||
      !game->board.Available(position, count) ||
      game->first_position == position) {
    util::LogDebug("[MiniRoom] {} refused card pick in room {}",
                   user.character_id(), room->sn());
    return;
  }
  if (!game->first_position) {
    game->first_position = position;
    SendToRoom(*room, memory_packets::MemoryTurnUpCardFirst(position), &user);
    return;
  }
  const uint8_t previous = *game->first_position;
  game->first_position.reset();
  const auto pair = game->board.ResolvePair(previous, position, slot);
  SendToRoom(*room, memory_packets::MemoryTurnUpCardSecond(position, previous,
                                                           slot, pair));
  game->deadline = now + constants::kMemoryTurnTime;
  if (pair == MemoryCardResult::kMatch) {
    const uint8_t other = OtherMiniGameSlot(slot);
    const auto& scores = game->board.score;
    if (scores[slot] + scores[other] == count / 2) {
      const auto result = scores[slot] == scores[other]
                              ? constants::MiniGameResult::kTie
                              : constants::MiniGameResult::kWin;
      EndMiniGame(*room, result, scores[slot] >= scores[other] ? slot : other);
      return;
    }
  } else {
    game->turn = OtherMiniGameSlot(slot);
    game->deadline += constants::kMemoryMissDisplay;
  }
  CancelMiniGameTie(*room, *game);
  game->tie_asked = {};
}

}  // namespace lonems::game::mini_room
