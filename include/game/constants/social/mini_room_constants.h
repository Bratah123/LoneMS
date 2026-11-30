#ifndef LONEMS_GAME_CONSTANTS_SOCIAL_MINI_ROOM_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_SOCIAL_MINI_ROOM_CONSTANTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace lonems::game::constants {

// MiniRoomFactory 0xA9FE40, KMST E_MINI_ROOM_TYPE
enum class MiniRoomType : uint8_t {
  kNone = 0,
  kOmok = 1,
  kMemoryGame = 2,
  kBattleRpsGame = 3,
  kTradingRoom = 4,
  kPersonalShop = 5,
  kEntrustedShop = 6,
  kCashTradingRoom = 7,
  kWeddingEx = 8,
  kCandyTradingRoom = 9,
  kMultiYutGame = 10,
  kSignRoom = 11,
  kTenthAnniBoardGame = 12,
  kBingoGameMulti = 13,
  kOmokRenewal = 14,
  kMemoryGame2013 = 15,
  kOneCardGameRoom = 16,
};

// CMiniRoomBaseDlg::OnPacketBase 0xAA3590 routes actions by room type
enum class MiniRoomAction : uint8_t {
  kTrpPutItem = 0,
  kOneCardChangeColorRequest = 2,
  kTrpPutMoney = 4,
  kTrpTrade = 8,
  kTrpUnTrade = 12,
  kTrpMoveItemToInventory = 13,
  kTrpItemCrc = 14,
  kTrpTradeRestraintItem = 15,
  kCreate = 16,
  kCreateCancel = 17,
  kCreateResult = 18,
  kEnter = 19,
  kEnterResult = 20,
  kInvite = 21,
  kInviteResult = 22,
  kGameMessage = 23,
  kChat = 24,
  kUserChat = 25,
  kBalloon = 26,
  kAvatar = 27,
  kLeave = 28,
  kNotAvailableField = 29,
  kUnknownMiniRoomAction30 = 30,
  kCheckSsn2 = 31,
  kTrpTradeMoneyLimit = 32,
  kEspPutItem = 33,
  kEspBuyItem = 37,
  kEspPurchaseItem = 41,
  kEspSellItem = 42,
  kEspBuyResult = 46,
  kEspMoveItemToInventory = 49,
  kEspGoOut = 50,
  kEspArrangeItem = 51,
  kEspClose = 52,
  kEspWithdrawAllResult = 53,
  kEspWithdrawMoney = 54,
  kEspWithdrawMoneyResult = 55,
  kEspAdminChangeTitle = 56,
  kEspDeliverVisitList = 57,
  kEspDeliverBlackList = 58,
  kEspAddBlackList = 59,
  kEspDeleteBlackList = 60,
  kEspSetTitle = 61,
  kPspPutItem = 62,
  kPspBuyItem = 66,
  kPspPurchaseItem = 70,
  kPspBuyResult = 71,
  kPspSellItem = 72,
  kPspSellResult = 76,
  kPspRefresh = 77,
  kPspAddSoldItem = 78,
  kPspMoveItemToInventory = 79,
  kPspBan = 80,
  kPspKickedTimeOver = 81,
  kPspDeliverBlackList = 82,
  kPspAddBlackList = 83,
  kPspDeleteBlackList = 84,
  kPspSetTitle = 85,
  kPspTradeRestraintItem = 86,
  kMgrpTieRequest = 87,
  kMgrpTieResult = 88,
  kMgrpGiveUpRequest = 89,
  kMgrpGiveUpResult = 90,
  kMgrpRetreatRequest = 91,
  kMgrpRetreatResult = 92,
  kMgrpLeaveEngage = 93,
  kMgrpLeaveEngageCancel = 94,
  kMgrpUserReady = 95,
  kMgrpUserCancelReady = 96,
  kMgrpUserBan = 97,
  kMgrpUserStart = 98,
  kMgrpGameResult = 99,
  kMgrpTimeOver = 100,
  kOmokPutStoneChecker = 101,
  kOmokPutStoneCheckerErr = 102,
  kMemoryTurnUpCard = 105,
  kMemoryMatchCard = 106,
  kWrpPrepareWedding = 107,
  kWrpStartWedding = 108,
  kWrpEndWedding = 109,
  kWrpFinale = 110,
  kWrpFinaleResult = 111,
  kWrpBan = 112,
  kRpsInvite = 114,
  kRpsResult = 115,
  kCtrpGift = 116,
  kCtrpReply = 117,
  kBgInitReq = 118,
  kBgInitAck = 119,
  kBgInviteReq = 120,
  kBgDiceReq = 121,
  kBgDiceAck = 122,
  kBgResultAck = 123,
  kBgLeaveAck = 124,
  kBgErrorAck = 125,
  kBgYourTurnAck = 126,
  kMygSelectPieceReq = 128,
  kMygSelectPieceAck = 129,
  kMygChoosePositionReq = 130,
  kMygChoosePositionAck = 131,
  kMygOppChoosePositionAck = 132,
  kMygFinishMovePieceReq = 133,
  kMygFinishMovePieceAck = 134,
  kMygFinishDiceReq = 135,
  kMygFinishDiceNotAutoReq = 136,
  kMygReSelectReq = 137,
  kMygReSelectAck = 138,
  kSignReq = 139,
  kSignRes = 140,
  kTabgAtPosReq = 141,
  kTabgAtPosAck = 142,
  kTabgTameReq = 143,
  kTabgTameAck = 144,
  kTabgChangedStateAck = 145,
  kTabgChangedHpAck = 146,
  kTabgSelectCellReq = 147,
  kTabgSelectCellAck = 148,
  kTabgPayReq = 149,
  kTabgDieAck = 150,
  kTabgDestroyedShieldAck = 151,
  kTabgEffectAck = 152,
  kTabgHpSyncAck = 153,
  kTabgSpecialEffect = 154,
  kMbingoSelectNumber = 155,
  kMbingoUserTurn = 156,
  kMbingoAllUserState = 157,
  kMbingoResult = 163,
  kMbingoLineComplete = 164,
  kOneCardRequest = 165,
  kOneCardEmotionRequest = 166,
  kOneCardPutCardResult = 167,
  kOneCardGetCardResult = 168,
  kOneCardChangeColorResult = 169,
  kOneCardUserPossibleActionResult = 170,
  kOneCardScreenEffect = 171,
  kOneCardEffectResult = 172,
  kOneCardEmotionResult = 173,
  kOneCardUiOpenAck = 174,
};

