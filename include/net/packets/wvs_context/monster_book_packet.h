#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_MONSTER_BOOK_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_MONSTER_BOOK_PACKET_H_

#include <cstdint>
#include <span>

#include "game/item/item_slot.h"
#include "game/reward/reward.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::OnMonsterBookSetCard 0x16B3EB0, a recorded card
[[nodiscard]] OutPacket MonsterBookSetCard(int32_t item_id, uint8_t count);

// CWvsContext::OnMonsterBookSetCard 0x16B3EB0, chat line 3242 and nothing else
[[nodiscard]] OutPacket MonsterBookSetCardRefused();

// CWvsContext::OnMonsterBookSelectSetResult 0x1663DC0
[[nodiscard]] OutPacket MonsterBookSelectSetResult(int32_t set_id);

// CWvsContext::OnMonsterBookCodexEquipUpdate 0x16ACA70, needs a filled position
[[nodiscard]] OutPacket MonsterBookCodexEquipUpdate(
    int16_t position, const game::item::ItemSlot& item);

// CWvsContext::OnMonsterBookMedalInventoryFull 0x16ACCA0, chat line 8906
[[nodiscard]] OutPacket MonsterBookMedalInventoryFull();

// CWvsContext::OnMonsterBookMobInfoResult 0x1690280, keyed by the card id
[[nodiscard]] OutPacket MonsterBookMobInfoResult(
    int32_t item_id, std::span<const game::reward::RewardEntry> rewards);

// WvsContext_OnMonsterBookSetActivationResult 0x16CE7A0
[[nodiscard]] OutPacket MonsterBookSetActivationResult(int32_t set_id);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_MONSTER_BOOK_PACKET_H_
