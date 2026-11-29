#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_WVS_CONTEXT_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_WVS_CONTEXT_PACKET_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/mob/elite_mob/elite_stage.h"
#include "game/skill/instance_table.h"
#include "game/stat/basic_stat.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

[[nodiscard]] OutPacket EventNameTag(
    const game::character::CharacterRecords& records);

[[nodiscard]] OutPacket SetExclRequestSent();
[[nodiscard]] OutPacket SessionValue(std::string_view key,
                                     std::string_view value);
[[nodiscard]] OutPacket FieldSetVariable(std::string_view key,
                                         std::string_view value);

// CWvsContext::OnGetRewardResult 0x16FBB90: 0 prints StringPool 11144
enum class GetRewardResultCode : uint8_t {
  kFail = 0,
  kSuccess = 1,
};
// The only answer to CP 434, which it unlocks. item_id only on success
[[nodiscard]] OutPacket GetRewardResult(GetRewardResultCode result,
                                        int32_t item_id);

// CWvsContext::OnDressUpInfoModified 0x16A99E0: GW_DressUpInfo, then dresses
[[nodiscard]] OutPacket DressUpInfoModified(
    const game::character::DressUpInfo& info);

[[nodiscard]] OutPacket SetMaplePoint(int32_t maple_point);

// CWvsContext::OnForcedStatSet 0x16CC730: ForcedStat::Decode, ValidateStat
[[nodiscard]] OutPacket ForcedStatSet(const game::stat::ForcedStat& stat);
// CWvsContext::OnForcedStatReset 0x16CC760 reads nothing
[[nodiscard]] OutPacket ForcedStatReset();

// CWvsContext::OnScriptProgressMessage 0x16879F0: one string, the quest notice
[[nodiscard]] OutPacket ScriptProgressMessage(std::string_view text);

// CWvsContext::OnStaticScreenMessage 0x1687B40: u8, str, u8. LP 185 removes it
[[nodiscard]] OutPacket StaticScreenMessage(std::string_view text,
                                            bool replace_lines,
                                            bool fade_out_6s);
// A counter line: one at a time, each update replacing the last, no LP 185
[[nodiscard]] OutPacket ReplacingScreenMessage(std::string_view text);

[[nodiscard]] OutPacket SetMazeArea(std::string_view area, int32_t x,
                                    int32_t y);

// CWvsContext::OnGivePopularityResult 0x16F4A50 refusal modes
enum class GivePopularityFailType : uint8_t {
  // StringPool 350, the name is wrong
  kNoUser = 1,
  // StringPool 351, under kMinGivePopularityLevel
  kLevel = 2,
  // StringPool 352, already gave today
  kToday = 3,
  // StringPool 353, already gave this character this month
  kThisMonth = 4,
  // StringPool 356, any mode past 5 is an unexpected error
  kError = 6,
};

[[nodiscard]] OutPacket GivePopularityFailed(GivePopularityFailType type);
// Mode 0, to the giver
[[nodiscard]] OutPacket GivePopularityDone(std::string_view target_name,
                                           bool raise, int32_t target_pop);
// Mode 5, to the target
[[nodiscard]] OutPacket GivePopularityNotice(std::string_view giver_name,
                                             bool raise);

// CWvsContext::OnBridleMobCatchFail 0x16A2B70 chat line, others show none
enum class BridleMobCatchResult : uint8_t {
  // StringPool 5162 "Unable to capture the monster", the mob is too strong
  kTooStrong = 0,
  // The item's BRIDLEITEM+52 text, else StringPool 5163
  kItemText = 1,
};

// 0x16A2B70 reads the last u32 and drops it
inline constexpr uint32_t kUnreadBridleFailValue = 0;

// LP 129 does not clear the exclusive request: LP 240 follows it
[[nodiscard]] OutPacket BridleMobCatchFail(BridleMobCatchResult result,
                                           int32_t item_id);

