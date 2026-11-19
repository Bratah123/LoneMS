#include "game/mini_room/mini_room_pool.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/constants/level_constants.h"
#include "game/constants/mini_room_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/mini_room/mini_room.h"
#include "game/stat/character_temporary_stat.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"

namespace lonems::game::mini_room {

namespace {

namespace packets = net::packets::mini_room;
using constants::MiniRoomEnterResult;
using constants::MiniRoomInviteResult;
using constants::MiniRoomLeaveReason;

constexpr int32_t kFieldIdPrefixDivisor = 1'000'000;

bool HasMiniGameDialogConflict(const user::User& user) {
  constexpr user::UserActivities kDialogBlockers{
      user::UserActivity::kConversation, user::UserActivity::kStoreBank,
      user::UserActivity::kTrunkMove};
  return user.trunk_loading() || user.Busy(kDialogBlockers);
}

[[nodiscard]] int32_t DayNumber(const int64_t now) {
  return static_cast<int32_t>(now / constants::kMillisPerDay);
}

// What a low level character may still trade today, or nullopt for no limit
[[nodiscard]] std::optional<int64_t> TradeMoneyLeft(
    const character::CharacterData& character, const int64_t now) {
  if (character.character_stat().level > constants::kTradeMoneyLimitLevel) {
    return std::nullopt;
  }
  const int64_t used = character.trade_money_day() == DayNumber(now)
                           ? character.trade_money_today()
                           : 0;
  return std::max<int64_t>(0, constants::kTradeMoneyDailyLimit - used);
}

}  // namespace

const MiniRoom* MiniRoomPool::FindEntrusted(const uint32_t employer_id) const {
  for (const MiniRoom& room : rooms_.objects()) {
    const EntrustedShop* shop = room.entrusted_shop();
    if (shop != nullptr && shop->employer_id == employer_id) {
      return &room;
    }
  }
  return nullptr;
}

MiniRoom* MiniRoomPool::RoomOf(user::User& user, uint8_t* slot) {
  if (user.mini_room_sn() == 0) {
    return nullptr;
  }
  MiniRoom* room = rooms_.Find(user.mini_room_sn());
  const std::optional<uint8_t> found =
      room != nullptr ? room->SlotOf(user.character_id()) : std::nullopt;
  if (!found) {
    user.set_mini_room_sn(0);
    return nullptr;
  }
  if (slot != nullptr) {
    *slot = *found;
  }
  return room;
}

user::User* MiniRoomPool::UserAt(const MiniRoom& room,
                                 const uint8_t slot) const {
  const uint32_t id = room.user(slot);
  return id != 0 ? field_.user_pool().Find(id) : nullptr;
}

std::array<const user::User*, constants::kShopMaxUsers> MiniRoomPool::SlotUsers(
    const MiniRoom& room) const {
  std::array<const user::User*, constants::kShopMaxUsers> users{};
  for (uint8_t slot = 0; slot < room.max_users(); ++slot) {
    users[slot] = UserAt(room, slot);
  }
  return users;
}

void MiniRoomPool::SendToRoom(const MiniRoom& room,
                              const net::OutPacket& packet,
                              const user::User* except) const {
  const user::User* first = nullptr;
  size_t recipients = 0;
  for (uint8_t slot = 0; slot < room.max_users(); ++slot) {
    user::User* user = UserAt(room, slot);
    if (user == nullptr || user == except) {
      continue;
    }
    user->socket().SendBroadcastPacket(packet);
    first = first == nullptr ? user : first;
    ++recipients;
  }
  if (first != nullptr) {
    first->socket().LogBroadcast(packet, recipients);
  }
}

void MiniRoomPool::RefuseEnter(user::User& user,
                               const MiniRoomEnterResult result,
                               const std::string_view reason) {
  util::LogDebug("[MiniRoom] {} refused ({}): {}", user.character_id(),
                 std::to_underlying(result), reason);
  user.socket().SendPacket(packets::EnterResultRefused(result));
}

bool MiniRoomPool::CanUseRoom(const user::User& user) const {
  constexpr user::UserActivities kRoomBlockers{
      user::UserActivity::kMiniRoom, user::UserActivity::kShop,
      user::UserActivity::kTrunk, user::UserActivity::kMiniRoomSave};
  const int32_t field_id = field_.field_id();
  return user.state() == user::UserState::kInField && user.field() == &field_ &&
         user.character_data().character_stat().hp > 0 &&
         !user.Busy(kRoomBlockers) &&
         field_id / kFieldIdPrefixDivisor != constants::kNoTradeFieldPrefix &&
         field_.field_template().field_type() !=
             constants::kBattleModeFieldType &&
         !item::IsHubsvrCoreField(static_cast<uint32_t>(field_id));
}

void MiniRoomPool::UpdateBalloon(const MiniRoom& room) const {
  if (const EntrustedShop* shop = room.entrusted_shop()) {
    field_.employee_pool().UpdateBalloon(shop->employer_id, &room,
                                         field_.user_pool());
    return;
  }
  if (!room.open()) {
    return;
  }
  field_.user_pool().Broadcast(
      packets::UserMiniRoomBalloon(room.user(kOwnerSlot), &room));
}

void MiniRoomPool::RemoveBalloon(const MiniRoom& room) const {
  if (room.entrusted_shop() != nullptr || !room.open()) {
    return;
  }
  field_.user_pool().Broadcast(
      packets::UserMiniRoomBalloon(room.user(kOwnerSlot), nullptr));
}

void MiniRoomPool::Join(MiniRoom& room, user::User& user, const uint8_t slot,
                        const MiniRoomClock::time_point now) {
  (void)now;
  room.SetUser(slot, user.character_id());
  user.set_mini_room_sn(room.sn());
  const auto users = SlotUsers(room);
  user.socket().SendPacket(
      packets::EnterResult(room, slot, std::span(users).first(room.max_users()),
                           util::NowUnixMillis()));
  if (slot != kOwnerSlot || room.entrusted_shop() == nullptr) {
    SendToRoom(room, packets::Enter(slot, user, room), &user);
  }
  if (EntrustedShop* shop = room.entrusted_shop();
      shop != nullptr && slot != kOwnerSlot) {
    if (shop->visits.size() == constants::kEntrustedShopVisitLog) {
      shop->visits.erase(shop->visits.begin());
    }
    shop->visits.push_back({.name = std::string(NameOf(user)),
                            .entered_at = util::NowUnixMillis(),
                            .stay = 0});
  }
  UpdateBalloon(room);
}

void MiniRoomPool::ReleaseHolds(MiniRoom& room, const uint8_t slot) {
  if (room.IsMiniGame()) {
    return;
  }
  user::User* user = UserAt(room, slot);
  if (user == nullptr) {
    return;
  }
  std::vector<HeldOffer> offers;
  if (TradingRoom* trade = room.trading_room()) {
    for (const auto& offer : trade->sides[slot].items) {
      if (offer) {
        offers.push_back(*offer);
      }
    }
    trade->sides[slot] = TradeSide{};
  } else if (PersonalShop* shop = room.personal_shop();
             shop != nullptr && slot == kOwnerSlot) {
    for (const ShopItem& item : shop->items) {
      offers.push_back(item.held);
    }
    shop->items.clear();
  } else if (EntrustedShop* entrusted = room.entrusted_shop();
             entrusted != nullptr && slot == kOwnerSlot) {
    for (const ShopItem& item : entrusted->preparing) {
      offers.push_back(item.held);
    }
    entrusted->preparing.clear();
  }
  user->ReleaseHeldItems(offers, false);
}

void MiniRoomPool::RemoveFromRoom(MiniRoom& room, const uint8_t slot,
                                  const MiniRoomLeaveReason reason,
                                  const bool tell_self) {
  user::User* user = UserAt(room, slot);
  if (tell_self && user != nullptr) {
    user->socket().SendPacket(packets::Leave(slot, reason));
  }
  ReleaseHolds(room, slot);
  if (EntrustedShop* shop = room.entrusted_shop();
      shop != nullptr && slot != kOwnerSlot && user != nullptr) {
    const std::string_view name = NameOf(*user);
    for (EntrustedShopVisit& visit : std::views::reverse(shop->visits)) {
      if (visit.name == name && visit.stay == 0) {
        visit.stay =
            std::max<int64_t>(1, util::NowUnixMillis() - visit.entered_at);
        break;
      }
    }
  }
  room.SetUser(slot, 0);
  if (user != nullptr) {
    user->set_mini_room_sn(0);
  }
  if (room.IsMiniGame()) {
    SendToRoom(room, packets::Leave(slot));
  } else {
    SendToRoom(room, packets::Leave(slot, MiniRoomLeaveReason::kUserRequest));
  }
  UpdateBalloon(room);
}

void MiniRoomPool::Destroy(const field::ObjectId sn,
                           const MiniRoomLeaveReason reason) {
  MiniRoom* room = rooms_.Find(sn);
  if (room == nullptr) {
    return;
  }
  RemoveBalloon(*room);
  for (uint8_t slot = 0; slot < room->max_users(); ++slot) {
    user::User* user = UserAt(*room, slot);
    if (user == nullptr) {
      continue;
    }
    user->socket().SendPacket(packets::Leave(slot, reason));
    ReleaseHolds(*room, slot);
    user->set_mini_room_sn(0);
    room->SetUser(slot, 0);
  }
  std::erase_if(entrusted_expiry_,
                [sn](const auto& entry) { return entry.first == sn; });
  rooms_.Erase(sn);
}

void MiniRoomPool::OnCreateTrade(user::User& user) {
  if (user.mini_room_sn() != 0) {
    util::LogDebug("[MiniRoom] {} created a trade while in a room",
                   user.character_id());
    return;
  }
  if (!CanUseRoom(user)) {
    RefuseEnter(user, MiniRoomEnterResult::kBusy, "not free to trade");
    return;
  }
  MiniRoom room(MiniRoomType::kTradingRoom, constants::kTradingRoomMaxUsers,
                TradingRoom{});
  const field::ObjectId sn = rooms_.Insert(std::move(room));
  MiniRoom* created = rooms_.Find(sn);
  created->set_sn(sn);
  created->set_position(user.position().x, user.position().y);
  Join(*created, user, kOwnerSlot, MiniRoomClock::now());
  util::LogDebug("[MiniRoom] {} opened trade {}", user.character_id(), sn);
}

void MiniRoomPool::OnCreateMiniGame(user::User& user, const MiniRoomType type,
                                    const MiniGameCreateRequest& request,
                                    const MiniRoomClock::time_point now) {
  if (user.mini_room_sn() != 0) {
    util::LogDebug("[MiniRoom] {} created mini-game while in a room",
                   user.character_id());
    return;
  }
  using stat::CharacterTemporaryStat;
  const auto& temporary = user.temporary_stats();
  const auto& remote = user.remote_state();
  if (!CanUseRoom(user) || HasMiniGameDialogConflict(user) ||
      !remote.ad_board.empty() || remote.portable_chair_id != 0 ||
      remote.field_seat_id != user::kNoFieldSeat ||
      user.position().foothold == 0 ||
      temporary.IsSet(CharacterTemporaryStat::kRideVehicle) ||
      temporary.IsSet(CharacterTemporaryStat::kMorph) ||
      temporary.IsSet(CharacterTemporaryStat::kDarkSight) ||
      temporary.IsSet(CharacterTemporaryStat::kSneak)) {
    RefuseEnter(user, MiniRoomEnterResult::kBusy, "not free to play");
    return;
  }
  if ((field_.field_template().field_limit() &
       constants::kFieldOptMiniGameLimit) != 0) {
    RefuseEnter(user, MiniRoomEnterResult::kNotAvailableFieldGame,
                "field forbids mini games");
    return;
  }
  const auto title = util::TrimAscii(request.title);
  const auto& inventory =
      user.character_data().inventory(inventory::InventoryType::kEtc);
  if (title.empty() || title.size() > constants::kMaxMiniGameTitleLength ||
      request.password.size() > constants::kMaxMiniGamePasswordLength ||
      request.position == 0 || request.position > inventory.slot_count()) {
    RefuseEnter(user, MiniRoomEnterResult::kPermissionDenied,
                "bad room parameters");
    return;
  }
  const auto* kit = inventory.Find(static_cast<int16_t>(request.position));
  const int32_t item_id = kit != nullptr ? item::Base(kit->item).item_id : 0;
  const bool omok = type == MiniRoomType::kOmok &&
                    request.spec < constants::kOmokSetCount &&
                    item_id == constants::kOmokFirstItem + request.spec;
  const bool memory = type == MiniRoomType::kMemoryGame &&
                      request.spec < constants::kMemoryCardCounts.size() &&
                      item_id == constants::kMemoryGameKit;
  if (!omok && !memory) {
    RefuseEnter(user, MiniRoomEnterResult::kPermissionDenied,
                "invalid mini-game kit or spec");
    return;
  }
  MiniRoom room(
      type, constants::kMiniGameMaxUsers,
      omok ? MiniRoomDetail{OmokRoom{}} : MiniRoomDetail{MemoryGameRoom{}});
  room.set_title(std::string(title));
  room.set_password(std::string(request.password));
  room.set_spec(request.spec);
  room.set_position(user.position().x, user.position().y);
  const auto sn = rooms_.Insert(std::move(room));
  MiniRoom& created = *rooms_.Find(sn);
  created.set_sn(sn);
  Join(created, user, kOwnerSlot, now);
}

void MiniRoomPool::OnCreateRefused(user::User& user, const MiniRoomType) {
  if (user.mini_room_sn() != 0) {
    return;
  }
  RefuseEnter(user, MiniRoomEnterResult::kPermissionDenied,
              "invalid or unsupported room create");
}

void MiniRoomPool::OnInvite(user::User& user, const uint32_t target_id,
                            const MiniRoomClock::time_point now) {
  MiniRoom* room = RoomOf(user);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  if (trade == nullptr || room->user(kOwnerSlot) != user.character_id() ||
      room->user_count() != 1) {
    util::LogDebug("[MiniRoom] {} invited with no trade of its own",
                   user.character_id());
    return;
  }
  user::User* target = field_.user_pool().Find(target_id);
  if (target == nullptr || target == &user) {
    user.socket().SendPacket(
        packets::InviteResult(MiniRoomInviteResult::kNoCharacter, {}));
    return;
  }
  if (!user.TryMiniRoomInvite(now) || !CanUseRoom(*target)) {
    user.socket().SendPacket(packets::InviteResult(
        MiniRoomInviteResult::kCannotInvite, NameOf(*target)));
    return;
  }
  trade->invited = target_id;
  target->socket().SendPacket(
      packets::Invite(room->type(), NameOf(user), room->sn()));
}

void MiniRoomPool::OnInviteResult(user::User& user, const field::ObjectId sn,
                                  const uint8_t code) {
  MiniRoom* room = rooms_.Find(sn);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  if (trade == nullptr || trade->invited != user.character_id()) {
    return;
  }
  trade->invited = 0;
  user::User* inviter = UserAt(*room, kOwnerSlot);
  if (inviter == nullptr) {
    return;
  }
  const auto result = code == std::to_underlying(MiniRoomInviteResult::kBlocked)
                          ? MiniRoomInviteResult::kBlocked
                          : MiniRoomInviteResult::kRejected;
  inviter->socket().SendPacket(packets::InviteResult(result, NameOf(user)));
}

void MiniRoomPool::OnEnter(user::User& user, const field::ObjectId sn,
                           const std::string_view password,
                           const MiniRoomClock::time_point now) {
  if (user.mini_room_sn() != 0) {
    util::LogDebug("[MiniRoom] {} entered {} while in a room",
                   user.character_id(), sn);
    return;
  }
  MiniRoom* room = rooms_.Find(sn);
  if (room == nullptr) {
    RefuseEnter(user, MiniRoomEnterResult::kNoRoom, "no such room");
    return;
  }
  if (!CanUseRoom(user)) {
    RefuseEnter(user,
                user.character_data().character_stat().hp <= 0
                    ? MiniRoomEnterResult::kDead
                    : MiniRoomEnterResult::kBusy,
                "not free to enter");
    return;
  }
  const std::string_view name = NameOf(user);
  if (TradingRoom* trade = room->trading_room()) {
    if (trade->invited != user.character_id()) {
      RefuseEnter(user, MiniRoomEnterResult::kNoRoom, "not invited");
      return;
    }
    trade->invited = 0;
  } else if (const PersonalShop* shop = room->personal_shop();
             shop != nullptr || room->IsMiniGame()) {
    if (!room->open()) {
      RefuseEnter(user, MiniRoomEnterResult::kNoRoom, "room not open");
      return;
    }
    if (shop != nullptr &&
        std::ranges::any_of(shop->blacklist, [&](const std::string& banned) {
          return util::EqualsIgnoreCase(banned, name);
        })) {
      RefuseEnter(user, MiniRoomEnterResult::kOnBlockedList, "blacklisted");
      return;
    }
    if (room->password() != password) {
      RefuseEnter(user, MiniRoomEnterResult::kInvalidPassword, "password");
      return;
    }
    if (room->IsMiniGame() && HasMiniGameDialogConflict(user)) {
      RefuseEnter(user, MiniRoomEnterResult::kBusy, "dialog open");
      return;
    }
  } else if (const EntrustedShop* entrusted = room->entrusted_shop()) {
    if (entrusted->account_id == user.account_id()) {
      if (room->user(kOwnerSlot) != 0) {
        RefuseEnter(user, MiniRoomEnterResult::kBusy, "already managed");
        return;
      }
      for (uint8_t slot = 1; slot < room->max_users(); ++slot) {
        if (room->user(slot) != 0) {
          RemoveFromRoom(*room, slot, MiniRoomLeaveReason::kStartManage, true);
        }
      }
      Join(*room, user, kOwnerSlot, now);
      util::LogDebug("[MiniRoom] {} manages Hired Merchant {}",
                     user.character_id(), sn);
      return;
    }
    if (entrusted->state != EntrustedShopState::kOpen) {
      RefuseEnter(user, MiniRoomEnterResult::kNoRoom, "merchant not open");
      return;
    }
    if (room->user(kOwnerSlot) != 0) {
      RefuseEnter(user, MiniRoomEnterResult::kIsManaging, "owner inside");
      return;
    }
    if (std::ranges::any_of(entrusted->blacklist,
                            [&](const std::string& banned) {
                              return util::EqualsIgnoreCase(banned, name);
                            })) {
      RefuseEnter(user, MiniRoomEnterResult::kOnBlockedList, "blacklisted");
      return;
    }
  } else {
    RefuseEnter(user, MiniRoomEnterResult::kNoRoom, "room type");
    return;
  }
  const std::optional<uint8_t> slot = room->FreeSlot(1);
  if (!slot) {
    RefuseEnter(user, MiniRoomEnterResult::kFull, "room full");
    return;
  }
  Join(*room, user, *slot, now);
}

void MiniRoomPool::OnCheckSsn2Enter(user::User& user,
                                    const field::ObjectId sn) {
  const MiniRoom* room = rooms_.Find(sn);
  const EntrustedShop* shop =
      room != nullptr ? room->entrusted_shop() : nullptr;
  if (user.mini_room_sn() != 0) {
    util::LogDebug("[MiniRoom] {} re-entered {} while in a room",
                   user.character_id(), sn);
    return;
  }
  if (shop == nullptr || shop->account_id != user.account_id()) {
    RefuseEnter(user, MiniRoomEnterResult::kNoRoom, "no merchant to manage");
    return;
  }
  user.socket().SendPacket(packets::CheckSsn2Enter(room->type(), sn));
}

void MiniRoomPool::OnChat(user::User& user, const std::string_view text,
                          const MiniRoomClock::time_point now) {
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  if (room == nullptr || text.empty() ||
      text.size() > constants::kMaxMiniRoomChatLength ||
      !user.TryMiniRoomRequest(now)) {
    return;
  }
  SendToRoom(*room, packets::UserChat(slot, NameOf(user), text));
  if (EntrustedShop* shop = room->entrusted_shop()) {
    if (shop->chat.size() == constants::kEntrustedShopChatLog) {
      shop->chat.erase(shop->chat.begin());
    }
    std::string line(NameOf(user));
    line.append(" : ").append(text);
    shop->chat.push_back({.text = std::move(line), .slot = slot});
  }
}

std::optional<MiniRoomSave> MiniRoomPool::OnBalloon(
    user::User& user, const MiniRoomClock::time_point now) {
  MiniRoom* room = RoomOf(user);
  if (room == nullptr || room->user(kOwnerSlot) != user.character_id() ||
      room->open()) {
    return std::nullopt;
  }
  if (PersonalShop* shop = room->personal_shop()) {
    shop->open = true;
    UpdateBalloon(*room);
    util::LogDebug("[MiniRoom] {} opened Personal Shop {}", user.character_id(),
                   room->sn());
    return std::nullopt;
  }
  if (MiniGameRoom* game = room->mini_game()) {
    game->phase = MiniGamePhase::kOpen;
    UpdateBalloon(*room);
    return std::nullopt;
  }
  if (room->entrusted_shop() != nullptr) {
    return OpenEntrustedShop(*room, user, now);
  }
  return std::nullopt;
}

void MiniRoomPool::OnLeave(user::User& user) { OnUserLeave(user); }

void MiniRoomPool::EndMiniGamesForShutdown() {
  for (MiniRoom& room : rooms_.objects()) {
    if (MiniGameRoom* game = room.mini_game();
        game != nullptr && game->game_on()) {
      game->phase = MiniGamePhase::kOpen;
    }
  }
}

void MiniRoomPool::OnUserLeave(user::User& user) {
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  if (room == nullptr) {
    user.set_mini_room_sn(0);
    return;
  }
  if (room->trading_room() != nullptr) {
    CancelTrade(*room, MiniRoomLeaveReason::kClosed, &user);
    return;
  }
  if (room->IsMiniGame()) {
    LeaveMiniGame(*room, slot, MiniRoomLeaveReason::kUserRequest, false);
    return;
  }
  if (EntrustedShop* shop = room->entrusted_shop()) {
    if (slot != kOwnerSlot) {
      RemoveFromRoom(*room, slot, MiniRoomLeaveReason::kUserRequest, false);
      return;
    }
    if (shop->state == EntrustedShopState::kPreparing) {
      Destroy(room->sn(), MiniRoomLeaveReason::kUserRequest);
      return;
    }
    EndManage(*room);
    return;
  }
  if (slot == kOwnerSlot) {
    ReleaseHolds(*room, kOwnerSlot);
    room->SetUser(kOwnerSlot, 0);
    user.set_mini_room_sn(0);
    if (PersonalShop* shop = room->personal_shop();
        shop != nullptr && shop->open) {
      field_.user_pool().Broadcast(
          packets::UserMiniRoomBalloon(user.character_id(), nullptr));
      shop->open = false;
    }
    Destroy(room->sn(), MiniRoomLeaveReason::kHostOut);
    return;
  }
  RemoveFromRoom(*room, slot, MiniRoomLeaveReason::kUserRequest, false);
}

void MiniRoomPool::CancelTrade(MiniRoom& room, const MiniRoomLeaveReason reason,
                               const user::User* leaver) {
  const field::ObjectId sn = room.sn();
  const std::array<user::User*, constants::kTradingRoomMaxUsers> users{
      UserAt(room, 0), UserAt(room, 1)};
  for (uint8_t slot = 0; slot < constants::kTradingRoomMaxUsers; ++slot) {
    if (users[slot] == nullptr) {
      continue;
    }
    ReleaseHolds(room, slot);
    users[slot]->set_mini_room_sn(0);
    const auto other = static_cast<uint8_t>(1 - slot);
    if (users[slot] != leaver && users[other] != nullptr) {
      users[slot]->socket().SendPacket(packets::Leave(other, reason));
    }
  }
  rooms_.Erase(sn);
}

void MiniRoomPool::OnTradePutItem(user::User& user,
                                  const TradePutItemRequest& request,
                                  const MiniRoomClock::time_point now) {
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[MiniRoom] {} trade put refused: {}", user.character_id(),
                   reason);
    user.ApplyInventoryChange({}, true);
  };
  if (trade == nullptr || room->user_count() != room->max_users()) {
    refuse("no partner");
    return;
  }
  TradeSide& side = trade->sides[slot];
  if (trade->locked()) {
    refuse("already confirmed");
    return;
  }
  if (request.slot < 1 || request.slot > constants::kTradingRoomSlotCount ||
      side.items[request.slot - 1U]) {
    refuse("bad trade slot");
    return;
  }
  if (request.tab < inventory::InventoryType::kEquip ||
      request.tab > inventory::InventoryType::kEtc) {
    refuse("bad tab");
    return;
  }
  const character::CharacterData& character = user.character_data();
  const inventory::Inventory& inventory = character.inventory(request.tab);
  const inventory::InventoryItem* slot_item = inventory.Find(request.position);
  if (request.position < 1 ||
      std::cmp_greater(request.position, inventory.slot_count()) ||
      slot_item == nullptr || inventory.held(request.position) != 0) {
    refuse("no free item there");
    return;
  }
  const item::ItemSlotBase& base = item::Base(slot_item->item);
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&slot_item->item);
  const int32_t number = bundle != nullptr ? bundle->number : 1;
  const int64_t unix_now = util::NowUnixMillis();
  if (!item::CanTrade(slot_item->item, character) ||
      (base.date_expire != 0 && base.date_expire <= unix_now)) {
    user.socket().SendPacket(packets::TradeRestraintItem());
    refuse("not tradable");
    return;
  }
  if (request.count <= 0 || request.count > number ||
      (item::IsRechargeableItem(base.item_id) && request.count != number)) {
    refuse("bad count");
    return;
  }
  (void)now;
  const HeldOffer offer{.tab = request.tab,
                        .position = request.position,
                        .sn = slot_item->sn,
                        .item_id = base.item_id,
                        .count = request.count};
  user.HoldItem(request.tab, request.position, request.count);
  side.items[request.slot - 1U] = offer;
  const std::optional<item::ItemSlot> shown =
      OfferedItem(user.character_data(), offer, offer.count);
  if (!shown) {
    return;
  }
  for (uint8_t viewer = 0; viewer < room->max_users(); ++viewer) {
    if (user::User* member = UserAt(*room, viewer)) {
      member->socket().SendPacket(
          packets::TradePutItem(viewer == slot ? 0 : 1, request.slot, *shown));
    }
  }
}

