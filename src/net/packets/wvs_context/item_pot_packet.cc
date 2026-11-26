#include "net/packets/wvs_context/item_pot_packet.h"

#include <cstdint>

#include "game/character/character_records.h"
#include "game/constants/profession/item_pot_constants.h"
#include "game/profession/item_pot.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::wvs_context {

namespace {

namespace item_pot_change = game::constants::profession::item_pot_change;

// OnSetItemCoolTime 0x16754D0: 0 sets the cooltime, nonzero removes it
constexpr uint8_t kSetItemCoolTimeAdd = 0;

void EncodeItemPotTime(OutPacket& packet, const int64_t unix_millis) {
  packet.Encode8(static_cast<uint64_t>(util::ToFileTime(unix_millis)));
}

void EncodeItemPotRequestInfo(
    OutPacket& packet, const game::profession::ItemPotRequestInfo& info) {
  packet.Encode4(static_cast<uint32_t>(info.max_friendly));
  packet.Encode4(static_cast<uint32_t>(info.sleep_term));
  packet.Encode4(static_cast<uint32_t>(info.max_satiety_at_cur_level));
  packet.Encode4(
      static_cast<uint32_t>(info.max_friendly_per_term_at_cur_level));
  packet.Encode4(static_cast<uint32_t>(info.friendly_term_at_cur_level));
  packet.Encode1(info.consumed_pot_id != 0 ? 1 : 0);
  if (info.consumed_pot_id != 0) {
    packet.Encode4(static_cast<uint32_t>(info.consumed_pot_id));
  }
}

void EncodeItemPotDelta(OutPacket& packet, const uint32_t flags,
                        const game::character::ItemPotSlot& slot,
                        const game::profession::ItemPotRequestInfo& info) {
  const auto has = [flags](const uint32_t flag) { return (flags & flag) != 0; };
  if (has(item_pot_change::kLevel)) {
    packet.Encode1(slot.level);
    packet.Encode4(static_cast<uint32_t>(info.max_satiety_at_cur_level));
    packet.Encode4(
        static_cast<uint32_t>(info.max_friendly_per_term_at_cur_level));
    packet.Encode4(static_cast<uint32_t>(info.friendly_term_at_cur_level));
  }
  if (has(item_pot_change::kLastState)) {
    packet.Encode1(slot.last_state);
  }
  if (has(item_pot_change::kSatiety)) {
    packet.Encode4(static_cast<uint32_t>(slot.satiety));
  }
  if (has(item_pot_change::kFriendly)) {
    packet.Encode4(static_cast<uint32_t>(slot.friendly));
  }
  if (has(item_pot_change::kRemainAbleFriendly)) {
    packet.Encode4(static_cast<uint32_t>(slot.remain_able_friendly));
  }
  if (has(item_pot_change::kRemainFriendlyTime)) {
    packet.Encode4(static_cast<uint32_t>(slot.remain_friendly_time));
  }
  if (has(item_pot_change::kMaximumIncLevel)) {
    packet.Encode1(slot.maximum_inc_level);
  }
  if (has(item_pot_change::kMaximumIncSatiety)) {
    packet.Encode4(static_cast<uint32_t>(slot.maximum_inc_satiety));
  }
  if (has(item_pot_change::kLastEatTime)) {
    EncodeItemPotTime(packet, slot.last_eat_at);
  }
  if (has(item_pot_change::kLastSleepStartTime)) {
    EncodeItemPotTime(packet, slot.last_sleep_start_at);
  }
  if (has(item_pot_change::kLastDecSatietyTime)) {
    EncodeItemPotTime(packet, slot.last_dec_satiety_at);
  }
  if (has(item_pot_change::kBuffSlot)) {
    EncodeItemPotTime(packet, slot.consumed_last_at);
    packet.Encode1(info.consumed_pot_id != 0 ? 1 : 0);
    if (info.consumed_pot_id != 0) {
      packet.Encode4(static_cast<uint32_t>(info.consumed_pot_id));
    }
  }
}

}  // namespace

OutPacket ItemPotChange(const bool excl_and_open_ui, const uint8_t slot_index,
                        const uint32_t flags,
                        const game::character::ItemPotSlot& slot,
                        const game::profession::ItemPotRequestInfo& info) {
  OutPacket packet(opcode::Server::kItemPotChange);
  packet.Encode1(excl_and_open_ui ? 1 : 0);
  packet.Encode4(slot_index);
  packet.Encode4(flags);
  if ((flags & item_pot_change::kRemove) != 0) {
    return packet;
  }
  if ((flags & item_pot_change::kAll) != 0) {
    slot.Encode(packet);
    EncodeItemPotRequestInfo(packet, info);
    return packet;
  }
  EncodeItemPotDelta(packet, flags, slot, info);
  return packet;
}

OutPacket SetItemCoolTime(const int32_t item_id) {
  OutPacket packet(opcode::Server::kSetItemCoolTime);
  packet.Encode1(kSetItemCoolTimeAdd);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode8(game::constants::profession::kNonCashItemCoolTimeSn);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
