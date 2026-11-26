#include "server/channel/star_planet_matching.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/star_planet/star_planet.h"
#include "game/star_planet/star_planet_data.h"
#include "net/client_socket.h"
#include "net/packets/field/star_planet_matching_packet.h"
#include "server/channel/channel_server.h"
#include "server/channel/star_planet_world_events.h"
#include "user/social/user_mini_room.h"
#include "user/social/user_party.h"
#include "user/star_planet/user_star_planet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "world/party/party.h"

namespace lonems::server {

namespace {

namespace spm = net::packets::star_planet_matching;
namespace sp_run = game::field::star_planet;
using game::constants::StarPlanetMiniGame;
using spm::StarPlanetMatchingErrorCode;
using user::StarPlanetMatchingType;

constexpr std::chrono::milliseconds kStarPlanetMatchingTick{250};

// A matched warp tears down whatever the user is doing, so it waits for none
[[nodiscard]] bool IsReadyForStarPlanetRun(const user::User& user) {
  constexpr user::UserActivities kRunBlockers{
      user::UserActivity::kShop,         user::UserActivity::kTrunk,
      user::UserActivity::kTrunkMove,    user::UserActivity::kMiniRoom,
      user::UserActivity::kMiniRoomSave, user::UserActivity::kRewardBoxClaim,
      user::UserActivity::kStoreBank,    user::UserActivity::kGachapon};
  const game::field::Field* field = user.field();
  if (field == nullptr || field->instance() != nullptr ||
      user.state() != user::UserState::kInField || user.dead()) {
    return false;
  }
  const int32_t field_id = field->field_id();
  return game::constants::IsStarPlanetField(field_id) &&
         !game::constants::IsStarPlanetGameField(field_id) &&
         user.mini_room().mini_room_sn() == 0 && !user.Busy(kRunBlockers);
}

// CUIStarPlanetMiniGameConfig shows category 0 only
constexpr int32_t kStarPlanetOptionCategory = 0;

// UI.wz/UIMiniGame.img/custom/element/info/<game>/0 option count, by game id
constexpr std::array<int32_t, 10> kStarPlanetOptionCounts{0, 5, 2, 9, 0,
                                                          0, 2, 0, 0, 2};

int32_t StarPlanetOptionCount(const StarPlanetMiniGame game) {
  const auto index = static_cast<size_t>(std::to_underlying(game));
  return index < kStarPlanetOptionCounts.size() ? kStarPlanetOptionCounts[index]
                                                : 0;
}

bool IsSoloGame(const game::star_planet::StarPlanetGameRule& rule) {
  return rule.max_users <= 1;
}

int32_t PartyMinUsers(const game::star_planet::StarPlanetGameRule& rule) {
  return rule.party_min_users > 0 ? rule.party_min_users : rule.min_users;
}

int32_t PartyMaxUsers(const game::star_planet::StarPlanetGameRule& rule) {
  return rule.party_max_users > 0 ? rule.party_max_users : rule.max_users;
}

std::optional<StarPlanetMiniGame> MatchingGameOf(const int32_t game_id) {
  return game::constants::ToStarPlanetMiniGame(game_id);
}

}  // namespace

StarPlanetMatching::StarPlanetMatching(ChannelServer& server)
    : server_(server), timer_(server.game_context()) {}

std::shared_ptr<const game::star_planet::StarPlanetData>
StarPlanetMatching::data() const {
  return server_.star_planet_data();
}

bool StarPlanetMatching::OpenWindow(user::User& user,
                                    const StarPlanetMiniGame game,
                                    const int32_t arena_field_id) {
  const std::shared_ptr<const game::star_planet::StarPlanetData> rules = data();
  const game::star_planet::StarPlanetGameRule* rule = rules->FindGame(game);
  if (rule == nullptr || !sp_run::HasStarPlanetRun(game) ||
      server_.star_planet_world_events().IsBusy(user.character_id())) {
    return false;
  }
  if (const Ticket* ticket = Find(user.character_id());
      ticket != nullptr &&
      ticket->state != StarPlanetTicketState::kWindowOpen) {
    return false;
  }
  Erase(user.character_id());
  AddTicket({.character_id = user.character_id(), .game = game});
  user.star_planet().set_arena_return(
      {.game = game, .field_id = arena_field_id});

  const world::party::PartyMembers& party = user.party().party_members();
  const bool in_party = party.party_id != 0;
  std::array<int32_t, 16> owned{};
  size_t owned_count = 0;
  const game::character::StarPlanetGameRecord* record =
      game::star_planet::FindStarPlanetGame(user.character_data().records(),
                                            game);
  const uint32_t owned_bits =
      record != nullptr ? record->option_owned
                        : game::character::StarPlanetGameRecord{}.option_owned;
  for (int32_t option = 0; option < StarPlanetOptionCount(game); ++option) {
    if ((owned_bits & (1U << static_cast<uint32_t>(option))) != 0) {
      owned[owned_count++] = option;
    }
  }
  const std::array categories{spm::StarPlanetMatchingCategory{
      .category = kStarPlanetOptionCategory,
      .options = std::span<const int32_t>(owned).first(owned_count)}};
  const std::span<const spm::StarPlanetMatchingCategory> shown =
      StarPlanetOptionCount(game) > 0
          ? std::span<const spm::StarPlanetMatchingCategory>(categories)
          : std::span<const spm::StarPlanetMatchingCategory>();
  user.socket().SendPacket(spm::StarPlanetMatchingOpenUI(
      std::to_underlying(game), party.leader_id, in_party,
      in_party ? PartyMinUsers(*rule) : rule->min_users,
      in_party ? PartyMaxUsers(*rule) : rule->max_users, shown));
  return true;
}

bool StarPlanetMatching::StartDirect(user::User& user,
                                     const StarPlanetMiniGame game,
                                     const bool solo,
                                     const int32_t arena_field_id) {
  const std::shared_ptr<const game::star_planet::StarPlanetData> rules = data();
  const game::star_planet::StarPlanetGameRule* rule = rules->FindGame(game);
  if (rule == nullptr || !sp_run::HasStarPlanetRun(game) ||
      IsBusy(user.character_id()) ||
      server_.star_planet_world_events().IsBusy(user.character_id())) {
    return false;
  }
  Erase(user.character_id());
  user.star_planet().set_arena_return(
      {.game = game, .field_id = arena_field_id});
  const Ticket& ticket =
      AddTicket({.character_id = user.character_id(),
                 .game = game,
                 .state = StarPlanetTicketState::kTransfer,
                 .matching_type = solo || IsSoloGame(*rule)
                                      ? StarPlanetMatchingType::kSolo
                                      : StarPlanetMatchingType::kMatched,
                 .order = next_order_++,
                 .match_id = next_match_id_++});
  StartRun(ticket.match_id);
  return true;
}

void StarPlanetMatching::Register(user::User& user, const int32_t game_id) {
  Ticket* ticket = Find(user.character_id());
  const std::optional<StarPlanetMiniGame> game = MatchingGameOf(game_id);
  if (ticket == nullptr || !game || ticket->game != *game ||
      ticket->state != StarPlanetTicketState::kWindowOpen) {
    util::LogWarn("[StarPlanet] {} CP 601 for game {} without its window",
                  user.character_id(), game_id);
    return;
  }
  const std::shared_ptr<const game::star_planet::StarPlanetData> rules = data();
  const game::star_planet::StarPlanetGameRule* rule = rules->FindGame(*game);
  if (rule == nullptr || !sp_run::HasStarPlanetRun(*game)) {
    SendError(user.character_id(), *game,
              StarPlanetMatchingErrorCode::kUnavailable);
    Erase(user.character_id());
    return;
  }
  if (RefusePenalized(user, *game)) {
    Erase(user.character_id());
    return;
  }
  if (server_.star_planet_world_events().IsBusy(user.character_id())) {
    SendError(user.character_id(), *game,
              StarPlanetMatchingErrorCode::kUnavailable);
    Erase(user.character_id());
    return;
  }
  if (!IsReadyForStarPlanetRun(user)) {
    SendError(user.character_id(), *game,
              StarPlanetMatchingErrorCode::kEnterFailed);
    Erase(user.character_id());
    return;
  }
  const StarPlanetMatchingClock::time_point now =
      StarPlanetMatchingClock::now();
  if (IsSoloGame(*rule)) {
    ticket->state = StarPlanetTicketState::kTransfer;
    ticket->matching_type = StarPlanetMatchingType::kSolo;
    ticket->order = next_order_++;
    ticket->match_id = next_match_id_++;
    ticket->registered = now;
    std::array group{ticket};
    user.socket().SendPacket(spm::StarPlanetMatchingRegisterAck(game_id));
    Transfer(group, now);
    return;
  }
  if (user.party().party_members().party_id != 0) {
    SendError(user.character_id(), *game,
              StarPlanetMatchingErrorCode::kInParty);
    return;
  }
  ticket->state = StarPlanetTicketState::kRegistered;
  ticket->matching_type = StarPlanetMatchingType::kMatched;
  ticket->order = next_order_++;
  ticket->registered = now;
  user.socket().SendPacket(spm::StarPlanetMatchingRegisterAck(game_id));
  util::LogInfo("[StarPlanet] {} waits for game {}", user.character_id(),
                game_id);
  TryMatch(*game, now);
  ScheduleTick();
}

void StarPlanetMatching::UnRegister(user::User& user, const int32_t game_id) {
  Ticket* ticket = Find(user.character_id());
  if (ticket == nullptr ||
      std::cmp_not_equal(std::to_underlying(ticket->game), game_id)) {
    return;
  }
  switch (ticket->state) {
    case StarPlanetTicketState::kWindowOpen:
    case StarPlanetTicketState::kTransfer:
      return;
    case StarPlanetTicketState::kRegistered:
      ticket->state = StarPlanetTicketState::kWindowOpen;
      user.socket().SendPacket(spm::StarPlanetMatchingUnRegisterAck(game_id));
      return;
    case StarPlanetTicketState::kWaitAssent:
      BreakMatch(ticket->match_id, user.character_id(), true,
                 StarPlanetMatchingClock::now());
      return;
  }
}

void StarPlanetMatching::JoinPartyPlay(user::User& user,
                                       const int32_t game_id) {
  const Ticket* ticket = Find(user.character_id());
  const std::optional<StarPlanetMiniGame> game = MatchingGameOf(game_id);
  if (ticket == nullptr || !game || ticket->game != *game ||
      ticket->state != StarPlanetTicketState::kWindowOpen) {
    return;
  }
  const std::shared_ptr<const game::star_planet::StarPlanetData> rules = data();
  const game::star_planet::StarPlanetGameRule* rule = rules->FindGame(*game);
  if (rule == nullptr || IsSoloGame(*rule) ||
      !sp_run::HasStarPlanetRun(*game)) {
    SendError(user.character_id(), *game,
              StarPlanetMatchingErrorCode::kUnavailable);
    Erase(user.character_id());
    return;
  }
  const world::party::PartyMembers& party = user.party().party_members();
  if (party.party_id == 0) {
    SendError(user.character_id(), *game,
              StarPlanetMatchingErrorCode::kNotInParty);
    return;
  }
  if (party.leader_id != user.character_id()) {
    SendError(user.character_id(), *game,
              StarPlanetMatchingErrorCode::kNotPartyLeader);
    return;
  }
  if (RefusePenalized(user, *game)) {
    Erase(user.character_id());
    return;
  }
  std::vector<user::User*> members{&user};
  const int32_t field_id =
      user.field() != nullptr ? user.field()->field_id() : 0;
  for (const uint32_t member_id : party.character_ids) {
    if (member_id == 0 || member_id == user.character_id()) {
      continue;
    }
    user::User* member = server_.FindUser(member_id);
    if (member == nullptr || member->field() == nullptr ||
        member->field()->field_id() != field_id ||
        member->field()->instance() != nullptr) {
      SendError(user.character_id(), *game,
                StarPlanetMatchingErrorCode::kPartyMemberElsewhere);
      return;
    }
    if (IsBusy(member_id)) {
      SendError(user.character_id(), *game,
                StarPlanetMatchingErrorCode::kPartyMemberWaiting);
      Erase(user.character_id());
      return;
    }
    if (member->star_planet().record().matching_penalty_until >
            util::NowUnixMillis() ||
        server_.star_planet_world_events().IsBusy(member_id)) {
      SendError(user.character_id(), *game,
                StarPlanetMatchingErrorCode::kPartyMemberBlocked);
      Erase(user.character_id());
      return;
    }
    members.push_back(member);
  }
  if (std::cmp_less(members.size(), PartyMinUsers(*rule))) {
    SendError(user.character_id(), *game,
              StarPlanetMatchingErrorCode::kNotEnoughPeople);
    return;
  }
  if (std::cmp_greater(members.size(), PartyMaxUsers(*rule))) {
    SendError(user.character_id(), *game,
              StarPlanetMatchingErrorCode::kTooManyPeople);
    return;
  }
  const StarPlanetMatchingClock::time_point now =
      StarPlanetMatchingClock::now();
  const uint64_t match_id = next_match_id_++;
  for (user::User* member : members) {
    if (member != &user) {
      static_cast<void>(OpenWindow(*member, *game, field_id));
    }
    Erase(member->character_id());
    AddTicket({.character_id = member->character_id(),
               .game = *game,
               .state = StarPlanetTicketState::kRegistered,
               .matching_type = StarPlanetMatchingType::kPartyPlay,
               .order = next_order_++,
               .match_id = match_id,
               .registered = now});
    member->star_planet().set_arena_return(
        {.game = *game, .field_id = field_id});
    member->socket().SendPacket(spm::StarPlanetMatchingRegisterAck(game_id));
  }
  util::LogInfo("[StarPlanet] party {} of {} plays game {}", party.party_id,
                members.size(), game_id);
  const std::vector<Ticket*> group = MatchOf(match_id);
  Transfer(group, now);
}

void StarPlanetMatching::TransferAssent(user::User& user,
                                        const int32_t game_id) {
  Ticket* ticket = Find(user.character_id());
  if (ticket == nullptr ||
      std::cmp_not_equal(std::to_underlying(ticket->game), game_id) ||
      ticket->state != StarPlanetTicketState::kWaitAssent) {
    return;
  }
  ticket->assented = true;
  const std::vector<Ticket*> group = MatchOf(ticket->match_id);
  if (std::ranges::all_of(
          group, [](const Ticket* member) { return member->assented; })) {
    Transfer(group, StarPlanetMatchingClock::now());
  }
}

void StarPlanetMatching::CloseWindow(const user::User& user,
                                     const int32_t game_id) {
  const Ticket* ticket = Find(user.character_id());
  if (ticket != nullptr &&
      std::cmp_equal(std::to_underlying(ticket->game), game_id) &&
      ticket->state == StarPlanetTicketState::kWindowOpen) {
    Erase(user.character_id());
  }
}

void StarPlanetMatching::SetCustomizingOption(user::User& user,
                                              const int32_t game_id,
                                              const int32_t category,
                                              const int32_t option) {
  const std::optional<StarPlanetMiniGame> game = MatchingGameOf(game_id);
  if (!game || category != kStarPlanetOptionCategory || option < 0 ||
      option >= StarPlanetOptionCount(*game)) {
    util::LogWarn("[StarPlanet] {} CP 579 game {} category {} option {}",
                  user.character_id(), game_id, category, option);
    return;
  }
  game::character::StarPlanetGameRecord& record =
      game::star_planet::MutableStarPlanetGame(
          user.mutable_character_data().mutable_records(), *game);
  if (option != 0 &&
      (record.option_owned & (1U << static_cast<uint32_t>(option))) == 0) {
    util::LogWarn("[StarPlanet] {} picked unowned option {} of game {}",
                  user.character_id(), option, game_id);
    return;
  }
  record.option_selected = static_cast<uint8_t>(option);
  user.MarkDirty();
}

void StarPlanetMatching::Reenter(user::User& user) {
  const std::optional<user::StarArenaReturn> back =
      user.star_planet().arena_return();
  if (!back || !ReturnToArena(user)) {
    return;
  }
  static_cast<void>(OpenWindow(user, back->game, back->field_id));
}

bool StarPlanetMatching::ReturnToArena(user::User& user) const {
  const std::optional<user::StarArenaReturn>& back =
      user.star_planet().arena_return();
  const game::field::Field* field = user.field();
  if (!back || field == nullptr ||
      field->field_id() != game::constants::StarPlanetMapsOf(back->game).exit) {
    return false;
  }
  game::field::TransferTarget target;
  target.field_id = back->field_id;
  return server_.field_manager().TransferUser(user, target,
                                              game::field::FieldClock::now());
}

bool StarPlanetMatching::IsBusy(const uint32_t character_id) const {
  const Ticket* ticket = Find(character_id);
  return ticket != nullptr &&
         ticket->state != StarPlanetTicketState::kWindowOpen;
}

bool StarPlanetMatching::BlocksMigration(const uint32_t character_id) const {
  const Ticket* ticket = Find(character_id);
  return ticket != nullptr &&
         (ticket->state == StarPlanetTicketState::kWaitAssent ||
          ticket->state == StarPlanetTicketState::kTransfer);
}

void StarPlanetMatching::OnUserLeave(const uint32_t character_id) {
  const Ticket* ticket = Find(character_id);
  if (ticket == nullptr) {
    return;
  }
  if (ticket->match_id != 0) {
    BreakMatch(ticket->match_id, character_id, false,
               StarPlanetMatchingClock::now());
  }
  Erase(character_id);
}

void StarPlanetMatching::OnFieldChanged(const user::User& user) {
  const game::field::Field* field = user.field();
  if (Find(user.character_id()) == nullptr ||
      (field != nullptr && field->instance() == nullptr &&
       game::constants::IsStarArenaFloor(field->field_id()))) {
    return;
  }
  OnUserLeave(user.character_id());
}

void StarPlanetMatching::OnPartyChanged(const user::User& user) {
  const Ticket* ticket = Find(user.character_id());
  if (ticket == nullptr ||
      ticket->state == StarPlanetTicketState::kWindowOpen) {
    return;
  }
  const StarPlanetMiniGame game = ticket->game;
  const world::party::PartyMembers& party = user.party().party_members();
  if (ticket->matching_type == StarPlanetMatchingType::kPartyPlay) {
    const std::vector<Ticket*> group = MatchOf(ticket->match_id);
    const bool kept =
        party.party_id != 0 &&
        std::ranges::all_of(group, [&party](const Ticket* member) {
          return party.FindSlot(member->character_id).has_value();
        });
    if (kept) {
      return;
    }
    for (const Ticket* member : group) {
      SendError(member->character_id, game,
                StarPlanetMatchingErrorCode::kPartyMemberBlocked);
    }
    const uint64_t match_id = ticket->match_id;
    EraseMatch(match_id);
    return;
  }
  if (ticket->state == StarPlanetTicketState::kRegistered &&
      party.party_id != 0) {
    SendError(user.character_id(), game, StarPlanetMatchingErrorCode::kInParty);
    Erase(user.character_id());
    AddTicket({.character_id = user.character_id(), .game = game});
  }
}

void StarPlanetMatching::Stop() {
  stopped_ = true;
  timer_.cancel();
  for (std::vector<Ticket>& bucket : buckets_) {
    bucket.clear();
  }
  game_of_.clear();
}

std::vector<StarPlanetMatching::Ticket>& StarPlanetMatching::Bucket(
    const StarPlanetMiniGame game) {
  return buckets_[static_cast<size_t>(std::to_underlying(game))];
}

const std::vector<StarPlanetMatching::Ticket>& StarPlanetMatching::Bucket(
    const StarPlanetMiniGame game) const {
  return buckets_[static_cast<size_t>(std::to_underlying(game))];
}

StarPlanetMatching::Ticket& StarPlanetMatching::AddTicket(Ticket ticket) {
  const uint32_t character_id = ticket.character_id;
  const StarPlanetMiniGame game = ticket.game;
  game_of_.insert_or_assign(character_id, game);
  return Bucket(game).emplace_back(ticket);
}

StarPlanetMatching::Ticket* StarPlanetMatching::Find(
    const uint32_t character_id) {
  const auto mapped = game_of_.find(character_id);
  if (mapped == game_of_.end()) {
    return nullptr;
  }
  std::vector<Ticket>& bucket = Bucket(mapped->second);
  const auto found =
      std::ranges::find(bucket, character_id, &Ticket::character_id);
  return found != bucket.end() ? &*found : nullptr;
}

const StarPlanetMatching::Ticket* StarPlanetMatching::Find(
    const uint32_t character_id) const {
  const auto mapped = game_of_.find(character_id);
  if (mapped == game_of_.end()) {
    return nullptr;
  }
  const std::vector<Ticket>& bucket = Bucket(mapped->second);
  const auto found =
      std::ranges::find(bucket, character_id, &Ticket::character_id);
  return found != bucket.end() ? &*found : nullptr;
}

std::vector<StarPlanetMatching::Ticket*> StarPlanetMatching::MatchOf(
    const uint64_t match_id) {
  std::vector<Ticket*> group;
  if (match_id == 0) {
    return group;
  }
  for (std::vector<Ticket>& bucket : buckets_) {
    for (Ticket& ticket : bucket) {
      if (ticket.match_id == match_id) {
        group.push_back(&ticket);
      }
    }
    if (!group.empty()) {
      break;
    }
  }
  std::ranges::sort(group, {}, &Ticket::order);
  return group;
}

void StarPlanetMatching::Erase(const uint32_t character_id) {
  const auto mapped = game_of_.find(character_id);
  if (mapped == game_of_.end()) {
    return;
  }
  std::vector<Ticket>& bucket = Bucket(mapped->second);
  std::erase_if(bucket, [character_id](const Ticket& ticket) {
    return ticket.character_id == character_id;
  });
  game_of_.erase(mapped);
}

void StarPlanetMatching::EraseMatch(const uint64_t match_id) {
  if (match_id == 0) {
    return;
  }
  for (std::vector<Ticket>& bucket : buckets_) {
    if (bucket.empty()) {
      continue;
    }
    bool removed = false;
    std::erase_if(bucket, [this, match_id, &removed](const Ticket& ticket) {
      if (ticket.match_id != match_id) {
        return false;
      }
      game_of_.erase(ticket.character_id);
      removed = true;
      return true;
    });
    if (removed) {
      break;
    }
  }
}

void StarPlanetMatching::SendError(
    const uint32_t character_id, const StarPlanetMiniGame game,
    const StarPlanetMatchingErrorCode error) const {
  if (user::User* user = server_.FindUser(character_id)) {
    user->socket().SendPacket(
        spm::StarPlanetMatchingError(std::to_underlying(game), error));
  }
  util::LogInfo("[StarPlanet] {} matching error {} for game {}", character_id,
                std::to_underlying(error), std::to_underlying(game));
}

bool StarPlanetMatching::RefusePenalized(user::User& user,
                                         const StarPlanetMiniGame game) const {
  if (user.star_planet().record().matching_penalty_until <=
      util::NowUnixMillis()) {
    return false;
  }
  user.star_planet().SendPenaltyQuestEx();
  SendError(user.character_id(), game,
            StarPlanetMatchingErrorCode::kDeclinePenalty);
  return true;
}

void StarPlanetMatching::Transfer(
    const std::span<Ticket* const> group,
    const StarPlanetMatchingClock::time_point now) {
  const auto transfer_wait =
      std::chrono::milliseconds(data()->matching_transfer_millis);
  for (Ticket* ticket : group) {
    ticket->state = StarPlanetTicketState::kTransfer;
    ticket->deadline = now + transfer_wait;
    if (user::User* user = server_.FindUser(ticket->character_id)) {
      user->socket().SendPacket(
          spm::StarPlanetMatchingTransfer(std::to_underlying(ticket->game)));
    }
  }
  ScheduleTick();
}

void StarPlanetMatching::BreakMatch(
    const uint64_t match_id, const uint32_t breaker_id, const bool penalty,
    const StarPlanetMatchingClock::time_point now) {
  const std::vector<Ticket*> group = MatchOf(match_id);
  if (group.empty()) {
    return;
  }
  const StarPlanetMiniGame game = group.front()->game;
  const bool transfer =
      group.front()->state == StarPlanetTicketState::kTransfer;
  const bool party_play =
      group.front()->matching_type == StarPlanetMatchingType::kPartyPlay;
  std::vector<uint32_t> removed;
  for (Ticket* ticket : group) {
    const bool breaker =
        ticket->character_id == breaker_id ||
        (penalty && breaker_id == 0 && !transfer && !ticket->assented);
    if (breaker) {
      if (penalty) {
        if (user::User* user = server_.FindUser(ticket->character_id)) {
          sp_run::ApplyMatchingPenalty(*user, data()->matching_penalty_seconds);
        }
        SendError(ticket->character_id, game,
                  StarPlanetMatchingErrorCode::kDeclinePenalty);
      } else if (ticket->character_id != breaker_id) {
        SendError(ticket->character_id, game,
                  StarPlanetMatchingErrorCode::kEnterFailed);
      }
      removed.push_back(ticket->character_id);
      continue;
    }
    if (party_play) {
      SendError(ticket->character_id, game,
                StarPlanetMatchingErrorCode::kEnterFailed);
      removed.push_back(ticket->character_id);
      continue;
    }
    SendError(ticket->character_id, game,
              transfer ? StarPlanetMatchingErrorCode::kNotEnoughPlayersRestart
                       : StarPlanetMatchingErrorCode::kNotAcceptedRestart);
    ticket->state = StarPlanetTicketState::kRegistered;
    ticket->match_id = 0;
    ticket->assented = false;
  }
  for (const uint32_t character_id : removed) {
    Erase(character_id);
  }
  TryMatch(game, now);
}

void StarPlanetMatching::TryMatch(
    const StarPlanetMiniGame game,
    const StarPlanetMatchingClock::time_point now) {
  std::vector<Ticket>& bucket = Bucket(game);
  if (bucket.empty()) {
    return;
  }
  const std::shared_ptr<const game::star_planet::StarPlanetData> rules = data();
  const game::star_planet::StarPlanetGameRule* rule = rules->FindGame(game);
  if (rule == nullptr) {
    return;
  }
  std::vector<Ticket*> waiting;
  for (Ticket& ticket : bucket) {
    if (ticket.state == StarPlanetTicketState::kRegistered &&
        ticket.matching_type == StarPlanetMatchingType::kMatched) {
      waiting.push_back(&ticket);
    }
  }
  if (waiting.empty()) {
    return;
  }
  std::ranges::sort(waiting, {}, &Ticket::order);
  const auto max_users = static_cast<size_t>(std::max(rule->max_users, 1));
  const auto min_users = static_cast<size_t>(std::max(rule->min_users, 1));
  const auto waited = std::chrono::seconds(rules->matching_wait_seconds);
  while (!waiting.empty()) {
    size_t take = 0;
    if (waiting.size() >= max_users) {
      take = max_users;
    } else if (waiting.size() >= min_users &&
               now - waiting.front()->registered >= waited) {
      take = waiting.size();
    } else {
      return;
    }
    const uint64_t match_id = next_match_id_++;
    const auto deadline =
        now + std::chrono::milliseconds(rules->matching_assent_millis);
    for (size_t index = 0; index < take; ++index) {
      Ticket* ticket = waiting[index];
      ticket->state = StarPlanetTicketState::kWaitAssent;
      ticket->match_id = match_id;
      ticket->assented = false;
      ticket->deadline = deadline;
      if (user::User* user = server_.FindUser(ticket->character_id)) {
        user->socket().SendPacket(
            spm::StarPlanetMatchingWaitAssent(std::to_underlying(game)));
      }
    }
    util::LogInfo("[StarPlanet] game {} matched {} players",
                  std::to_underlying(game), take);
    waiting.erase(waiting.begin(),
                  waiting.begin() + static_cast<std::ptrdiff_t>(take));
  }
}

void StarPlanetMatching::StartRun(const uint64_t match_id) {
  const std::vector<Ticket*> group = MatchOf(match_id);
  if (group.empty()) {
    return;
  }
  const StarPlanetMiniGame game = group.front()->game;
  const StarPlanetMatchingType type = group.front()->matching_type;
  std::vector<user::User*> users;
  std::vector<uint32_t> ids;
  std::vector<uint32_t> lost;
  for (const Ticket* ticket : group) {
    user::User* user = server_.FindUser(ticket->character_id);
    if (user == nullptr || !IsReadyForStarPlanetRun(*user)) {
      lost.push_back(ticket->character_id);
      continue;
    }
    users.push_back(user);
    ids.push_back(ticket->character_id);
  }
  if (!lost.empty()) {
    for (const uint32_t character_id : lost) {
      SendError(character_id, game, StarPlanetMatchingErrorCode::kEnterFailed);
      Erase(character_id);
    }
    BreakMatch(match_id, 0, false, StarPlanetMatchingClock::now());
    return;
  }
  EraseMatch(match_id);
  game::field::FieldManager& manager = server_.field_manager();
  if (sp_run::CountStarPlanetRuns(manager) >= sp_run::kMaxStarPlanetRuns) {
    for (const uint32_t character_id : ids) {
      SendError(character_id, game, StarPlanetMatchingErrorCode::kUnavailable);
    }
    return;
  }
  sp_run::StarPlanetRunStart start{
      .game = game, .matching_type = type, .members = ids, .data = data()};
  if (sp_run::StartStarPlanetRun(manager, std::move(start), users,
                                 game::field::FieldClock::now()) == nullptr) {
    for (const uint32_t character_id : ids) {
      SendError(character_id, game, StarPlanetMatchingErrorCode::kEnterFailed);
    }
  }
}

void StarPlanetMatching::Tick() {
  const StarPlanetMatchingClock::time_point now =
      StarPlanetMatchingClock::now();
  std::vector<uint64_t> due_transfers;
  std::vector<uint64_t> due_assents;
  for (const std::vector<Ticket>& bucket : buckets_) {
    for (const Ticket& ticket : bucket) {
      if (ticket.match_id == 0 || now < ticket.deadline) {
        continue;
      }
      std::vector<uint64_t>& due =
          ticket.state == StarPlanetTicketState::kTransfer ? due_transfers
                                                           : due_assents;
      if (ticket.state != StarPlanetTicketState::kRegistered &&
          std::ranges::find(due, ticket.match_id) == due.end()) {
        due.push_back(ticket.match_id);
      }
    }
  }
  for (const uint64_t match_id : due_assents) {
    BreakMatch(match_id, 0, true, now);
  }
  for (const uint64_t match_id : due_transfers) {
    StartRun(match_id);
  }
  for (const StarPlanetMiniGame game : game::constants::kStarPlanetMiniGames) {
    if (!Bucket(game).empty()) {
      TryMatch(game, now);
    }
  }
  ScheduleTick();
}

void StarPlanetMatching::ScheduleTick() {
  const bool waiting =
      std::ranges::any_of(buckets_, [](const std::vector<Ticket>& bucket) {
        return std::ranges::any_of(bucket, [](const Ticket& ticket) {
          return ticket.state != StarPlanetTicketState::kWindowOpen;
        });
      });
  if (ticking_ || stopped_ || !waiting) {
    return;
  }
  ticking_ = true;
  timer_.expires_after(kStarPlanetMatchingTick);
  timer_.async_wait([this](const asio::error_code& error) {
    ticking_ = false;
    if (error || stopped_) {
      return;
    }
    Tick();
  });
}

}  // namespace lonems::server
