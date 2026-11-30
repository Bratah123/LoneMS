#include "net/packets/mini_room/mini_room_packet.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/social/mini_room_constants.h"
#include "game/item/item_slot.h"
#include "game/mini_room/mini_room.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "net/packets/mini_room/shop/shop_packet.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"

namespace lonems::net::packets::mini_room {

namespace {

using game::constants::MiniRoomAction;
using game::constants::MiniRoomType;

// CUser::OnMiniRoomBalloon 0x1434180 u8 type 0 destroys the balloon
constexpr uint8_t kNoBalloon = 0;
// OnEnterResultStatic 0xAA21F0 type 0 means a refusal follows
constexpr uint8_t kEnterRefused = 0;
// OnEnterResultBase 0xAA1C30 ends the slot list at a negative slot
constexpr uint8_t kSlotListEnd = 0xFF;
// OnCheckSSN2Static 0xAA08F0 ok != 0 resends the request it wrapped
constexpr uint8_t kSsn2Correct = 1;
// OnCheckSSN2Static 0xAA08F0 action 19 flag: 0 adds no remote fields
constexpr uint8_t kEnterNoRemoteControl = 0;
// OnCheckSSN2Static 0xAA08F0 action 19 flag 1 reads u16 and 8 bytes more
constexpr uint8_t kEnterRemoteControl = 1;
uint8_t BalloonUsers(const game::mini_room::MiniRoom& room) {
  if (room.type() == MiniRoomType::kEntrustedShop) {
    return static_cast<uint8_t>(room.user_count() -
                                (room.user(0) != 0 ? 1 : 0));
  }
  return room.user_count();
}

void EncodeAvatar(OutPacket& packet, const lonems::user::User& user,
                  const MiniRoomType type) {
  const game::character::CharacterData& character = user.character_data();
  character
      .MakeAvatarLook(type == MiniRoomType::kMemoryGame &&
                      user.remote_state().dress_changed)
      .Encode(packet);
  packet.EncodeStr(character.character_stat().character_name);
  packet.Encode2(static_cast<uint16_t>(character.character_stat().job));
}

}  // namespace

OutPacket Action(const MiniRoomAction action) {
  OutPacket packet(opcode::Server::kMiniPacketBase);
  packet.Encode1(std::to_underlying(action));
  return packet;
}

void EncodeMiniRoomBalloon(OutPacket& packet,
                           const game::mini_room::MiniRoom* room) {
  if (room == nullptr || !room->open() ||
      room->type() == MiniRoomType::kEntrustedShop) {
    packet.Encode1(kNoBalloon);
    return;
  }
  packet.Encode1(std::to_underlying(room->type()));
  packet.Encode4(room->sn());
  packet.EncodeStr(room->title());
  packet.Encode1(room->password().empty() ? 0 : 1);
  packet.Encode1(room->spec());
  packet.Encode1(BalloonUsers(*room));
  packet.Encode1(room->max_users());
  packet.Encode1(room->game_on() ? 1 : 0);
}

OutPacket UserMiniRoomBalloon(const uint32_t character_id,
                              const game::mini_room::MiniRoom* room) {
  OutPacket packet(opcode::Server::kUserMiniRoomBalloon);
  packet.Encode4(character_id);
  EncodeMiniRoomBalloon(packet, room);
  return packet;
}

OutPacket EnterResultRefused(
    const game::constants::MiniRoomEnterResult result) {
  OutPacket packet = Action(MiniRoomAction::kEnterResult);
  packet.Encode1(kEnterRefused);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket EnterResult(
    const game::mini_room::MiniRoom& room, const uint8_t my_slot,
    const std::span<const lonems::user::User* const> slot_users,
    const int64_t now) {
  OutPacket packet = Action(MiniRoomAction::kEnterResult);
  packet.Encode1(std::to_underlying(room.type()));
  packet.Encode1(room.max_users());
  packet.Encode1(my_slot);
  const game::mini_room::EntrustedShop* entrusted = room.entrusted_shop();
  for (size_t index = 0; index < slot_users.size(); ++index) {
    const auto slot = static_cast<uint8_t>(index);
    if (entrusted != nullptr && slot == 0) {
      packet.Encode1(slot);
      packet.Encode4(static_cast<uint32_t>(entrusted->template_id));
      packet.EncodeStr(entrusted->employer_name);
      continue;
    }
    if (slot_users[slot] == nullptr) {
      continue;
    }
    packet.Encode1(slot);
    EncodeAvatar(packet, *slot_users[slot], room.type());
  }
  packet.Encode1(kSlotListEnd);
  switch (room.type()) {
    case MiniRoomType::kOmok:
    case MiniRoomType::kMemoryGame:
      for (size_t index = 0; index < slot_users.size(); ++index) {
        if (const auto* player = slot_users[index]) {
          packet.Encode1(static_cast<uint8_t>(index));
          player->mini_room().MiniGameRecordOf(room.game_id()).Encode(packet);
        }
      }
      packet.Encode1(kSlotListEnd);
      packet.EncodeStr(room.title());
      packet.Encode1(room.spec());
      packet.Encode1(game::constants::kMiniGameTournamentOff);
      break;
    case MiniRoomType::kPersonalShop:
    case MiniRoomType::kEntrustedShop:
      EncodeShopEnterResult(packet, room, my_slot, now);
      break;
    default:
      break;
  }
  return packet;
}

OutPacket Enter(const uint8_t slot, const lonems::user::User& user,
                const game::mini_room::MiniRoom& room) {
  OutPacket packet = Action(MiniRoomAction::kEnter);
  packet.Encode1(slot);
  EncodeAvatar(packet, user, room.type());
  if (room.IsMiniGame()) {
    user.mini_room().MiniGameRecordOf(room.game_id()).Encode(packet);
  }
  return packet;
}

OutPacket Leave(const uint8_t slot) {
  OutPacket packet = Action(MiniRoomAction::kLeave);
  packet.Encode1(slot);
  return packet;
}

OutPacket Leave(const uint8_t slot,
                const game::constants::MiniRoomLeaveReason reason) {
  OutPacket packet = Leave(slot);
  packet.Encode1(std::to_underlying(reason));
  return packet;
}

OutPacket Avatar(const uint8_t slot, const lonems::user::User& user) {
  OutPacket packet = Action(MiniRoomAction::kAvatar);
  packet.Encode1(slot);
  user.character_data()
      .MakeAvatarLook(user.remote_state().dress_changed)
      .Encode(packet);
  return packet;
}

OutPacket UserChat(const uint8_t slot, const std::string_view name,
                   const std::string_view text) {
  OutPacket packet = Action(MiniRoomAction::kChat);
  packet.Encode1(std::to_underlying(MiniRoomAction::kUserChat));
  packet.Encode1(slot);
  std::string line;
  line.reserve(name.size() + text.size() + 3);
  line.append(name).append(" : ").append(text);
  packet.EncodeStr(line);
  return packet;
}

OutPacket GameMessage(const game::constants::MiniRoomGameMessage type,
                      const std::string_view argument) {
  OutPacket packet = Action(MiniRoomAction::kChat);
  packet.Encode1(std::to_underlying(MiniRoomAction::kGameMessage));
  packet.Encode1(std::to_underlying(type));
  packet.EncodeStr(argument);
  return packet;
}

OutPacket Invite(const game::constants::MiniRoomType type,
                 const std::string_view inviter, const uint32_t sn) {
  OutPacket packet = Action(MiniRoomAction::kInvite);
  packet.Encode1(std::to_underlying(type));
  packet.EncodeStr(inviter);
  packet.Encode4(sn);
  return packet;
}

OutPacket InviteResult(const game::constants::MiniRoomInviteResult result,
                       const std::string_view name) {
  using game::constants::MiniRoomInviteResult;
  OutPacket packet = Action(MiniRoomAction::kInviteResult);
  packet.Encode1(std::to_underlying(result));
  if (result == MiniRoomInviteResult::kSuccess) {
    return packet;
  }
  packet.Encode1(game::constants::kInviteResultNotice);
  switch (result) {
    case MiniRoomInviteResult::kCannotInvite:
    case MiniRoomInviteResult::kRejected:
    case MiniRoomInviteResult::kBlocked:
      packet.EncodeStr(name);
      break;
    default:
      break;
  }
  return packet;
}

OutPacket CheckSsn2Enter(const game::constants::MiniRoomType type,
                         const uint32_t sn) {
  OutPacket packet = Action(MiniRoomAction::kCheckSsn2);
  packet.Encode1(std::to_underlying(MiniRoomAction::kEnter));
  packet.Encode1(std::to_underlying(type));
  packet.Encode1(kSsn2Correct);
  packet.Encode4(sn);
  packet.Encode1(kEnterNoRemoteControl);
  return packet;
}

OutPacket CheckSsn2RemoteEnter(
    const uint32_t sn, const game::mini_room::RemoteShopControl& control) {
  OutPacket packet = Action(MiniRoomAction::kCheckSsn2);
  packet.Encode1(std::to_underlying(MiniRoomAction::kEnter));
  packet.Encode1(std::to_underlying(MiniRoomType::kEntrustedShop));
  packet.Encode1(kSsn2Correct);
  packet.Encode4(sn);
  packet.Encode1(kEnterRemoteControl);
  packet.Encode2(static_cast<uint16_t>(control.position));
  packet.Encode8(static_cast<uint64_t>(control.cash_item_sn));
  return packet;
}

OutPacket TradePutItem(const uint8_t side, const uint8_t index,
                       const game::item::ItemSlot& item) {
  OutPacket packet = Action(MiniRoomAction::kTrpPutItem);
  packet.Encode1(side);
  packet.Encode1(index);
  game::item::Encode(packet, item);
  return packet;
}

OutPacket TradePutMoney(const uint8_t side, const int64_t money) {
  OutPacket packet = Action(MiniRoomAction::kTrpPutMoney);
  packet.Encode1(side);
  packet.Encode8(static_cast<uint64_t>(money));
  return packet;
}

OutPacket Trade() { return Action(MiniRoomAction::kTrpTrade); }

OutPacket TradeRestraintItem() {
  return Action(MiniRoomAction::kTrpTradeRestraintItem);
}

OutPacket TradeMoneyLimit() {
  return Action(MiniRoomAction::kTrpTradeMoneyLimit);
}

}  // namespace lonems::net::packets::mini_room