// GetMRPTypeOffset 0x16CD280 adds GetPacketKey & 3 to these CP actions
inline constexpr std::array<MiniRoomAction, 9> kRandomizedActions = {
    MiniRoomAction::kTrpPutItem,  MiniRoomAction::kTrpPutMoney,
    MiniRoomAction::kTrpTrade,    MiniRoomAction::kEspPutItem,
    MiniRoomAction::kEspBuyItem,  MiniRoomAction::kEspSellItem,
    MiniRoomAction::kPspPutItem,  MiniRoomAction::kPspBuyItem,
    MiniRoomAction::kPspSellItem,
};
inline constexpr uint8_t kRandomizedActionSpan = 4;

// The base of a randomized CP 321 action, else the action itself
[[nodiscard]] constexpr MiniRoomAction NormalizeMiniRoomAction(
    const uint8_t action) {
  for (const MiniRoomAction base : kRandomizedActions) {
    const auto value = std::to_underlying(base);
    if (action >= value && action < value + kRandomizedActionSpan) {
      return base;
    }
  }
  return static_cast<MiniRoomAction>(action);
}

// OnEnterResultStatic 0xAA21F0 u8 error after type 0, KMST MREnterResult_*
enum class MiniRoomEnterResult : uint8_t {
  kNoRoom = 1,
  kFull = 2,
  kBusy = 3,
  kDead = 4,
  kEvent = 5,
  kPermissionDenied = 6,
  kNoTrading = 7,
  kEtc = 8,
  kOnlyInSameField = 9,
  kNearPortal = 10,
  kCreateCountOver = 11,
  kCreateIpCountOver = 12,
  kExistMiniRoom = 13,
  kNotAvailableFieldGame = 14,
  kNotAvailableFieldPersonalShop = 15,
  kNotAvailableFieldEntrustedShop = 16,
  kOnBlockedList = 17,
  kIsManaging = 18,
  kTournament = 19,
  kAlreadyPlaying = 20,
  kNotEnoughMoney = 21,
  kInvalidPassword = 22,
  kNotAvailableFieldShopScanner = 23,
  kExpired = 24,
  kTooShortTimeInterval = 25,
  kAlreadyWedding = 26,
  kCheckPartnersInventory = 27,
  kNotOnTime = 28,
  kAlreadyGiftTaken = 29,
  kNotSameField = 30,
  kBlockedBehavoir = 31,
  kSignOnlyInSameField = 32,
};