void MiniRoomPool::OnTradePutMoney(user::User& user, const int64_t money,
                                   const MiniRoomClock::time_point now) {
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  const auto unlock = [&] {
    user.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  };
  if (trade == nullptr || room->user_count() != room->max_users() ||
      !user.TryMiniRoomRequest(now)) {
    unlock();
    return;
  }
  TradeSide& side = trade->sides[slot];
  const character::CharacterData& character = user.character_data();
  if (trade->locked() || money < 0 || money > constants::kMaxMoney ||
      money > character.character_stat().money) {
    unlock();
    return;
  }
  if (const auto left = TradeMoneyLeft(character, util::NowUnixMillis());
      left && money > *left) {
    user.socket().SendPacket(packets::TradeMoneyLimit());
    unlock();
    return;
  }
  side.money = money;
  unlock();
  for (uint8_t viewer = 0; viewer < room->max_users(); ++viewer) {
    if (user::User* member = UserAt(*room, viewer)) {
      member->socket().SendPacket(
          packets::TradePutMoney(viewer == slot ? 0 : 1, money));
    }
  }
}

std::optional<MiniRoomSave> MiniRoomPool::OnTrade(
    user::User& user, const std::span<const TradeItemCheck> items,
    const MiniRoomClock::time_point now) {
  (void)items;
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  if (trade == nullptr || room->user_count() != room->max_users()) {
    return std::nullopt;
  }
  if (trade->sides[slot].confirmed) {
    return std::nullopt;
  }
  trade->sides[slot].confirmed = true;
  if (!trade->sides[1 - slot].confirmed) {
    if (user::User* partner = UserAt(*room, static_cast<uint8_t>(1 - slot))) {
      partner->socket().SendPacket(packets::Trade());
    }
    return std::nullopt;
  }
  return CommitTrade(*room, now);
}

