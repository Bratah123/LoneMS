#include "net/packets/wvs_context/monster_book_packet.h"

#include <algorithm>
#include <cstdint>
#include <span>

#include "game/item/item_slot.h"
#include "game/reward/reward.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

namespace {

// 0x16B3EE9: nonzero records the card, zero prints string 3242
constexpr uint8_t kCardRecorded = 1;
constexpr uint8_t kCardAlreadyRecorded = 0;
// 0x16CE7C9: nonzero would clear the exclusive flag, which nothing set
constexpr uint8_t kActivationNoExclRequest = 0;
// 0x16CE7D9: nonzero calls ActivateMonsterBookSetIfDeactivated
constexpr uint8_t kActivateSet = 1;

bool IsListedReward(const game::reward::RewardEntry& entry) {
  return entry.quest_id == 0;
}

}  // namespace

OutPacket MonsterBookSetCard(const int32_t item_id, const uint8_t count) {
  OutPacket packet(opcode::Server::kMonsterBookSetCard);
  packet.Encode1(kCardRecorded);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode4(count);
  return packet;
}

OutPacket MonsterBookSetCardRefused() {
  OutPacket packet(opcode::Server::kMonsterBookSetCard);
  packet.Encode1(kCardAlreadyRecorded);
  return packet;
}

OutPacket MonsterBookSelectSetResult(const int32_t set_id) {
  OutPacket packet(opcode::Server::kMonsterBookSelectSetResult);
  packet.Encode4(static_cast<uint32_t>(set_id));
  return packet;
}

OutPacket MonsterBookCodexEquipUpdate(const int16_t position,
                                      const game::item::ItemSlot& item) {
  OutPacket packet(opcode::Server::kMonsterBookCodexEquipUpdate);
  packet.Encode4(static_cast<uint32_t>(int32_t{position}));
  game::item::Encode(packet, item);
  return packet;
}

OutPacket MonsterBookMedalInventoryFull() {
  return OutPacket(opcode::Server::kMonsterBookMedalInventoryFull);
}

// Quest-gated entries stay hidden the way they do on a kill
OutPacket MonsterBookMobInfoResult(
    const int32_t item_id,
    const std::span<const game::reward::RewardEntry> rewards) {
  OutPacket packet(opcode::Server::kMonsterBookMobInfoResult);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode2(
      static_cast<uint16_t>(std::ranges::count_if(rewards, IsListedReward)));
  for (const game::reward::RewardEntry& entry : rewards) {
    if (IsListedReward(entry)) {
      packet.Encode4(static_cast<uint32_t>(entry.item_id));
    }
  }
  return packet;
}

OutPacket MonsterBookSetActivationResult(const int32_t set_id) {
  OutPacket packet(opcode::Server::kMonsterBookSetActivationResult);
  packet.Encode1(kActivationNoExclRequest);
  packet.Encode4(static_cast<uint32_t>(set_id));
  packet.Encode1(kActivateSet);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