// OnInviteResultStatic 0xAA3100 u8 code, KMST MRInvite_*
enum class MiniRoomInviteResult : uint8_t {
  kSuccess = 0,
  kNoCharacter = 1,
  kCannotInvite = 2,
  kRejected = 3,
  kBlocked = 4,
  kCantInviteDupeCharacter = 5,
  kOverPlay = 6,
  kCantInviteOverPlay = 7,
  kLowPop = 8,
  kCantInviteLowPop = 9,
  kNotSameField = 10,
  kBusy = 11,
  kLimit = 12,
  kBlockedBehavior = 14,
};

// OnInviteResultStatic 0xAA3100 u8 after a nonzero code: 1 Notice, 0 chat
inline constexpr uint8_t kInviteResultNotice = 1;

// OnLeaveBase 0xAA04B0 then each OnLeave u8 reason, KMST MRLeave_*
enum class MiniRoomLeaveReason : uint8_t {
  kUserRequest = 0,
  kWrongPosition = 1,
  kClosed = 2,
  kHostOut = 3,
  kBooked = 4,
  kKicked = 5,
  kOpenTimeOver = 6,
  kTradeDone = 7,
  kTradeFail = 8,
  kOnlyItem = 9,
  kExpired = 10,
  kDenied = 11,
  kFieldError = 12,
  kItemCrcFailed = 13,
  kNoMoreItem = 14,
  kKickedTimeOver = 15,
  kOpen = 16,
  kStartManage = 17,
  kClosedTimeOver = 18,
  kEndManage = 19,
  kDestroyByAdmin = 20,
  kCandyNoCandy = 26,
  kCandyNoHostInven = 27,
  kCandyNoGuestInven = 28,
  kCandyReject = 29,
  kCandyNotOnTime = 30,
  kCandyDone = 31,
};

// MakeGameMessage 0xAA12C0 u8 type of LP 1094 chat sub 23
enum class MiniRoomGameMessage : uint8_t {
  kBanned = 0,
  kTurn = 1,
  kGiveUp = 2,
  kRetreatRequested = 3,
  kLeft = 4,
  kLeaveEngaged = 5,
  kLeaveEngageCancelled = 6,
  kEntered = 7,
  kNotEnoughMoney = 8,
  kMatchedCards = 9,
  kTenSecondsLeft = 101,
  kGameStarted = 102,
  kGameEnded = 103,
};

// COmokDlg::OnGameResult 0xB7C330 stores the result in this[1476]
enum class MiniGameResult : uint8_t { kGiveUp = 0, kTie = 1, kWin = 2 };

// COmokDlg::OnPutStoneCheckerErr 0xB7C120 selects message 635 or 634
enum class OmokStoneError : uint8_t { kNormal = 103, kDoubleThree = 104 };

// COmokDlg::OnEnterResult 0xB833E0 reads the tournament flag into this[68]
inline constexpr uint8_t kMiniGameTournamentOff = 0;
// COmokDlg::OnGameResult 0xB7C330 reads one record for each slot
inline constexpr uint8_t kMiniGameMaxUsers = 2;
// CMemoryGameDlg::OnEnterResult 0xA7E5A0 sets count from the room spec
inline constexpr std::array<uint8_t, 3> kMemoryCardCounts{12, 20, 30};
inline constexpr int32_t kMemoryGameKit = 4'080'100;
// OnUserStart 0xA7EBB0 adds 200 ms per card before the first turn
inline constexpr std::chrono::milliseconds kMemoryPreviewPerCard{200};
inline constexpr std::chrono::milliseconds kMemoryPreviewTail{1500};
// OnTurnUpCard 0xA7E910 blocks the next turn during the miss animation
inline constexpr std::chrono::milliseconds kMemoryMissDisplay{1600};
inline constexpr std::chrono::seconds kMemoryTurnTime{10};
// GetStoneCheckerPositionFromPoint 0xB7B4E0 maps a click to this board
inline constexpr int32_t kOmokBoardSize = 15;
// SendCreateMiniGameRequest 0x16FE570 sends the kit's stone set in spec
inline constexpr uint8_t kOmokSetCount = 12;
inline constexpr int32_t kOmokFirstItem = 4'080'000;
// is_minigame_item 0x6D97E0 checks the kit's category
inline constexpr int32_t kMiniGameItemType = 408;
inline constexpr size_t kMaxMiniGameTitleLength = 30;
inline constexpr size_t kMaxMiniGamePasswordLength = 12;
// COmokDlg::OnUserStart 0xB83C60 sets the local colour at this[1464]
inline constexpr uint8_t kOmokFirstStone = 1;
inline constexpr uint8_t kOmokSecondStone = 2;
// COmokDlg::OnUserStart 0xB83C60 sets the turn timer at this[1473]
inline constexpr std::chrono::seconds kOmokTurnTime{30};
inline constexpr std::chrono::seconds kOmokTimeOverEarly{2};
inline constexpr std::chrono::seconds kOmokTimeOverGrace{3};
inline constexpr int32_t kMiniGameWinScore = 2;
inline constexpr int32_t kMiniGameDrawScore = 1;
inline constexpr uint8_t kMiniGameFirstMover = 0;

