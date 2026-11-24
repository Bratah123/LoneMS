#include "net/packets/wvs_context/message_packet.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/character_stat.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::message {

namespace {

// OnIncEXPMessage 0x1705170 mask bits, each a u32 read after the quest bytes
constexpr uint64_t kIncExpPartyBonus = 0x10;
constexpr uint64_t kIncExpPotionBonus = 0x400;
constexpr uint64_t kIncExpPassiveBonus = 0x800;
constexpr uint64_t kIncExpBuffBonus = 0x1000;
constexpr uint64_t kIncExpItemBonus = 0x4000;
constexpr uint64_t kIncExpItemOptionBonus = 0x10000;
// CWvsContext::OnIncMoneyMessage 0x16F4260 -1 prints the plain gain or loss
constexpr int32_t kIncMoneyPlain = -1;
// CWvsContext::OnIncMoneyMessage 0x16F4260 24 reads the extractor user's name
constexpr int32_t kIncMoneyDecomposerFee = 24;
// OnDropPickUpMessage 0x16F23A0 meso u8: nonzero logs StringPool 6201
constexpr bool kNoMoneyPortionLost = false;
// OnDropPickUpMessage 0x16F23A0 meso u16: above 0 shows StringPool 339
constexpr uint16_t kNoInternetCafeMoneyBonus = 0;
// OnDropPickUpMessage 0x16F23A0 meso u16: above 0 shows StringPool 340
constexpr uint16_t kNoSpottingSmallChange = 0;
constexpr size_t kMaxGeneralItemExpireIds = std::numeric_limits<uint8_t>::max();

OutPacket Message(const MessageType type) {
  OutPacket packet(opcode::Server::kMessage);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

}  // namespace

OutPacket IncExp(const IncExpMessage& message) {
  OutPacket packet = Message(MessageType::kIncExp);
  packet.Encode1(message.is_last_hit ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(message.inc_exp));
  packet.Encode1(message.on_quest ? 1 : 0);
  // Mask order, every value after the quest bytes
  const std::array bonuses = {
      std::pair{kIncExpPartyBonus, message.party_bonus_exp},
      std::pair{kIncExpPotionBonus, message.potion_bonus_exp},
      std::pair{kIncExpPassiveBonus, message.passive_bonus_exp},
      std::pair{kIncExpBuffBonus, message.buff_bonus_exp},
      std::pair{kIncExpItemBonus, message.item_bonus_exp},
      std::pair{kIncExpItemOptionBonus, message.item_option_bonus_exp}};
  uint64_t mask = 0;
  for (const auto& [bit, value] : bonuses) {
    mask |= value > 0 ? bit : 0;
  }
  packet.Encode8(mask);
  if (message.on_quest) {
    packet.Encode1(message.quest_bonus_rate);
    if (message.quest_bonus_rate != 0) {
      packet.Encode1(message.quest_bonus_remain_count);
    }
  }
  for (const auto& [bit, value] : bonuses) {
    if ((mask & bit) != 0) {
      packet.Encode4(static_cast<uint32_t>(value));
    }
  }
  return packet;
}

OutPacket IncSp(const int16_t job, const uint8_t sp) {
  OutPacket packet = Message(MessageType::kIncSp);
  packet.Encode2(static_cast<uint16_t>(job));
  packet.Encode1(sp);
  return packet;
}

OutPacket IncPop(const int32_t pop) {
  OutPacket packet = Message(MessageType::kIncPop);
  packet.Encode4(static_cast<uint32_t>(pop));
  return packet;
}

OutPacket IncMoney(const int32_t money) {
  OutPacket packet = Message(MessageType::kIncMoney);
  packet.Encode4(static_cast<uint32_t>(money));
  packet.Encode4(static_cast<uint32_t>(kIncMoneyPlain));
  return packet;
}

OutPacket IncMoneyByDecomposerFee(const int32_t money,
                                  const std::string_view user_name) {
  OutPacket packet = Message(MessageType::kIncMoney);
  packet.Encode4(static_cast<uint32_t>(money));
  packet.Encode4(static_cast<uint32_t>(kIncMoneyDecomposerFee));
  packet.EncodeStr(user_name);
  return packet;
}

OutPacket IncFatigueByRest() { return Message(MessageType::kIncFatigueByRest); }

OutPacket IncNonCombatStatExp(const game::character::NonCombatStatExp& exp) {
  OutPacket packet = Message(MessageType::kIncNonCombatStatExp);
  uint64_t mask = 0;
  for (size_t i = 0; i < exp.size(); ++i) {
    if (exp[i] != 0) {
      mask |= game::character::kNonCombatStatFlags[i];
    }
  }
  packet.Encode8(mask);
  for (const int32_t value : exp) {
    if (value != 0) {
      packet.Encode4(static_cast<uint32_t>(value));
    }
  }
  return packet;
}

OutPacket GiveBuff(const int32_t item_id) {
  OutPacket packet = Message(MessageType::kGiveBuff);
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

OutPacket AndroidMachineHeartAlert() {
  return Message(MessageType::kAndroidMachineHeartAlert);
}

OutPacket GeneralItemExpire(const std::span<const int32_t> item_ids) {
  const size_t count =
      std::min<size_t>(item_ids.size(), kMaxGeneralItemExpireIds);
  OutPacket packet = Message(MessageType::kGeneralItemExpire);
  packet.Encode1(static_cast<uint8_t>(count));
  for (const int32_t item_id : item_ids.first(count)) {
    packet.Encode4(static_cast<uint32_t>(item_id));
  }
  return packet;
}

OutPacket EvolvingSystemWithName(const EvolvingSystemWithNameCode code,
                                 const std::string_view name) {
  return evolving::EntryMessage(static_cast<evolving::MessageCode>(code), false,
                                name);
}

OutPacket DropPickUpBundle(const int32_t item_id, const int32_t count) {
  OutPacket packet = Message(MessageType::kDropPickUp);
  packet.Encode1(std::to_underlying(DropPickUpMessageType::kBundle));
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode4(static_cast<uint32_t>(count));
  return packet;
}

OutPacket DropPickUpItem(const int32_t item_id) {
  OutPacket packet = Message(MessageType::kDropPickUp);
  packet.Encode1(std::to_underlying(DropPickUpMessageType::kItem));
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

OutPacket DropPickUpMoney(const int32_t money) {
  OutPacket packet = Message(MessageType::kDropPickUp);
  packet.Encode1(std::to_underlying(DropPickUpMessageType::kMoney));
  packet.Encode1(kNoMoneyPortionLost ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(money));
  packet.Encode2(kNoInternetCafeMoneyBonus);
  packet.Encode2(kNoSpottingSmallChange);
  return packet;
}

OutPacket DropPickUpRefused(const DropPickUpMessageType type) {
  OutPacket packet = Message(MessageType::kDropPickUp);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

}  // namespace lonems::net::packets::message
