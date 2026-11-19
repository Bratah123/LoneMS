#include "net/packets/stage/stage_packet.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

#include "game/cash_shop/cash_shop.h"
#include "game/character/character_data.h"
#include "game/field/field_state.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "user/user.h"
#include "util/time.h"

namespace lonems::net::packets::stage {

namespace {

// CStage::OnSetField discards Decode4 at 0xCF6395 before bCharacterData
constexpr uint32_t kUnknownSetField6 = 0;
// CWvsContext::DecodeLogoutGift 0x16AFA90: count 0 skips the three CashShopItem
constexpr uint32_t kNoLogoutGift = 0;
// CUser::StarPlanetRank::Decode 0xCF1B70 u8 0 means no rank follows
constexpr uint8_t kNoStarPlanetRank = 0;
// CStage::OnSetField 0xCF6240 calls CField::DrawStackEventGauge for this map
constexpr int32_t kStackEventGaugeField = 910196000;
// is_banban_base_field: the two Banban base map groups and the boss map
constexpr int32_t kBanbanFieldGroupA = 10520011;
constexpr int32_t kBanbanFieldGroupB = 10520051;
constexpr int32_t kBanbanBossField = 105200519;
constexpr int32_t kBanbanGroupDivisor = 10;

// CCashShop::LoadData 0x5D11D0 -> +80. 0 makes every request pop reason 34
constexpr uint8_t kCashShopAvailable = 1;
// LoadData: u32 count of SNs to drop from the Commodity.img list
constexpr uint32_t kNoRemovedCommodity = 0;
// LoadData: u32 count of random box contents (ids 5533xxxx)
constexpr uint32_t kNoRandomBox = 0;
// LoadData: 90 CS_BEST {u32 category, u32 gender, u32 SN}, raw bytes
constexpr size_t kBestBytes = size_t{90} * 12;
// CCashShop::DecodeStock 0x5BA830: u16 count of {u32 SN, u32 state}
constexpr uint16_t kNoStock = 0;
// CCashShop::DecodeLimitGoods 0x5CF510: u16 count of 112-byte limit goods
constexpr uint16_t kNoLimitGoods = 0;
// CCashShop::DecodeSNRangeSaleInfo 0x5BA880: u16 count of 68-byte entries
constexpr uint16_t kUnknownCashShop1332Count = 0;
// CCashShop::CCashShop 0x5D2F20 u8 -> CCashShop+1316
constexpr uint8_t kUnknownCashShop1316 = 0;
// CCashShop ctor u8 -> CCashShop+1320
constexpr uint8_t kUnknownCashShop1320 = 0;
// CCashShop ctor u8 -> CCashShop+1324
constexpr uint8_t kUnknownCashShop1324 = 0;
// CCashShop ctor u32 -> CCashShop+1328
constexpr uint32_t kUnknownCashShop1328 = 0;
// CCashShop ctor u8 -> CCashShop+21628
constexpr uint8_t kUnknownCashShop21628 = 0;
// CCashShop ctor reads two u8 and drops them
constexpr uint8_t kUnknownCashShopIgnored = 0;
// CCashShop ctor 8 bytes -> CWvsContext+31912
constexpr std::array<uint8_t, 8> kUnknownWvsContext31912{};
// CCashShop ctor u8 -> CCashShop+21664
constexpr uint8_t kUnknownCashShop21664 = 0;
// CCashShop ctor u8 0 skips the string at CCashShop+21700
constexpr uint8_t kNoCashShopString21700 = 0;
// CCashShop ctor u32 -> CCashShop+21696
constexpr uint32_t kUnknownCashShop21696 = 0;
// CCashShop ctor u8 0 skips StringPool 713 "Total spent since %s : %d NX"
constexpr uint8_t kNoTotalSpentDate = 0;

void EncodeCashShopBody(OutPacket& packet,
                        const game::cash_shop::CashShopInfo& catalog) {
  static constexpr std::array<uint8_t, kBestBytes> kNoBest{};
  packet.Encode1(kCashShopAvailable);
  packet.Encode4(kNoRemovedCommodity);
  packet.EncodeBuffer(catalog.modified_commodities());
  packet.Encode4(kNoRandomBox);
  packet.EncodeBuffer(kNoBest);
  packet.Encode2(kNoStock);
  packet.Encode2(kNoLimitGoods);
  packet.Encode2(kUnknownCashShop1332Count);
  packet.Encode1(kUnknownCashShop1316);
  packet.Encode1(kUnknownCashShop1320);
  packet.Encode1(kUnknownCashShop1324);
  packet.Encode4(kUnknownCashShop1328);
  packet.Encode1(kUnknownCashShop21628);
  packet.Encode1(kUnknownCashShopIgnored);
  packet.Encode1(kUnknownCashShopIgnored);
  packet.EncodeBuffer(kUnknownWvsContext31912);
  packet.Encode1(kUnknownCashShop21664);
  packet.Encode1(kNoCashShopString21700);
  packet.Encode4(kUnknownCashShop21696);
  packet.Encode1(kNoTotalSpentDate);
}

bool IsBanbanBaseField(const int32_t field_id) {
  const int32_t group = field_id / kBanbanGroupDivisor;
  return group == kBanbanFieldGroupA || group == kBanbanFieldGroupB ||
         field_id == kBanbanBossField;
}

void EncodeClientOptions(OutPacket& packet, const lonems::user::User& user) {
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

void EncodeCharacterData(OutPacket& packet, const lonems::user::User& user) {
  for (const uint32_t seed : user.damage_seeds()) {
    packet.Encode4(seed);
  }
  user.character_data().Encode(packet, game::character::dbchar::kAll);
  packet.Encode4(kNoLogoutGift);
}

void EncodeTransfer(OutPacket& packet, const lonems::user::User& user,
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

void EncodeUnknownUserState(OutPacket& packet, const lonems::user::User& user) {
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
  packet.Encode4(target.old_driver_id);
  packet.Encode1(user.field_key());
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

OutPacket SetCashShop(const game::character::CharacterData& character,
                      const game::cash_shop::CashShopInfo& catalog) {
  OutPacket packet(opcode::Server::kSetCashShop);
  character.Encode(packet, game::character::dbchar::kAll);
  EncodeCashShopBody(packet, catalog);
  return packet;
}

size_t SetCashShopSizeWithoutCharacterData(
    const game::cash_shop::CashShopInfo& catalog) {
  OutPacket packet(opcode::Server::kSetCashShop);
  EncodeCashShopBody(packet, catalog);
  return packet.size();
}

}  // namespace lonems::net::packets::stage