// CPersonalShopDlg::OnPacket 0xBC0100 case 71, BuyResult u8
enum class ShopBuyResult : uint8_t {
  kSuccess = 0,
  kNoStock = 1,
  kNoMoney = 2,
  kOverPrice = 3,
  kOverMoney = 4,
  kNoSlot = 5,
  kOnlyItem = 6,
  kGender = 7,
  kUnderAge = 8,
  kExpired = 9,
  kCashItem = 10,
  kUnable = 11,
  kInvalidData = 12,
  kTradeRestraint = 14,
  kTradeMoneyLimit = 15,
};

// CEntrustedShopDlg::OnWithdrawAllResult 0x705670 u8
enum class WithdrawAllResult : uint8_t {
  kSuccess = 0,
  kOverMoney = 1,
  kOnlyItem = 2,
  kNoSlot = 3,
  kUnknown = 4,
  // Closes the dialog with no text
  kClosed = 5,
};

// CWvsContext::OnEntrustedShopCheckResult 0x17007D0 u8 (LP 71)
enum class EntrustedShopCheckResult : uint8_t {
  kAvailable = 7,
  kAlreadyOpen = 8,
  kRetrieveFromStoreBank = 9,
  kUsedByOtherCharacter = 10,
  kUnavailable = 11,
  kStoreBankHasItems = 15,
  kGetPosResult = 16,
  kEnter = 17,
};

// OnEntrustedShopCheckResult 0x17007D0 case 16: channel 0xFD-0xFF shows 4213
inline constexpr uint8_t kNoRemoteShopChannel = 0xFF;
// get_cashslot_item_type 0x55A1D0 case 547 -> 40 SendRemoteShopOpenRequest
inline constexpr int32_t kRemoteShopControllerType = 547;

// CStoreBankDlg::SetRet 0xD3B060 CP 141 u8
enum class StoreBankRequest : uint8_t {
  kCalculateFee = 0x1F,
  kGetAll = 0x20,
  kClose = 0x21,
};

// CStoreBankDlg::OnPacket 0xD3D220 LP 1089 u8
enum class StoreBankResultType : uint8_t {
  kOpen = 41,
  kCalculateFee = 42,
  kShopOpen = 43,
  kUnavailable = 44,
};

// CStoreBankDlg::OnPacket 0xD3D220 LP 1088 u8
enum class StoreBankGetAllResult : uint8_t {
  kRefresh = 35,
  kSuccess = 36,
  kOverMoney = 37,
  kOnlyItem = 38,
  kNoFee = 39,
  kNoSlot = 40,
};

// LP 1089 type 43 field id 999999999 shows 4235, nothing left to retrieve
inline constexpr int32_t kStoreBankNoShopField = 999'999'999;
// The NPC whose script opens CStoreBankDlg
inline constexpr int32_t kStoreBankNpc = 9'030'000;