// CWvsContext::OnMapTransferResult 0x16DFAA0 modes
enum class MapTransferResultType : uint8_t {
  kDeleted = 2,
  kRegistered = 3,
  // StringPool 3709 "You cannot go to that place."
  kCannotGo = 5,
  // StringPool 3671 / 3672, the target user is out of reach
  kTargetNotFound = 6,
  kTargetDied = 7,
  kNotAllowed = 8,
  // StringPool 3678 "It's the map you're currently on."
  kCurrentField = 9,
  // StringPool 3675 "This map is not available to enter for the list."
  kNotAvailableForList = 10,
  // StringPool 3679 "Users below level 7 are not allowed "
  kLevelTooLow = 11,
  // StringPool 11900 "You need to meet the requirements to enter this area."
  kRequirementsNotMet = 12,
};

// The refusal modes: u8 mode, u8 list, which the client ignores
[[nodiscard]] OutPacket MapTransferResult(MapTransferResultType type);
// kDeleted and kRegistered: every slot of the list, as UpdateFieldList reads
[[nodiscard]] OutPacket MapTransferListResult(
    MapTransferResultType type, uint8_t client_type, uint8_t list,
    const game::character::CharacterRecords& records);

// CBattleRecordMan::SetBattleRecoveryInfo values (KMST OnStatChanged)
struct BattleRecoveryInfo {
  int32_t hp_recovery = 0;
  int32_t mp_recovery = 0;
};

// The optional tail of CWvsContext::OnStatChanged 0x170D6F0
struct StatChangedExtra {
  bool excl_request_sent = false;
  std::optional<uint8_t> secondary_stat_changed_point;
  std::optional<BattleRecoveryInfo> battle_recovery_info;
};

[[nodiscard]] inline StatChangedExtra ExclRequestAnswer() {
  return {.excl_request_sent = true,
          .secondary_stat_changed_point = std::nullopt,
          .battle_recovery_info = std::nullopt};
}

// CWvsContext::OnStatChanged 0x170D6F0, the stats in game::character::cs
[[nodiscard]] OutPacket StatChanged(
    const game::character::CharacterData& character, uint64_t flags,
    const StatChangedExtra& extra);

[[nodiscard]] OutPacket ResultInstanceTable(
    std::string_view table, int32_t row, int32_t column,
    const game::skill::InstanceTableResult& result);

// Unix millis, 0 for no show
[[nodiscard]] OutPacket UpdateMapleTvShowTime(int64_t start_millis,
                                              int64_t end_millis);

// Opens the letter when index is above the client's CConfig+200
[[nodiscard]] OutPacket UpdateGmBoard(int32_t index, std::string_view url);

// LP 317 CWvsContext::OnEliteMobWMI 0x16AF170: mode 1 sends no template
[[nodiscard]] OutPacket EliteMobWmi(game::mob::EliteMobNoticeMode mode,
                                    int32_t field_id, int32_t template_id,
                                    std::chrono::milliseconds duration);

// LP 186 CWvsContext::OnWeatherEffectNotice 0x1687C00
[[nodiscard]] OutPacket WeatherEffectNotice(std::string_view text, int32_t type,
                                            std::chrono::milliseconds duration,
                                            bool forced);

// CNoticeQuestProgress::OnProgressMessage_Font 0xB50CC0 arguments
struct ProgressMessageFontStyle {
  // get_font_name_type 0x63F730 case, a StringPool font name
  int32_t font_name_type = 0;
  int32_t font_size = 0;
  // get_font_color_type 0x63D5C0 case, an ARGB color
  int32_t font_color_type = 0;
  int32_t fade_out_delay = 0;
};

// LP 187 CWvsContext::OnProgressMessageFont 0x168F2A0
[[nodiscard]] OutPacket ProgressMessageFont(
    const ProgressMessageFontStyle& style, std::string_view text);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_WVS_CONTEXT_PACKET_H_