std::optional<MiniRoomSave> MiniRoomPool::OnItemCrc(
    user::User& user, const std::span<const TradeItemCheck> items,
    const MiniRoomClock::time_point now) {
  (void)now;
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  TradingRoom* trade = room != nullptr ? room->trading_room() : nullptr;
  if (trade == nullptr) {
    return std::nullopt;
  }
  const TradeSide& partner = trade->sides[1 - slot];
  size_t offered = 0;
  for (const auto& offer : partner.items) {
    offered += offer ? 1 : 0;
  }
  const bool matches =
      items.size() == offered &&
      std::ranges::all_of(items, [&](const TradeItemCheck& check) {
        return std::ranges::any_of(partner.items, [&](const auto& offer) {
          return offer && offer->item_id == check.item_id;
        });
      });
  if (!matches) {
    util::LogDebug("[MiniRoom] {} trade item check failed",
                   user.character_id());
    CancelTrade(*room, MiniRoomLeaveReason::kItemCrcFailed, nullptr);
  }
  return std::nullopt;
}

std::optional<MiniRoomSave> MiniRoomPool::CommitTrade(
    MiniRoom& room, const MiniRoomClock::time_point now) {
  (void)now;
  TradingRoom& trade = *room.trading_room();
  std::array<user::User*, constants::kTradingRoomMaxUsers> users{
      UserAt(room, 0), UserAt(room, 1)};
  if (users[0] == nullptr || users[1] == nullptr) {
    CancelTrade(room, MiniRoomLeaveReason::kClosed, nullptr);
    return std::nullopt;
  }
  const int64_t unix_now = util::NowUnixMillis();
  const auto fail = [&](const MiniRoomLeaveReason reason,
                        const std::string_view why) {
    util::LogDebug("[MiniRoom] trade {} failed: {}", room.sn(), why);
    CancelTrade(room, reason, nullptr);
    return std::nullopt;
  };
  std::array<std::vector<item::ItemSlot>, 2> incoming;
  for (size_t side = 0; side < 2; ++side) {
    const character::CharacterData& giver = users[side]->character_data();
    for (const auto& offer : trade.sides[side].items) {
      if (!offer) {
        continue;
      }
      if (!IsOfferIntact(giver, *offer, unix_now)) {
        return fail(MiniRoomLeaveReason::kTradeFail, "an offer changed");
      }
      std::optional<item::ItemSlot> item =
          OfferedItem(giver, *offer, offer->count);
      if (!item) {
        return fail(MiniRoomLeaveReason::kTradeFail, "an offer is gone");
      }
      incoming[1 - side].push_back(std::move(*item));
    }
    const int64_t money = trade.sides[side].money;
    if (money > giver.character_stat().money) {
      return fail(MiniRoomLeaveReason::kTradeFail, "offer money gone");
    }
  }
  for (size_t side = 0; side < 2; ++side) {
    const character::CharacterData& receiver = users[side]->character_data();
    const auto plan = inventory::PlanPlaceMany(receiver, incoming[side]);
    if (!plan) {
      return fail(plan.error() == inventory::InventoryError::kOnlyItem
                      ? MiniRoomLeaveReason::kOnlyItem
                      : MiniRoomLeaveReason::kTradeFail,
                  "no room for the items");
    }
    const int64_t gain = AfterTradeFee(trade.sides[1 - side].money);
    const int64_t loss = trade.sides[side].money;
    if (receiver.character_stat().money - loss + gain > constants::kMaxMoney) {
      return fail(MiniRoomLeaveReason::kTradeFail, "money cap");
    }
    if (users[side]->available_item_sns() < incoming[1 - side].size()) {
      return fail(MiniRoomLeaveReason::kTradeFail, "no serials");
    }
  }
  std::array<std::vector<inventory::InventoryItem>, 2> moved;
  for (size_t side = 0; side < 2; ++side) {
    for (const auto& offer : trade.sides[side].items) {
      if (!offer) {
        continue;
      }
      if (auto taken = users[side]->TakeHeldItem(*offer, offer->count)) {
        item::ClearStorableAfterTrade(taken->item);
        moved[1 - side].push_back(std::move(*taken));
      }
    }
    trade.sides[side].items = {};
  }
  for (size_t side = 0; side < 2; ++side) {
    user::User& receiver = *users[side];
    if (!receiver.PlaceItems(moved[side], false)) {
      util::LogError("[MiniRoom] trade {} could not place items for {}",
                     room.sn(), receiver.character_id());
    }
  }
  for (size_t side = 0; side < 2; ++side) {
    const int64_t money = trade.sides[side].money;
    if (money == 0) {
      continue;
    }
    character::CharacterData& giver_data =
        users[side]->mutable_character_data();
    if (const auto left = TradeMoneyLeft(giver_data, unix_now)) {
      const int32_t day = DayNumber(unix_now);
      const int64_t used = giver_data.trade_money_day() == day
                               ? giver_data.trade_money_today()
                               : 0;
      giver_data.set_trade_money(day, used + money);
    }
  }
  for (size_t side = 0; side < 2; ++side) {
    const int64_t delta =
        AfterTradeFee(trade.sides[1 - side].money) - trade.sides[side].money;
    if (delta != 0 && !users[side]->IncMoney(delta, false)) {
      util::LogError("[MiniRoom] trade {} could not move {} mesos for {}",
                     room.sn(), delta, users[side]->character_id());
    }
  }
  for (uint8_t slot = 0; slot < 2; ++slot) {
    users[slot]->socket().SendPacket(packets::Leave(
        static_cast<uint8_t>(1 - slot), MiniRoomLeaveReason::kTradeDone));
    users[slot]->set_mini_room_sn(0);
  }
  const field::ObjectId sn = room.sn();
  util::LogInfo("[MiniRoom] trade {} done between {} and {}", sn,
                users[0]->character_id(), users[1]->character_id());
  MiniRoomSave save;
  save.shard_key = std::min(users[0]->character_id(), users[1]->character_id());
  save.character_ids = {users[0]->character_id(), users[1]->character_id()};
  save.character_count = 2;
  rooms_.Erase(sn);
  return save;
}

}  // namespace lonems::game::mini_room
