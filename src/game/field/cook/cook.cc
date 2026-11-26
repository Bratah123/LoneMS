#include "game/field/cook/cook.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/party_quest/party_quest.h"
#include "net/packets/field/cook_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::game::field {

namespace {

using CookClock = std::chrono::steady_clock;

[[nodiscard]] bool IsCookRecipeMob(const int32_t mob_id) {
  return mob_id >= kCookRecipeMobFirst && mob_id <= kCookRecipeMobLast;
}

void QueueCookSignal(const Field& field, PartyQuestSignal signal) {
  FieldInstance* instance = field.instance();
  InstancePartyQuestRequest request;
  request.kind = PartyQuestRequestKind::kSignal;
  const uint32_t character_id = signal.character_id;
  request.signal = std::move(signal);
  if (instance == nullptr ||
      !instance->QueuePartyQuestRequest(std::move(request))) {
    util::LogWarn("[Cook] field {} has no run to take the signal of {}",
                  field.field_id(), character_id);
  }
}

}  // namespace

bool CookState::OpenRecipes(const Field& field, const user::User& user,
                            const int32_t dish,
                            const std::span<const int32_t> mob_ids) {
  if (dish < 0 || dish >= kCookDishTitles || mob_ids.empty() ||
      mob_ids.size() > kCookRecipeSlots) {
    return false;
  }
  for (size_t index = 0; index < mob_ids.size(); ++index) {
    if (!IsCookRecipeMob(mob_ids[index]) ||
        std::ranges::contains(mob_ids.first(index), mob_ids[index])) {
      return false;
    }
  }
  RecipeOffer offer;
  offer.character_id = user.character_id();
  offer.dish = dish;
  offer.mob_count = mob_ids.size();
  std::ranges::copy(mob_ids, offer.mob_ids.begin());
  offer_ = offer;
  user.socket().SendPacket(
      net::packets::user::UserOpenUIWithOption(kCookRecipeUiType, dish, {}));
  user.socket().SendPacket(net::packets::field::CookSetRecipes(offer_->mobs()));
  util::LogInfo("[Cook] field {}: dish {} offered to {} with {} recipes",
                field.field_id(), dish, user.character_id(), mob_ids.size());
  return true;
}

bool CookState::OpenTaste(const Field& field, const user::User& user,
                          const int32_t target,
                          const CookClock::time_point now) {
  if (target < kCookTasteMinTarget || target > kCookTasteMaxTarget ||
      FindGame(user.character_id()) != nullptr || field.CountMobs(0) != 0) {
    return false;
  }
  auto* const free = std::ranges::find(games_, 0U, &TasteGame::character_id);
  if (free == games_.end()) {
    return false;
  }
  *free = {
      .character_id = user.character_id(), .target = target, .opened = now};
  user.socket().SendPacket(
      net::packets::user::UserOpenUIWithOption(kCookTasteUiType, target, {}));
  util::LogInfo("[Cook] field {}: taste game for {} with target {}",
                field.field_id(), user.character_id(), target);
  return true;
}

void CookState::OnRecipePick(const Field& field, const user::User& user,
                             const int32_t mob_id) {
  if (!offer_ || offer_->character_id != user.character_id() ||
      !std::ranges::contains(offer_->mobs(), mob_id)) {
    if (offer_ && !offer_->refusal_logged) {
      offer_->refusal_logged = true;
      util::LogWarn("[Cook] {} picked {} in field {}: not the open offer",
                    user.character_id(), mob_id, field.field_id());
    } else {
      util::LogDebug("[Cook] {} picked {} in field {} with no offer for them",
                     user.character_id(), mob_id, field.field_id());
    }
    return;
  }
  offer_.reset();
  util::LogInfo("[Cook] {} picked {} in field {}", user.character_id(), mob_id,
                field.field_id());
  PartyQuestSignal signal;
  signal.name = std::string(kPickSignal);
  signal.character_id = user.character_id();
  signal.args[0] = int64_t{mob_id};
  signal.arg_count = 1;
  QueueCookSignal(field, std::move(signal));
}

void CookState::OnTasteResult(const Field& field, const user::User& user,
                              const int32_t seconds, const bool client_success,
                              const uint32_t character_id,
                              const CookClock::time_point now) {
  TasteGame* game = FindGame(user.character_id());
  if (game == nullptr || character_id != user.character_id() || seconds < 0 ||
      seconds > kCookTasteMaxSeconds) {
    util::LogDebug(
        "[Cook] {} taste result refused: {} s for character {}, game open {}",
        user.character_id(), seconds, character_id, game != nullptr);
    return;
  }
  const auto earliest = game->opened + kCookTasteWait + kCookCountIn +
                        std::chrono::seconds(seconds) - kCookTasteSlack;
  if (now < earliest) {
    util::LogDebug(
        "[Cook] {} taste result of {} s came {} ms early", user.character_id(),
        seconds,
        std::chrono::duration_cast<std::chrono::milliseconds>(earliest - now)
            .count());
    return;
  }
  const bool won = seconds == game->target;
  if (won != client_success) {
    util::LogWarn("[Cook] {} taste {} s, target {}: the client said {}",
                  user.character_id(), seconds, game->target, client_success);
  }
  EndTaste(field, *game, seconds, won);
}

void CookState::Update(const Field& field, const CookClock::time_point now) {
  for (TasteGame& game : games_) {
    if (game.character_id != 0 && now - game.opened >= kCookTasteTimeout) {
      util::LogInfo("[Cook] {} left the taste game unanswered",
                    game.character_id);
      EndTaste(field, game, -1, false);
    }
  }
}

void CookState::OnUserLeave(const Field& field, const user::User& user) {
  if (offer_ && offer_->character_id == user.character_id()) {
    offer_.reset();
  }
  if (TasteGame* game = FindGame(user.character_id())) {
    EndTaste(field, *game, -1, false);
  }
}

CookState::TasteGame* CookState::FindGame(const uint32_t character_id) {
  if (character_id == 0) {
    return nullptr;
  }
  auto* const found =
      std::ranges::find(games_, character_id, &TasteGame::character_id);
  return found != games_.end() ? &*found : nullptr;
}

void CookState::EndTaste(const Field& field, TasteGame& game,
                         const int32_t seconds, const bool won) {
  PartyQuestSignal signal;
  signal.name = std::string(kTasteSignal);
  signal.character_id = game.character_id;
  signal.args[0] = int64_t{seconds};
  signal.args[1] = int64_t{won ? 1 : 0};
  signal.arg_count = 2;
  util::LogInfo("[Cook] {} taste {} s, target {}: {}", game.character_id,
                seconds, game.target, won ? "won" : "lost");
  game = {};
  QueueCookSignal(field, std::move(signal));
}

}  // namespace lonems::game::field
