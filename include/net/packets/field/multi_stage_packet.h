#ifndef LONEMS_NET_PACKETS_FIELD_MULTI_STAGE_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_MULTI_STAGE_PACKET_H_

#include <cstdint>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::field {

// CField_MultiStage::OnSessionValue 0x819180 -> StringPool 11145
inline constexpr std::string_view kMultiStageExpKey = "DI_Exp";
// CField_MultiStage::OnSessionValue 0x819180 -> StringPool 11146
inline constexpr std::string_view kMultiStageItemKey = "DI_ItemID";
// CField_MultiStage::OnSessionValue 0x819180 -> StringPool 11147, sent last
inline constexpr std::string_view kMultiStageUiKey = "DI_UI";
// CField_MultiStage::OnSessionValue 0x819180 -> SetReward type 0
inline constexpr std::string_view kMultiStageExpWord = "exp";
// CField_MultiStage::OnSessionValue 0x819180 -> SetReward type 1
inline constexpr std::string_view kMultiStageItemWord = "item";
// CField_MultiStage::OnSessionValue 0x819180 -> SetReward type 2
inline constexpr std::string_view kMultiStageExpItemWord = "expitem";

// CField_MultiStage::OnSetStage 0x81AEB0: multiStageObject.img/<set>/Stage
[[nodiscard]] OutPacket MultiStageSetStage(int32_t object_set, uint16_t stage);
// CField_MultiStage::SetMonsterGauge 0x817B70: max 0 hides it
[[nodiscard]] OutPacket MultiStageSetMonsterGauge(int32_t max, int32_t current);

}  // namespace lonems::net::packets::field

#endif  // LONEMS_NET_PACKETS_FIELD_MULTI_STAGE_PACKET_H_
