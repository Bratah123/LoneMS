#include "game/field/pool/mini_room_pool.h"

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
#include "game/constants/social/mini_room_constants.h"
#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/pool/employee_pool.h"
#include "game/inventory/inventory.h"
#include "game/item/item_upgrade.h"
#include "game/mini_room/mini_room.h"
#include "net/packets/mini_room/mini_room_packet.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "util/ascii.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/field_info.h"

namespace lonems::game::mini_room {

namespace {

namespace packets = net::packets::mini_room;
using constants::MiniRoomEnterResult;
using constants::MiniRoomLeaveReason;

constexpr int32_t kFieldIdPrefixDivisor = 1'000'000;

}  // namespace

MiniRoom* MiniRoomPool::RoomOf(user::User& user, uint8_t* slot) {
  if (user.mini_room().mini_room_sn() == 0) {
    return nullptr;
  }
  MiniRoom* room = rooms_.Find(user.mini_room().mini_room_sn());
  const std::optional<uint8_t> found =
      room != nullptr ? room->SlotOf(user.character_id()) : std::nullopt;
  if (!found) {
    user.mini_room().set_mini_room_sn(0);
    return nullptr;
  }
  if (slot != nullptr) {
    *slot = *found;
  }
  return room;
}

user::User* MiniRoomPool::FindMember(const uint32_t character_id) const {
  if (user::User* user = field_.user_pool().Find(character_id)) {
    return user;
  }
  user::User* remote = field_.manager().FindChannelUser(character_id);
  return remote != nullptr && remote->mini_room().remote_field() == field_.key()
             ? remote
             : nullptr;
}

MiniRoomPool* MiniRoomPool::Of(user::User& user) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return nullptr;
  }
  const std::optional<field::FieldKey>& remote =
      user.mini_room().remote_field();
  if (!remote) {
    return &field->mini_room_pool();
  }
  if (field::Field* shop_field = field->manager().Find(*remote)) {
    return &shop_field->mini_room_pool();
  }
  user.mini_room().set_mini_room_sn(0);
  return &field->mini_room_pool();
}

user::User* MiniRoomPool::UserAt(const MiniRoom& room,
                                 const uint8_t slot) const {
  const uint32_t id = room.user(slot);
  return id != 0 ? FindMember(id) : nullptr;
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
  return user.field() == &field_ && CanUseRoomIn(user, field_);
}

bool MiniRoomPool::CanUseRoomIn(const user::User& user,
                                const field::Field& field) {
  constexpr user::UserActivities kRoomBlockers{
      user::UserActivity::kMiniRoom, user::UserActivity::kShop,
      user::UserActivity::kTrunk, user::UserActivity::kMiniRoomSave,
      user::UserActivity::kGachapon};
  const int32_t field_id = field.field_id();
  return user.state() == user::UserState::kInField &&
         user.character_data().character_stat().hp > 0 &&
         !user.Busy(kRoomBlockers) &&
         field_id / kFieldIdPrefixDivisor != constants::kNoTradeFieldPrefix &&
         field.field_template().field_type() !=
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
  if (slot == kOwnerSlot && room.entrusted_shop() != nullptr) {
    UnpublishShop(room);
  }
  if (user.field() == &field_) {
    user.mini_room().set_mini_room_sn(room.sn());
  } else {
    user.mini_room().set_remote_mini_room(room.sn(), field_.key());
  }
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
  user->mini_room().ReleaseHeldItems(offers, false);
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
    user->mini_room().set_mini_room_sn(0);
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
  UnpublishShop(*room);
  for (uint8_t slot = 0; slot < room->max_users(); ++slot) {
    user::User* user = UserAt(*room, slot);
    if (user == nullptr) {
      continue;
    }
    user->socket().SendPacket(packets::Leave(slot, reason));
    ReleaseHolds(*room, slot);
    user->mini_room().set_mini_room_sn(0);
    room->SetUser(slot, 0);
  }
  std::erase_if(entrusted_expiry_,
                [sn](const auto& entry) { return entry.first == sn; });
  rooms_.Erase(sn);
}

void MiniRoomPool::OnCreateRefused(user::User& user, const MiniRoomType) {
  if (user.mini_room().mini_room_sn() != 0) {
    return;
  }
  RefuseEnter(user, MiniRoomEnterResult::kPermissionDenied,
              "invalid or unsupported room create");
}

void MiniRoomPool::OnEnter(user::User& user, const field::ObjectId sn,
                           const std::string_view password,
                           const MiniRoomClock::time_point now) {
  if (user.mini_room().mini_room_sn() != 0) {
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
      StartManage(*room, user, now);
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

void MiniRoomPool::OnChat(user::User& user, const std::string_view text,
                          const MiniRoomClock::time_point now) {
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  if (room == nullptr || text.empty() ||
      text.size() > constants::kMaxMiniRoomChatLength ||
      !user.mini_room().TryMiniRoomRequest(now)) {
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
    PublishShop(*room);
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

void MiniRoomPool::Update(const MiniRoomClock::time_point now) {
  UpdateMiniGames(now);
  UpdateEntrustedShops(now);
}

void MiniRoomPool::OnLeave(user::User& user) { OnUserLeave(user); }

void MiniRoomPool::OnUserLeave(user::User& user) {
  if (const std::optional<field::FieldKey>& remote =
          user.mini_room().remote_field();
      remote && *remote != field_.key()) {
    if (field::Field* shop_field = field_.manager().Find(*remote)) {
      shop_field->mini_room_pool().EndRemoteManage(user);
    }
    user.mini_room().set_mini_room_sn(0);
    return;
  }
  uint8_t slot = 0;
  MiniRoom* room = RoomOf(user, &slot);
  if (room == nullptr) {
    user.mini_room().set_mini_room_sn(0);
    return;
  }
  if (room->trading_room() != nullptr) {
    CancelTrade(*room, MiniRoomLeaveReason::kClosed, &user);
    return;
  }
  if (room->IsBoardGame()) {
    LeaveBoardGame(*room, slot, user);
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
    user.mini_room().set_mini_room_sn(0);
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

}  // namespace lonems::game::mini_room
