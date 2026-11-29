#include "net/packets/wvs_context/wvs_context_packet.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <limits>
#include <string_view>
#include <utility>

#include "game/character/character_records.h"
#include "game/character/character_stat.h"
#include "game/constants/field/map_transfer_constants.h"
#include "game/mob/elite_mob/elite_stage.h"
#include "game/skill/instance_table.h"
#include "game/stat/basic_stat.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::wvs_context {

namespace {

// CWvsContext+30676 / +30684 start zeroed. 0 to 0 never contains now
constexpr int64_t kUnsetMapleTvShowTime = 0;

}  // namespace

// CWvsContext::OnEventNameTag 0x168BDA0
OutPacket EventNameTag(const game::character::CharacterRecords& records) {
  OutPacket packet(opcode::Server::kEventNameTag);
  for (uint8_t category = 0;
       category < game::character::kEventNameTagCategoryCount; ++category) {
    game::character::GetEventNameTag(records, category).Encode(packet);
  }
  return packet;
}

// CWvsContext::OnPacket 0x16C6B90 case 240 calls SetExclRequestSent(0)
OutPacket SetExclRequestSent() {
  return OutPacket(opcode::Server::kSetExclRequestSent);
}

// CWvsContext::OnSessionValue 0x16A6E80
OutPacket SessionValue(const std::string_view key,
                       const std::string_view value) {
  OutPacket packet(opcode::Server::kSessionValue);
  packet.EncodeStr(key);
  packet.EncodeStr(value);
  return packet;
}

OutPacket GetRewardResult(const GetRewardResultCode result,
                          const int32_t item_id) {
  OutPacket packet(opcode::Server::kGetRewardResult);
  packet.Encode1(std::to_underlying(result));
  if (result == GetRewardResultCode::kSuccess) {
    packet.Encode4(static_cast<uint32_t>(item_id));
  }
  return packet;
}

// CWvsContext::OnFieldSetVariable 0x1687650
OutPacket FieldSetVariable(const std::string_view key,
                           const std::string_view value) {
  OutPacket packet(opcode::Server::kFieldSetVariable);
  packet.EncodeStr(key);
  packet.EncodeStr(value);
  return packet;
}

OutPacket DressUpInfoModified(const game::character::DressUpInfo& info) {
  OutPacket packet(opcode::Server::kDressUpInfoModified);
  info.Encode(packet);
  return packet;
}

// ForcedStat::Decode 0xD09310 reads the mask and the set fields
OutPacket ForcedStatSet(const game::stat::ForcedStat& stat) {
  OutPacket packet(opcode::Server::kForcedStatSet);
  stat.Encode(packet);
  return packet;
}

OutPacket ForcedStatReset() {
  return OutPacket(opcode::Server::kForcedStatReset);
}

OutPacket ScriptProgressMessage(const std::string_view text) {
  OutPacket packet(opcode::Server::kScriptProgressMessage);
  packet.EncodeStr(text);
  return packet;
}

OutPacket StaticScreenMessage(const std::string_view text,
                              const bool replace_lines,
                              const bool fade_out_6s) {
  OutPacket packet(opcode::Server::kStaticScreenMessage);
  packet.Encode1(replace_lines ? 1 : 0);
  packet.EncodeStr(text);
  packet.Encode1(fade_out_6s ? 1 : 0);
  return packet;
}

OutPacket ReplacingScreenMessage(const std::string_view text) {
  constexpr bool kReplaceLines = true;
  constexpr bool kFadeOut = true;
  return StaticScreenMessage(text, kReplaceLines, kFadeOut);
}

OutPacket SetMazeArea(const std::string_view area, const int32_t x,
                      const int32_t y) {
  constexpr uint32_t kOnSetMazeArea16E5440BlackHeavenMazeType = 0;
  OutPacket packet(opcode::Server::kSetMazeArea);
  packet.Encode4(kOnSetMazeArea16E5440BlackHeavenMazeType);
  packet.EncodeStr(area);
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
  return packet;
}

// CWvsContext::OnSetMaplePoint 0x16A99B0 u32 -> CWvsContext+23908
OutPacket SetMaplePoint(const int32_t maple_point) {
  OutPacket packet(opcode::Server::kSetMaplePoint);
  packet.Encode4(static_cast<uint32_t>(maple_point));
  return packet;
}

OutPacket BridleMobCatchFail(const BridleMobCatchResult result,
                             const int32_t item_id) {
  OutPacket packet(opcode::Server::kBridleMobCatchFail);
  packet.Encode1(std::to_underlying(result));
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode4(kUnreadBridleFailValue);
  return packet;
}

OutPacket GivePopularityFailed(const GivePopularityFailType type) {
  OutPacket packet(opcode::Server::kGivePopularityResult);
  packet.Encode1(std::to_underlying(type));
  return packet;
}

OutPacket GivePopularityDone(const std::string_view target_name,
                             const bool raise, const int32_t target_pop) {
  // OnGivePopularityResult 0x16F4A50: str target, u8 raised, u32 its fame
  constexpr uint8_t kGivePopularityDone = 0;
  OutPacket packet(opcode::Server::kGivePopularityResult);
  packet.Encode1(kGivePopularityDone);
  packet.EncodeStr(target_name);
  packet.Encode1(raise ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(target_pop));
  return packet;
}

OutPacket GivePopularityNotice(const std::string_view giver_name,
                               const bool raise) {
  // OnGivePopularityResult 0x16F4A50: str giver, u8 raised
  constexpr uint8_t kGivePopularityNotice = 5;
  OutPacket packet(opcode::Server::kGivePopularityResult);
  packet.Encode1(kGivePopularityNotice);
  packet.EncodeStr(giver_name);
  packet.Encode1(raise ? 1 : 0);
  return packet;
}

