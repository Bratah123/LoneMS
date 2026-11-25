#include "server/channel/star_planet_world_events.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <expected>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/constants/star_planet/star_planet_reward_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/star_planet/world_event.h"
#include "game/inventory/inventory_change.h"
#include "game/star_planet/star_planet_data.h"
#include "game/star_planet/star_planet_rewards.h"
#include "net/client_socket.h"
#include "net/packets/field/field_state_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/star_planet_matching.h"
#include "server/server_settings.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/social/user_mini_room.h"
#include "user/star_planet/user_star_planet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "world/channel.h"

namespace lonems::server {

namespace {

namespace fsp = net::packets::field_state;
namespace spc = game::constants;
namespace sp_event = game::field::star_planet;
using game::field::FieldClock;
using game::star_planet::StarPlanetClaimResult;
using spc::StarPlanetWorldEventKind;

constexpr std::chrono::seconds kWorldEventTick{1};
// A slot whose start passed this long ago no longer runs, as after a stall
constexpr int64_t kWorldEventLateMillis = 60'000;
// Two hours of fired slot starts are kept, enough for the next hour's slots
constexpr int64_t kWorldEventFiredKeepMinutes = 120;
constexpr int32_t kWorldEventPrizeDays = 7;
constexpr int32_t kWorldEventPrizeCount = 1;
// CUIStarPlanetInvitation::Init 0xCFE840 loads the mark and adds "/Appear"
constexpr std::string_view kInvitationMarkUol =
    "Map/MapHelper.img/mark/Starplanet";
constexpr std::string_view kInvitationBingoEffectUol =
    "Effect/BasicEff.img/MainNotice/HeadEffect/StarBingo";
constexpr std::string_view kInvitationRpsEffectUol =
    "Effect/BasicEff.img/MainNotice/HeadEffect/StarRps";

[[nodiscard]] bool IsInvitationEvent(const StarPlanetWorldEventKind kind) {
  return kind == StarPlanetWorldEventKind::kHundredBingo ||
         kind == StarPlanetWorldEventKind::kHundredRps;
}

[[nodiscard]] bool IsStarPlanetHubField(const game::field::Field& field) {
  const int32_t field_id = field.field_id();
  return field.instance() == nullptr && spc::IsStarPlanetField(field_id) &&
         !spc::IsStarPlanetGameField(field_id) &&
         field_id != spc::kStarPlanetEventPlaza;
}

[[nodiscard]] game::field::TransferTarget WorldEventTransferTarget(
    const int32_t field_id) {
  game::field::TransferTarget target;
  target.field_id = field_id;
  return target;
}

// The warp to the event field tears down whatever the user is doing
[[nodiscard]] bool IsReadyForWorldEvent(const user::User& user) {
  constexpr user::UserActivities kWorldEventBlockers{
      user::UserActivity::kConversation,
      user::UserActivity::kShop,
      user::UserActivity::kTrunk,
      user::UserActivity::kTrunkMove,
      user::UserActivity::kLinkSkillRequest,
      user::UserActivity::kMiniRoom,
      user::UserActivity::kMiniRoomSave,
      user::UserActivity::kRewardBoxClaim,
      user::UserActivity::kDirectionMode,
      user::UserActivity::kInGameDirectionMode,
      user::UserActivity::kStoreBank,
      user::UserActivity::kGachapon};
  const game::field::Field* field = user.field();
  return user.has_socket() && user.state() == user::UserState::kInField &&
         !user.dead() && field != nullptr && IsStarPlanetHubField(*field) &&
         user.mini_room().mini_room_sn() == 0 &&
         !user.Busy(kWorldEventBlockers);
}

// The hour slot rule: a start inside [first, last), or at last:00 itself
[[nodiscard]] bool IsWorldEventHour(
    const game::star_planet::StarPlanetData& data, const int32_t hour,
    const int32_t minute) {
  return hour >= data.world_event_first_hour &&
         (hour < data.world_event_last_hour ||
          (hour == data.world_event_last_hour && minute == 0));
}

[[nodiscard]] int64_t WorldEventQuestExInt(const user::User& user,
                                           const uint16_t quest_id,
                                           const std::string_view key) {
  return util::ParseInt64(user.character_data().GetQuestEx(quest_id, key))
      .value_or(0);
}

// QuestEx 43635 "at" plus 30 minutes, and the buff in a QR buff slot
[[nodiscard]] bool HasStarPlanetFortuneBuff(const user::User& user,
                                            const int32_t buff_item_id) {
  const int64_t drawn_at = WorldEventQuestExInt(
      user, spc::kStarPlanetFortuneQuestEx, spc::kStarPlanetFortuneTimeKey);
  if (util::NowUnixMillis() >=
      drawn_at + (spc::kFortuneBuffMinutes * util::kMillisPerMinute)) {
    return false;
  }
  for (uint16_t slot = 0; slot < spc::kQrBuffQuestExCount; ++slot) {
    if (WorldEventQuestExInt(
            user, static_cast<uint16_t>(spc::kQrBuffQuestExFirst + slot),
            spc::kQrBuffIdKey) == buff_item_id) {
      return true;
    }
  }
  return false;
}

void AddWorldEventCount(user::User& user, const uint16_t quest_id) {
  const int64_t count =
      WorldEventQuestExInt(user, quest_id, spc::kStarPlanetCountKey);
  user.quests().SetQuestEx(quest_id, spc::kStarPlanetCountKey,
                           std::to_string(count + 1));
}

struct WorldEventPrizeFlag {
  uint16_t quest_id = 0;
  std::string_view key;
};

[[nodiscard]] std::optional<WorldEventPrizeFlag> PrizeFlagOf(
    const StarPlanetWorldEventKind kind) {
  switch (kind) {
    case StarPlanetWorldEventKind::kHundredBingo:
      return WorldEventPrizeFlag{.quest_id = spc::kStarPlanetBingoPrizeQuestEx,
                                 .key = spc::kStarPlanetEventPrizeKey};
    case StarPlanetWorldEventKind::kHundredRps:
      return WorldEventPrizeFlag{.quest_id = spc::kStarPlanetRpsPrizeQuestEx,
                                 .key = spc::kStarPlanetEventPrizeKey};
    case StarPlanetWorldEventKind::kLuckyTicket:
      return WorldEventPrizeFlag{.quest_id = spc::kStarPlanetRaffleQuestEx,
                                 .key = spc::kStarPlanetRafflePrizeKey};
    case StarPlanetWorldEventKind::kPhotography:
      break;
  }
  return std::nullopt;
}

void SetWorldEventPrize(user::User& user, const StarPlanetWorldEventKind kind,
                        const bool won) {
  if (const std::optional<WorldEventPrizeFlag> flag = PrizeFlagOf(kind)) {
    user.quests().SetQuestEx(flag->quest_id, flag->key, won ? "1" : "0");
  }
}

[[nodiscard]] fsp::FieldStateType InvitationTypeOf(
    const StarPlanetWorldEventKind kind) {
  return kind == StarPlanetWorldEventKind::kHundredBingo
             ? fsp::FieldStateType::kHundredBingo
             : fsp::FieldStateType::kHundredRps;
}

}  // namespace

StarPlanetWorldEvents::StarPlanetWorldEvents(ChannelServer& server)
    : server_(server),
      timer_(server.game_context()),
      rng_((uint64_t{std::random_device{}()} << 32U) | std::random_device{}()) {
}

void StarPlanetWorldEvents::Start() {
  if (!IsStarPlanetOpen()) {
    return;
  }
  stopped_ = false;
  ScheduleTick();
}

bool StarPlanetWorldEvents::IsStarPlanetOpen() const {
  return GetServerSettings().IsStarPlanetChannel(
      server_.channel().channel_id());
}

void StarPlanetWorldEvents::Stop() {
  stopped_ = true;
  timer_.cancel();
  invitation_.reset();
  event_.reset();
  lucky_ticket_.reset();
}

bool StarPlanetWorldEvents::StartNow(const StarPlanetWorldEventKind kind) {
  if (!IsStarPlanetOpen()) {
    return false;
  }
  const FieldClock::time_point now = FieldClock::now();
  if (IsInvitationEvent(kind) && (invitation_.has_value() || event_)) {
    return false;
  }
  if (kind == StarPlanetWorldEventKind::kPhotography && event_) {
    return false;
  }
  if (kind == StarPlanetWorldEventKind::kLuckyTicket && lucky_ticket_) {
    return false;
  }
  const int32_t invite_seconds =
      server_.star_planet_data()->world_event_invite_seconds;
  Fire(kind, now + std::chrono::seconds{std::max(invite_seconds, 0)},
       util::NowUnixMillis() / util::kMillisPerMinute);
  return true;
}

void StarPlanetWorldEvents::StopAll() {
  if (invitation_) {
    for (const uint32_t character_id : invitation_->accepted) {
      if (user::User* user = server_.FindUser(character_id);
          user != nullptr && user->has_socket()) {
        user->socket().SendPacket(fsp::StarPlanetInvitationEnd());
      }
    }
    invitation_.reset();
  }
  if (event_) {
    EndEvent(false);
  }
  if (lucky_ticket_) {
    EndLuckyTicket();
  }
}

void StarPlanetWorldEvents::OnFieldChanged(user::User& user) {
  game::field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const uint32_t character_id = user.character_id();
  const bool shared = field->instance() == nullptr;
  if (event_ && shared && field->field_id() == event_->field_id()) {
    event_->OnUserEnter(*field, user, FieldClock::now());
    if (event_->HoldsField() &&
        !std::ranges::contains(screen_shown_, character_id)) {
      screen_shown_.push_back(character_id);
    }
  } else {
    if (event_) {
      event_->OnUserLeave(character_id);
    }
    if (const auto shown = std::ranges::find(screen_shown_, character_id);
        shown != screen_shown_.end()) {
      screen_shown_.erase(shown);
      if (user.has_socket()) {
        user.socket().SendPacket(fsp::StarPlanetScreenWorldEventHide());
      }
    }
  }
  if (lucky_ticket_ && shared && field->field_id() == spc::kStarPlanetPlaza) {
    sp_event::LuckyTicket::SpawnFrilly(*field);
  }
  if (invitation_ && IsAccepted(character_id) &&
      !IsStarPlanetHubField(*field)) {
    std::erase(invitation_->accepted, character_id);
    if (user.has_socket()) {
      user.socket().SendPacket(fsp::StarPlanetInvitationEnd());
    }
  }
}

void StarPlanetWorldEvents::OnUserLeave(const uint32_t character_id) {
  if (event_) {
    event_->OnUserLeave(character_id);
  }
  std::erase(screen_shown_, character_id);
  if (invitation_) {
    std::erase(invitation_->accepted, character_id);
  }
}

bool StarPlanetWorldEvents::IsBusy(const uint32_t character_id) const {
  return IsAccepted(character_id) ||
         (event_ && event_->HoldsField() && event_->IsPlayer(character_id));
}

bool StarPlanetWorldEvents::InWorldEvent(const user::User& user) const {
  return IsBusy(user.character_id()) ||
         std::ranges::contains(screen_shown_, user.character_id());
}

void StarPlanetWorldEvents::AcceptInvitation(user::User& user,
                                             const int32_t invitation_type) {
  if (!user.has_socket()) {
    return;
  }
  const uint32_t character_id = user.character_id();
  const bool matches =
      invitation_ &&
      invitation_type ==
          std::to_underlying(InvitationTypeOf(invitation_->kind));
  const int32_t max_players =
      server_.star_planet_data()->world_event_max_players;
  const bool accepted =
      matches && FieldClock::now() < invitation_->start_at &&
      std::ranges::contains(invitation_->invited, character_id) &&
      user.field() != nullptr && IsStarPlanetHubField(*user.field()) &&
      !server_.star_planet_matching().IsBusy(character_id) &&
      (IsAccepted(character_id) ||
       std::cmp_less(invitation_->accepted.size(), max_players));
  if (!accepted) {
    user.socket().SendPacket(fsp::StarPlanetInvitationRegisterAck(
        invitation_type, fsp::InvitationRegisterResult::kClosed));
    return;
  }
  if (!IsAccepted(character_id)) {
    invitation_->accepted.push_back(character_id);
  }
  user.socket().SendPacket(fsp::StarPlanetInvitationRegisterAck(
      invitation_type, fsp::InvitationRegisterResult::kWaiting));
  util::LogInfo("[StarPlanet] character {} accepted world event {}",
                character_id, invitation_type);
}

void StarPlanetWorldEvents::CancelInvitation(user::User& user,
                                             const int32_t invitation_type) {
  if (invitation_) {
    std::erase(invitation_->accepted, user.character_id());
  }
  if (user.has_socket()) {
    user.socket().SendPacket(fsp::StarPlanetInvitationRegisterAck(
        invitation_type, fsp::InvitationRegisterResult::kClosed));
  }
}

void StarPlanetWorldEvents::OnBingoCheckNumber(const user::User& user,
                                               const uint32_t cell,
                                               const uint32_t number) {
  if (event_) {
    event_->OnBingoCheckNumber(user, cell, number);
  }
}

void StarPlanetWorldEvents::OnBingoCheckBingo(const user::User& user,
                                              const uint32_t round) {
  game::field::Field* field = EventField();
  if (event_ && field != nullptr && user.field() == field) {
    event_->OnBingoCheckBingo(*field, user, round, FieldClock::now());
  }
}

void StarPlanetWorldEvents::OnRpsSelect(const user::User& user,
                                        const uint32_t select) {
  game::field::Field* field = EventField();
  if (event_ && field != nullptr && user.field() == field) {
    event_->OnRpsSelect(*field, user, select);
  }
}

std::expected<int32_t, StarPlanetClaimResult> StarPlanetWorldEvents::TakePhoto(
    user::User& user, const int32_t npc_template_id) {
  if (!event_ || user.field() == nullptr || user.field() != EventField()) {
    return std::unexpected(StarPlanetClaimResult::kClosed);
  }
  if (WorldEventQuestExInt(user, spc::kStarPlanetRaffleQuestEx,
                           spc::kStarPlanetPhotoSlotKey) == photo_slot_) {
    return std::unexpected(StarPlanetClaimResult::kAlreadyClaimed);
  }
  const std::expected<int32_t, StarPlanetClaimResult> points =
      event_->TakePhoto(user, npc_template_id);
  if (!points) {
    return points;
  }
  user.quests().SetQuestEx(spc::kStarPlanetRaffleQuestEx,
                           spc::kStarPlanetPhotoSlotKey,
                           std::to_string(photo_slot_));
  if (*points > 0) {
    user.star_planet().AddStarPoint(*points, "photo op");
  }
  return points;
}

StarPlanetLuckyTicketResult StarPlanetWorldEvents::DrawLuckyTicket(
    user::User& user) {
  if (!lucky_ticket_) {
    return {.result = StarPlanetClaimResult::kClosed};
  }
  if (WorldEventQuestExInt(user, spc::kStarPlanetRaffleQuestEx,
                           spc::kStarPlanetTicketSlotKey) ==
      lucky_ticket_slot_) {
    return {.result = StarPlanetClaimResult::kAlreadyClaimed};
  }
  const auto draw = lucky_ticket_->Draw(
      user.character_id(),
      HasStarPlanetFortuneBuff(user, spc::kFortuneAncestorBuff),
      HasStarPlanetFortuneBuff(user, spc::kFortuneTrialBuff), rng_);
  if (!draw) {
    return {.result = draw.error()};
  }
  user.quests().SetQuestEx(spc::kStarPlanetRaffleQuestEx,
                           spc::kStarPlanetTicketSlotKey,
                           std::to_string(lucky_ticket_slot_));
  return {.marks = draw->marks, .can_redraw = draw->can_redraw};
}

StarPlanetLuckyTicketResult StarPlanetWorldEvents::RedrawLuckyTicket(
    user::User& user) {
  if (!lucky_ticket_) {
    return {.result = StarPlanetClaimResult::kClosed};
  }
  const std::expected<int32_t, StarPlanetClaimResult> marks =
      lucky_ticket_->Redraw(
          user.character_id(),
          HasStarPlanetFortuneBuff(user, spc::kFortuneAncestorBuff), rng_);
  if (!marks) {
    return {.result = marks.error()};
  }
  return {.marks = *marks};
}

std::expected<int32_t, StarPlanetClaimResult>
StarPlanetWorldEvents::ClaimLuckyTicket(user::User& user) {
  if (!lucky_ticket_) {
    return std::unexpected(StarPlanetClaimResult::kClosed);
  }
  const std::expected<int32_t, StarPlanetClaimResult> marks =
      lucky_ticket_->Claim(user.character_id());
  if (!marks) {
    return std::unexpected(marks.error());
  }
  const auto& points = server_.star_planet_data()->lucky_ticket_star_points;
  const auto index = static_cast<size_t>(
      std::clamp(sp_event::kLuckyTicketMarkCount - *marks, 0,
                 static_cast<int32_t>(points.size()) - 1));
  user.star_planet().AddStarPoint(points[index], "lucky ticket");
  AddWorldEventCount(user, spc::kStarPlanetRaffleQuestEx);
  if (*marks == sp_event::kLuckyTicketMarkCount &&
      server_.star_planet_data()->world_event_prize_item != 0) {
    SetWorldEventPrize(user, StarPlanetWorldEventKind::kLuckyTicket, true);
  }
  util::LogInfo("[StarPlanet] character {} lucky ticket {} marks",
                user.character_id(), *marks);
  return points[index];
}

StarPlanetClaimResult StarPlanetWorldEvents::ClaimPrize(
    user::User& user, const StarPlanetWorldEventKind kind) {
  if (!HasPrize(user, kind)) {
    return StarPlanetClaimResult::kNotEligible;
  }
  const int32_t item_id = server_.star_planet_data()->world_event_prize_item;
  if (item_id == 0) {
    return StarPlanetClaimResult::kClosed;
  }
  const std::array<game::inventory::ItemDelta, 1> items{
      {{.item_id = item_id,
        .count = kWorldEventPrizeCount,
        .date_expire = util::NowUnixMillis() +
                       (kWorldEventPrizeDays * util::kMillisPerDay)}}};
  if (user.inventory().CanExchangeItems(items) ||
      user.inventory().ExchangeItems(items, 0, true)) {
    return StarPlanetClaimResult::kInventoryFull;
  }
  SetWorldEventPrize(user, kind, false);
  util::LogInfo("[StarPlanet] character {} claimed world event {} prize {}",
                user.character_id(), std::to_underlying(kind), item_id);
  return StarPlanetClaimResult::kDone;
}

bool StarPlanetWorldEvents::HasPrize(const user::User& user,
                                     const StarPlanetWorldEventKind kind) {
  const std::optional<WorldEventPrizeFlag> flag = PrizeFlagOf(kind);
  return flag && WorldEventQuestExInt(user, flag->quest_id, flag->key) == 1;
}

void StarPlanetWorldEvents::ScheduleTick() {
  if (ticking_ || stopped_) {
    return;
  }
  ticking_ = true;
  timer_.expires_after(kWorldEventTick);
  timer_.async_wait([this](const asio::error_code& error) {
    ticking_ = false;
    if (error || stopped_) {
      return;
    }
    Tick();
  });
}

void StarPlanetWorldEvents::Tick() {
  const FieldClock::time_point now = FieldClock::now();
  RunSchedule(util::NowUnixMillis(), now);
  if (invitation_ && now >= invitation_->start_at) {
    StartInvitationEvent(now);
  }
  if (event_ && !event_->Update(EventField(), rng_, now)) {
    EndEvent(true);
  }
  if (lucky_ticket_ && lucky_ticket_->Expired(now)) {
    EndLuckyTicket();
  }
  ScheduleTick();
}

void StarPlanetWorldEvents::RunSchedule(const int64_t now_millis,
                                        const FieldClock::time_point now) {
  const std::shared_ptr<const game::star_planet::StarPlanetData> data =
      server_.star_planet_data();
  const util::LocalWeekHour local = util::ToLocalWeekHour(now_millis);
  const int64_t hour_start = local.next_hour - util::kMillisPerHour;
  std::erase_if(fired_, [now_millis](const int64_t minute) {
    return minute <
           (now_millis / util::kMillisPerMinute) - kWorldEventFiredKeepMinutes;
  });
  const int64_t invite_millis =
      std::int64_t{std::max(data->world_event_invite_seconds, 0)} *
      util::kMillisPerSecond;
  for (const game::star_planet::StarPlanetWorldEventSlot& slot :
       data->world_events) {
    const auto kind = static_cast<StarPlanetWorldEventKind>(slot.kind);
    const int64_t lead = IsInvitationEvent(kind) ? invite_millis : 0;
    for (int32_t next = 0; next <= 1; ++next) {
      const int32_t hour = (local.hour + next) % 24;
      if (!IsWorldEventHour(*data, hour, slot.minute)) {
        continue;
      }
      const int64_t start = hour_start + (next * util::kMillisPerHour) +
                            (slot.minute * util::kMillisPerMinute);
      const int64_t fire_at = start - lead;
      const int64_t start_minute = start / util::kMillisPerMinute;
      if (now_millis < fire_at ||
          now_millis >= fire_at + kWorldEventLateMillis ||
          std::ranges::contains(fired_, start_minute)) {
        continue;
      }
      fired_.push_back(start_minute);
      Fire(kind, now + std::chrono::milliseconds{start - now_millis},
           start_minute);
    }
  }
}

void StarPlanetWorldEvents::Fire(const StarPlanetWorldEventKind kind,
                                 const FieldClock::time_point start_at,
                                 const int64_t slot_minute) {
  const FieldClock::time_point now = FieldClock::now();
  switch (kind) {
    case StarPlanetWorldEventKind::kHundredBingo:
    case StarPlanetWorldEventKind::kHundredRps:
      OpenInvitation(kind, start_at);
      return;
    case StarPlanetWorldEventKind::kPhotography:
      StartPhotography(now, slot_minute);
      return;
    case StarPlanetWorldEventKind::kLuckyTicket:
      StartLuckyTicket(now, slot_minute);
      return;
  }
  util::LogWarn("[StarPlanet] world event kind {} has no event",
                std::to_underlying(kind));
}

void StarPlanetWorldEvents::OpenInvitation(
    const StarPlanetWorldEventKind kind,
    const FieldClock::time_point start_at) {
  if (invitation_ || event_) {
    util::LogWarn("[StarPlanet] world event {} skipped, one still runs",
                  std::to_underlying(kind));
    return;
  }
  const auto limit = std::chrono::duration_cast<std::chrono::seconds>(
      start_at - FieldClock::now());
  const net::OutPacket packet = fsp::StarPlanetInvitationRunMatching(
      std::to_underlying(InvitationTypeOf(kind)),
      static_cast<int32_t>(std::max<int64_t>(limit.count(), 0)),
      kInvitationMarkUol,
      kind == StarPlanetWorldEventKind::kHundredBingo
          ? kInvitationBingoEffectUol
          : kInvitationRpsEffectUol);
  std::vector<uint32_t> invited;
  server_.ForEachUser([this, &packet, &invited, kind](user::User& user) {
    if (CanBeInvited(user, kind)) {
      invited.push_back(user.character_id());
      user.socket().SendPacket(packet);
    }
  });
  util::LogInfo("[StarPlanet] world event {} invited {} players",
                std::to_underlying(kind), invited.size());
  StarPlanetWorldEventInvitation& invitation = invitation_.emplace();
  invitation.kind = kind;
  invitation.start_at = start_at;
  invitation.invited = std::move(invited);
}

void StarPlanetWorldEvents::StartInvitationEvent(
    const FieldClock::time_point now) {
  if (!invitation_) {
    return;
  }
  const StarPlanetWorldEventInvitation invitation = std::move(*invitation_);
  invitation_.reset();
  std::vector<user::User*> players;
  std::vector<uint32_t> ids;
  for (const uint32_t character_id : invitation.accepted) {
    user::User* user = server_.FindUser(character_id);
    if (user == nullptr || !user->has_socket()) {
      continue;
    }
    user->socket().SendPacket(fsp::StarPlanetInvitationEnd());
    if (!IsReadyForWorldEvent(*user) ||
        server_.star_planet_matching().IsBusy(character_id)) {
      continue;
    }
    players.push_back(user);
    ids.push_back(character_id);
  }
  const std::shared_ptr<const game::star_planet::StarPlanetData> data =
      server_.star_planet_data();
  if (std::cmp_less(ids.size(), data->world_event_min_players)) {
    util::LogInfo("[StarPlanet] world event {} skipped with {} players",
                  std::to_underlying(invitation.kind), ids.size());
    return;
  }
  event_.emplace(invitation.kind, spc::kStarPlanetEventPlaza, ids, *data, rng_,
                 now);
  game::field::FieldManager& manager = server_.field_manager();
  for (user::User* user : players) {
    if (!manager.TransferUser(
            *user, WorldEventTransferTarget(spc::kStarPlanetEventPlaza), now)) {
      event_->OnUserLeave(user->character_id());
    }
  }
  util::LogInfo("[StarPlanet] world event {} starts with {} players",
                std::to_underlying(invitation.kind), ids.size());
}

void StarPlanetWorldEvents::StartPhotography(const FieldClock::time_point now,
                                             const int64_t slot_minute) {
  if (event_) {
    util::LogWarn("[StarPlanet] photo op skipped, another event runs");
    return;
  }
  photo_slot_ = slot_minute;
  event_.emplace(StarPlanetWorldEventKind::kPhotography, spc::kStarPlanetPlaza,
                 std::span<const uint32_t>{}, *server_.star_planet_data(), rng_,
                 now);
  if (game::field::Field* field = EventField()) {
    for (user::User* user : field->user_pool().users()) {
      event_->OnUserEnter(*field, *user, now);
    }
  }
  util::LogInfo("[StarPlanet] photo op starts");
}

void StarPlanetWorldEvents::StartLuckyTicket(const FieldClock::time_point now,
                                             const int64_t slot_minute) {
  if (lucky_ticket_) {
    return;
  }
  lucky_ticket_slot_ = slot_minute;
  lucky_ticket_.emplace(*server_.star_planet_data(), now);
  if (game::field::Field* field = server_.field_manager().Find(
          {.field_id = spc::kStarPlanetPlaza,
           .instance = game::field::kSharedInstance})) {
    sp_event::LuckyTicket::SpawnFrilly(*field);
  }
  util::LogInfo("[StarPlanet] lucky ticket starts");
}

void StarPlanetWorldEvents::EndEvent(const bool completed) {
  if (!event_) {
    return;
  }
  game::field::Field* field = EventField();
  sp_event::StarPlanetWorldEvent event = std::move(*event_);
  event_.reset();
  const std::vector<sp_event::WorldEventAward> awards =
      event.Close(field, completed);
  screen_shown_.clear();
  for (const sp_event::WorldEventAward& award : awards) {
    ApplyAward(award, event.kind());
  }
  util::LogInfo("[StarPlanet] world event {} ended, {} awards",
                std::to_underlying(event.kind()), awards.size());
  if (field == nullptr || !event.HoldsField()) {
    return;
  }
  std::vector<uint32_t> ids;
  for (const user::User* user : field->user_pool().users()) {
    ids.push_back(user->character_id());
  }
  game::field::FieldManager& manager = server_.field_manager();
  const FieldClock::time_point now = FieldClock::now();
  for (const uint32_t character_id : ids) {
    if (user::User* user = server_.FindUser(character_id);
        user != nullptr && user->field() != nullptr &&
        user->field()->field_id() == event.field_id()) {
      static_cast<void>(manager.TransferUser(
          *user, WorldEventTransferTarget(spc::kStarPlanetPlaza), now));
    }
  }
}

void StarPlanetWorldEvents::EndLuckyTicket() {
  lucky_ticket_.reset();
  if (game::field::Field* field = server_.field_manager().Find(
          {.field_id = spc::kStarPlanetPlaza,
           .instance = game::field::kSharedInstance})) {
    sp_event::LuckyTicket::RemoveFrilly(*field);
  }
  util::LogInfo("[StarPlanet] lucky ticket ends");
}

void StarPlanetWorldEvents::ApplyAward(
    const sp_event::WorldEventAward& award,
    const StarPlanetWorldEventKind kind) const {
  user::User* user = server_.FindUser(award.character_id);
  if (user == nullptr || user->state() != user::UserState::kInField) {
    return;
  }
  user->star_planet().RefreshDay();
  if (award.star_points > 0) {
    user->star_planet().AddStarPoint(award.star_points, "world event");
  }
  const size_t counter =
      kind == StarPlanetWorldEventKind::kHundredBingo ? 2 : 1;
  AddWorldEventCount(*user, spc::kStarPlanetEventCounters[counter]);
  if (award.first_place &&
      server_.star_planet_data()->world_event_prize_item != 0) {
    SetWorldEventPrize(*user, kind, true);
  }
}

bool StarPlanetWorldEvents::CanBeInvited(
    const user::User& user, const StarPlanetWorldEventKind kind) const {
  return IsReadyForWorldEvent(user) &&
         !server_.star_planet_matching().IsBusy(user.character_id()) &&
         !HasPrize(user, kind);
}

bool StarPlanetWorldEvents::IsAccepted(const uint32_t character_id) const {
  return invitation_ &&
         std::ranges::contains(invitation_->accepted, character_id);
}

game::field::Field* StarPlanetWorldEvents::EventField() const {
  if (!event_) {
    return nullptr;
  }
  return server_.field_manager().Find(
      {.field_id = event_->field_id(),
       .instance = game::field::kSharedInstance});
}

}  // namespace lonems::server
