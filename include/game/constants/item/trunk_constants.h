#ifndef LONEMS_GAME_CONSTANTS_ITEM_TRUNK_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_ITEM_TRUNK_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::game::constants {

// CP 139 u8 mode, every CTrunkDlg::Send* and SetRet 0xD9E6F0
enum class TrunkRequest : uint8_t {
  kGetItem = 4,
  kPutItem = 5,
  kSortItem = 6,
  kMoney = 7,
  kCloseDialog = 8,
};

// LP 1087 u8 result, CTrunkDlg::OnPacket 0xDA2E90
enum class TrunkResult : uint8_t {
  kGetSuccess = 9,
  kGetUnknown = 10,
  kGetNoMoney = 11,
  kGetHavingOnlyItem = 12,
  kPutSuccess = 13,
  kPutIncorrectRequest = 14,
  kSortItem = 15,
  kPutNoMoney = 16,
  kPutNoSpace = 17,
  kPutUnknown = 18,
  kMoneySuccess = 19,
  kMoneyUnknown = 20,
  // Leaves m_bTrunkRequestSent set, so never a refusal
  kCheckSsn2 = 21,
  kOpenTrunkDlg = 22,
  kTradeBlocked = 23,
  kTradeBlockedNotActiveAccount = 24,
  kTradeBlockedSnapshot = 25,
  // Leaves m_bTrunkRequestSent set, so never a refusal
  kBlockedBehavior = 26,
  kGetItemExpired = 27,
  kBlockFunction = 28,
};

// The default of trunks.slot_count
inline constexpr uint8_t kTrunkDefaultSlotCount = 4;
// OnIncTrunkCount refuses more, OnCashItemResIncTrunkCountDone 0x5DC040 kicks
inline constexpr uint8_t kTrunkMaxSlotCount = 96;
// CCashShop::OnIncTrunkCount 0x5C04A0 adds 4 per purchase
inline constexpr uint8_t kTrunkSlotIncrement = 4;
// CCashShop::OnIncTrunkCount 0x5C04A0 needs this balance, StringPool 8237
inline constexpr int32_t kTrunkSlotIncrementPrice = 2500;

// CTrunkDlg::SetGetItems 0xDA2170: type 1 to 5, each with its own list
inline constexpr size_t kTrunkItemTypeCount = 5;
// CTrunkDlg::SetGetItems 0xDA21CC reads m_nMoney on this bit
inline constexpr uint64_t kTrunkFlagMoney = 2;
// CTrunkDlg::SetGetItems 0xDA2272: the list of type 1 to 5, whole
inline constexpr std::array<uint64_t, kTrunkItemTypeCount> kTrunkFlagTypes = {
    4, 8, 16, 32, 64};
// CTrunkDlg::SetGetItems 0xDA2170: the money and every type
inline constexpr uint64_t kTrunkFlagAll = 0x7E;

// One move in flight already caps a user. This stops a tool spamming refusals
inline constexpr int64_t kTrunkRequestBurst = 16;
inline constexpr int64_t kTrunkRequestRefillPerSecond = 8;
inline constexpr std::chrono::seconds kTrunkSortInterval{1};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_ITEM_TRUNK_CONSTANTS_H_