OutPacket MapTransferResult(const MapTransferResultType type) {
  // OnMapTransferResult 0x16DFAE2 reads the list byte and shows no use for it
  constexpr uint8_t kNoMapTransferList = 0;
  OutPacket packet(opcode::Server::kMapTransferResult);
  packet.Encode1(std::to_underlying(type));
  packet.Encode1(kNoMapTransferList);
  return packet;
}

OutPacket MapTransferListResult(
    const MapTransferResultType type, const uint8_t client_type,
    const uint8_t list, const game::character::CharacterRecords& records) {
  OutPacket packet(opcode::Server::kMapTransferResult);
  packet.Encode1(std::to_underlying(type));
  packet.Encode1(client_type);
  for (uint8_t slot = 0; slot < game::constants::kMapTransferSizes[list];
       ++slot) {
    const auto found = std::ranges::find_if(
        records.map_transfers,
        [&](const auto& map) { return map.list == list && map.slot == slot; });
    packet.Encode4(found != records.map_transfers.end()
                       ? found->field_id
                       : game::constants::kEmptyMapTransfer);
  }
  return packet;
}

// The two tail blocks are KMST SetSecondaryStatChangedPoint and recovery
OutPacket StatChanged(const game::character::CharacterData& character,
                      const uint64_t flags, const StatChangedExtra& extra) {
  OutPacket packet(opcode::Server::kStatChanged);
  packet.Encode1(extra.excl_request_sent ? 1 : 0);
  const game::character::CharacterStat& stat = character.character_stat();
  stat.EncodeChangeStat(packet, flags, character.MakeCharacterCard());
  stat.EncodeChangeMixHairStat(packet);
  packet.Encode1(extra.secondary_stat_changed_point ? 1 : 0);
  if (extra.secondary_stat_changed_point) {
    packet.Encode1(*extra.secondary_stat_changed_point);
  }
  packet.Encode1(extra.battle_recovery_info ? 1 : 0);
  if (extra.battle_recovery_info) {
    packet.Encode4(
        static_cast<uint32_t>(extra.battle_recovery_info->hp_recovery));
    packet.Encode4(
        static_cast<uint32_t>(extra.battle_recovery_info->mp_recovery));
  }
  return packet;
}

// CWvsContext::OnResultInstanceTable 0x1720430
OutPacket ResultInstanceTable(const std::string_view table, const int32_t row,
                              const int32_t column,
                              const game::skill::InstanceTableResult& result) {
  OutPacket packet(opcode::Server::kResultInstanceTable);
  packet.EncodeStr(table);
  packet.Encode4(static_cast<uint32_t>(row));
  packet.Encode4(static_cast<uint32_t>(column));
  packet.Encode1(result.right_result ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(result.value));
  return packet;
}

// CWvsContext::OnUpdateMapleTVShowTime 0x1663A80 reads two raw FILETIMEs
OutPacket UpdateMapleTvShowTime(const int64_t start_millis,
                                const int64_t end_millis) {
  OutPacket packet(opcode::Server::kUpdateMapleTvShowTime);
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(start_millis, kUnsetMapleTvShowTime)));
  packet.Encode8(static_cast<uint64_t>(
      util::ToFileTime(end_millis, kUnsetMapleTvShowTime)));
  return packet;
}

// CWvsContext::OnUpdateGMBoard 0x16BCC60: index -> +27248, url -> +27944
OutPacket UpdateGmBoard(const int32_t index, const std::string_view url) {
  OutPacket packet(opcode::Server::kUpdateGMBoard);
  packet.Encode4(static_cast<uint32_t>(index));
  packet.EncodeStr(url);
  return packet;
}

OutPacket EliteMobWmi(const game::mob::EliteMobNoticeMode mode,
                      const int32_t field_id, const int32_t template_id,
                      const std::chrono::milliseconds duration) {
  OutPacket packet(opcode::Server::kEliteMobWMI);
  packet.Encode1(std::to_underlying(mode));
  packet.Encode4(static_cast<uint32_t>(field_id));
  if (mode != game::mob::EliteMobNoticeMode::kRemove) {
    packet.Encode4(static_cast<uint32_t>(template_id));
    packet.Encode4(static_cast<uint32_t>(std::clamp<int64_t>(
        duration.count(), 0, std::numeric_limits<int32_t>::max())));
  }
  return packet;
}

OutPacket WeatherEffectNotice(const std::string_view text, const int32_t type,
                              const std::chrono::milliseconds duration,
                              const bool forced) {
  OutPacket packet(opcode::Server::kWeatherEffectNotice);
  packet.EncodeStr(text);
  packet.Encode4(static_cast<uint32_t>(type));
  packet.Encode4(static_cast<uint32_t>(std::clamp<int64_t>(
      duration.count(), 0, std::numeric_limits<int32_t>::max())));
  packet.Encode1(forced ? 1 : 0);
  return packet;
}

OutPacket ProgressMessageFont(const ProgressMessageFontStyle& style,
                              const std::string_view text) {
  OutPacket packet(opcode::Server::kProgressMessageFont);
  packet.Encode4(static_cast<uint32_t>(style.font_name_type));
  packet.Encode4(static_cast<uint32_t>(style.font_size));
  packet.Encode4(static_cast<uint32_t>(style.font_color_type));
  packet.Encode4(static_cast<uint32_t>(style.fade_out_delay));
  packet.EncodeStr(text);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
