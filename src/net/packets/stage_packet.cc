#include "net/packets/stage_packet.h"

#include <cstdint>
#include <string>

#include "game/character/character_data.h"
#include "game/field/field_state.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "user/user.h"
#include "util/time.h"

namespace lonems::net::packets::stage {

namespace {

// CStage::OnSetField 0xCF6240 stores this u8 in a local it never reads.
constexpr uint8_t kUnknownSetField5 = 1;
// CStage::OnSetField 0xCF6240 reads this u32 and drops it.
constexpr uint32_t kUnknownSetField6 = 0;
// sub_16AFA90 0x16AFA90 count 0 skips the three sub_8BBE20 entries.
constexpr uint32_t kNoLogoutGift = 0;
// CUser::StarPlanetRank::Decode 0xCF1B70 u8 0 means no rank follows.
constexpr uint8_t kNoStarPlanetRank = 0;
// CStage::OnSetField 0xCF6240 calls CField::DrawStackEventGauge for this map.
constexpr int32_t kStackEventGaugeField = 910196000;
// is_banban_base_field: the two Banban base map groups and the boss map.
constexpr int32_t kBanbanFieldGroupA = 10520011;
constexpr int32_t kBanbanFieldGroupB = 10520051;
constexpr int32_t kBanbanBossField = 105200519;
constexpr int32_t kBanbanGroupDivisor = 10;

bool IsBanbanBaseField(const int32_t field_id) {
  const int32_t group = field_id / kBanbanGroupDivisor;
  return group == kBanbanFieldGroupA || group == kBanbanFieldGroupB ||
         field_id == kBanbanBossField;
}

void EncodeClientOptions(OutPacket& packet, const user::User& user) {
  const auto& options = user.client_options();
  packet.Encode2(static_cast<uint16_t>(options.size()));
  for (const auto& [key, value] : options) {
    packet.Encode4(key);
    packet.Encode4(value);
  }
}

void EncodeNotifier(OutPacket& packet, const FieldNotifier& notifier) {
  packet.Encode2(static_cast<uint16_t>(notifier.lines.size()));
  if (notifier.lines.empty()) {
    return;
  }
  packet.EncodeStr(notifier.title);
  for (const std::string& line : notifier.lines) {
    packet.EncodeStr(line);
  }
}

void EncodeCharacterData(OutPacket& packet, const user::User& user) {
  for (const uint32_t seed : user.damage_seeds()) {
    packet.Encode4(seed);
  }
  user.character_data().Encode(packet, game::character::dbchar::kAll);
  packet.Encode4(kNoLogoutGift);
}

void EncodeTransfer(OutPacket& packet, const user::User& user,
                    const game::field::TransferTarget& target) {
  packet.Encode1(target.revive ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(target.field_id));
  packet.Encode1(target.portal);
  packet.Encode4(
      static_cast<uint32_t>(user.character_data().character_stat().hp));
  packet.Encode1(target.spawn_position ? 1 : 0);
  if (target.spawn_position) {
    packet.Encode4(static_cast<uint32_t>(target.spawn_position->x));
    packet.Encode4(static_cast<uint32_t>(target.spawn_position->y));
  }
}

void EncodeUnknownUserState(OutPacket& packet, const user::User& user) {
  const auto& state = user.unknown_31472();
  packet.Encode1(state ? 1 : 0);
  if (state) {
    packet.Encode4(static_cast<uint32_t>(state->unknown_31472));
    packet.Encode1(state->unknown_31476);
    packet.Encode8(state->unknown_31480);
  }
}

}  // namespace

OutPacket SetField(const user::User& user, const uint8_t channel_id,
                   const FieldNotifier& notifier,
                   const game::field::FieldStageState& field,
                   const game::field::TransferTarget& target) {
  OutPacket packet(opcode::Server::kSetField);
  EncodeClientOptions(packet, user);
  packet.Encode4(channel_id);
  packet.Encode1(user.dev() ? 1 : 0);
  packet.Encode4(user.old_driver_id());
  packet.Encode1(kUnknownSetField5);
  packet.Encode4(kUnknownSetField6);
  const bool character_data = !user.character_data_sent();
  packet.Encode1(character_data ? 1 : 0);
  EncodeNotifier(packet, notifier);
  if (character_data) {
    EncodeCharacterData(packet, user);
  } else {
    EncodeTransfer(packet, user, target);
  }
  packet.Encode1(target.white_fade_in_out ? 1 : 0);
  packet.Encode1(target.overlap_screen ? 1 : 0);
  packet.Encode8(
      static_cast<uint64_t>(util::UnixMillisToFileTime(util::NowUnixMillis())));
  packet.Encode4(static_cast<uint32_t>(field.mob_stat_adjust_rate));
  packet.Encode1(field.custom ? 1 : 0);
  if (field.custom) {
    field.custom->Encode(packet);
  }
  packet.Encode1(field.pvp ? 1 : 0);
  packet.Encode1(user.can_notify_announced_quest() ? 1 : 0);
  if (IsBanbanBaseField(target.field_id)) {
    packet.Encode1(static_cast<uint8_t>(field.banban_messages.size()));
    for (const std::string& message : field.banban_messages) {
      packet.EncodeStr(message);
    }
  }
  if (target.field_id == kStackEventGaugeField) {
    packet.Encode4(static_cast<uint32_t>(field.stack_event_gauge));
  }
  packet.Encode1(kNoStarPlanetRank);
  EncodeUnknownUserState(packet, user);
  packet.Encode4(static_cast<uint32_t>(user.text_equip_info().size()));
  for (const auto& [key, text] : user.text_equip_info()) {
    packet.Encode4(static_cast<uint32_t>(key));
    packet.EncodeStr(text);
  }
  return packet;
}

}  // namespace lonems::net::packets::stage