// CTradingRoomDlg holds 2 users and slots 1-9 per side
inline constexpr uint8_t kTradingRoomMaxUsers = 2;
inline constexpr uint8_t kTradingRoomSlotCount = 9;
// Visitors per shop. Slot 0 is the owner or the Hired Merchant
inline constexpr uint8_t kShopMaxUsers = 4;
// A Personal Shop's listing slots, not in WZ. The client array holds 30
inline constexpr uint8_t kPersonalShopSlotCount = 16;
// ZArray_CPersonalShopDlg::ITEM_::_Alloc 0xBB4560: ctors size items to 30
inline constexpr uint8_t kMaxShopItems = 30;
// _CheckShopTitle 0x16E7C90 caps the title at 50 characters
inline constexpr size_t kMaxMiniRoomTitleLength = 50;
// HandleLButtonDblClk 0x1509CE0 password input holds 30 characters
inline constexpr size_t kMaxMiniRoomPasswordLength = 30;
inline constexpr size_t kMaxMiniRoomChatLength = 100;
// The entrusted EnterResult tail repeats this many recent lines
inline constexpr size_t kEntrustedShopChatLog = 20;
inline constexpr size_t kEntrustedShopVisitLog = 50;
// DecodeSoldItemList 0x706850 reads the sold row count as a u8
inline constexpr size_t kMaxEntrustedShopSold = 255;
// CEntrustedShopDlg::CBlackListDlg::AddBlackList 0x706E60: 20 names, 4-12 chars
inline constexpr size_t kMaxShopBlackList = 20;
inline constexpr size_t kMinBlackListNameLength = 4;
inline constexpr size_t kMaxBlackListNameLength = 12;
// Two shops never open closer than this, in pixels
inline constexpr int32_t kMinShopDistance = 100;
// SendEntrustedShopCheckRequest 0x1700560 refuses near a visible portal
inline constexpr int32_t kMinShopPortalDistance = 100;
// SendEntrustedShopCheckRequest 0x1700560 needs a level above 15
inline constexpr uint8_t kEntrustedShopMinLevel = 16;
// Item.wz 0503.img slotMax of a permit with no value
inline constexpr uint8_t kDefaultEntrustedShopSlots = 16;
// How long a Hired Merchant stays open
inline constexpr std::chrono::hours kEntrustedShopDuration{24};
// StringPool 4247: Fredrick keeps goods 1 day free, then 1% a day to 100%
inline constexpr int64_t kStoreBankFreeDays = 1;
inline constexpr int64_t kStoreBankFeePercentPerDay = 1;
inline constexpr int64_t kStoreBankMaxFeePercent = 100;
inline constexpr int64_t kMillisPerDay = 86'400'000;
// The share of a traded meso offer the receiver loses
inline constexpr int64_t kTradeFeePercent = 5;
// SP 4773: level 15 and under trade at most 1,000,000 mesos a day
inline constexpr uint8_t kTradeMoneyLimitLevel = 15;
inline constexpr int64_t kTradeMoneyDailyLimit = 1'000'000;
// CPersonalShopDlg::BuyItem 0xBB64D0 sends no buy past this, SP 4773
inline constexpr int64_t kLowLevelShopBuyLimit = 1'000'000;
// fieldLimit bit 7 (field+860 < 0) refuses a mini game, SP 595
inline constexpr int32_t kFieldOptMiniGameLimit = 0x80;
// CField::SendInviteTradingRoomMsg 0x7ABB60 refuses fields 933xxxxxx
inline constexpr int32_t kNoTradeFieldPrefix = 933;
// CField::SendInviteTradingRoomMsg 0x7ABB60: field type 36 is Battle Mode
inline constexpr int32_t kBattleModeFieldType = 36;
// GetPersonalShopTax 0xBB2BD0 tiers: below each total, the tax per 10000
inline constexpr std::array<int64_t, 6> kShopTaxThresholds = {
    100'000, 1'000'000, 5'000'000, 10'000'000, 25'000'000, 100'000'000};
inline constexpr std::array<int64_t, 7> kShopTaxPerTenThousand = {
    0, 40, 90, 150, 200, 250, 300};
// is_minigame_item / permit families, item id / 10000
inline constexpr int32_t kPersonalShopPermitType = 514;
inline constexpr int32_t kEntrustedShopPermitType = 503;
// Rate budgets for room chat and actions, and the client's 2 s invite gap
inline constexpr int64_t kMiniRoomRequestBurst = 10;
inline constexpr int64_t kMiniRoomRequestRefillPerSecond = 5;
inline constexpr std::chrono::milliseconds kMiniRoomInviteInterval{2000};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_SOCIAL_MINI_ROOM_CONSTANTS_H_
