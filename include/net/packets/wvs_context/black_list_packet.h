#ifndef LONEMS_NET_PACKETS_WVS_CONTEXT_BLACK_LIST_PACKET_H_
#define LONEMS_NET_PACKETS_WVS_CONTEXT_BLACK_LIST_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/character_records.h"
#include "net/packet.h"

namespace lonems::net::packets::wvs_context {

// CWvsContext::SendBlackListRequest 0x168F430: u8 mode, str sTargetIGN
enum class BlackListRequest : uint8_t {
  // CTabBlackList::OnAddRequest 0x13E6450
  kAdd = 0,
  // CTabBlackList::OnDeleteRequest 0x13E0C00
  kDelete = 2,
};

// CWvsContext::OnBlackList 0x16AF610. Every mode clears CWvsContext+31260
enum class BlackListResult : uint8_t {
  // BlackListInsertRequestDone 0x16ABD90 appends with no duplicate check
  kInsertDone = 1,
  // BlackListDeleteRequestDone 0x16ABED0
  kDeleteDone = 3,
  // CharacterBlackList::DecodeBlackList 0xD42F10 replaces the list
  kLoadDone = 4,
  // StringPool 976
  kRequestFailed = 5,
  // StringPool 977
  kNotOnList = 6,
  // StringPool 978
  kAdminTarget = 7,
};

// Sets CWvsContext+31268, which OnMemoResult 0x1700370 waits for
[[nodiscard]] OutPacket BlackListLoadDone(
    std::span<const game::character::BlackListTarget> targets);
// kInsertDone or kDeleteDone. The client compares names case-sensitively
[[nodiscard]] OutPacket BlackListRequestDone(BlackListResult result,
                                             std::string_view target_ign);
// kRequestFailed, kNotOnList or kAdminTarget: a notice, nothing else
[[nodiscard]] OutPacket BlackListFailed(BlackListResult result);

}  // namespace lonems::net::packets::wvs_context

#endif  // LONEMS_NET_PACKETS_WVS_CONTEXT_BLACK_LIST_PACKET_H_
