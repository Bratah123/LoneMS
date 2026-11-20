#ifndef LONEMS_GAME_REWARD_BOX_REWARD_BOX_H_
#define LONEMS_GAME_REWARD_BOX_REWARD_BOX_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::reward_box {

// CUIRewardBox_DrawEntry 0x11B8050 switches on the entry type (+264)
enum class RewardBoxType : uint32_t {
  kGameItem = 1,
  // Drawn with CItemInfo::GetSpecialName. LP 353 13 confirms it
  kCashItem = 2,
  kMaplePoint = 3,
  kMeso = 4,
  kExp = 5,
};

[[nodiscard]] constexpr bool IsRewardBoxType(const uint32_t value) {
  return value >= std::to_underlying(RewardBoxType::kGameItem) &&
         value <= std::to_underlying(RewardBoxType::kExp);
}

// CWvsContext::OnRewardResult 0x16EE3B0 modes, named from StringPool 9673-9686
enum class RewardResultMode : uint8_t {
  // Not in the switch, so the default shows 9679 "Please try again"
  kRetry = 0,
  kList = 9,
  kMaplePointReceived = 11,
  kGameItemReceived = 12,
  kCashItemReceived = 13,
  kMesoReceived = 14,
  kExpReceived = 15,
  kMaplePointFailed = 20,
  kGameItemFailed = 21,
  kCashItemFailed = 22,
  kMesoFailed = 23,
  kExpFailed = 24,
};

// OnRewardResult mode 21 u8: 102 shows 12914, 103 shows 9684, others 9683
enum class GameItemFailCode : uint8_t {
  kFailed = 0,
  kInventoryFull = 102,
  kAlreadyHave = 103,
};

// OnRewardResult mode 22 u8: 0 shows 9679, 31 12914, 33 759, others 9686
enum class CashItemFailCode : uint8_t {
  kRetry = 0,
  // Any value the switch does not list
  kFailed = 1,
  kInventoryFull = 31,
  kAlreadyHave = 33,
};

// CUIRewardBox::OnButtonClicked 0x11B60C0 u8 after the entry
enum class RewardRequestMode : uint8_t {
  // Button 3000 + n, sent only while CWvsContext+28012 is set
  kAccept = 1,
  // Button 4000 + n after 9672. The client drops the entry, expects no answer
  kDecline = 2,
};

enum class RewardFailReason : uint8_t {
  kFailed,
  kInventoryFull,
};

// RewardBoxItem_Decode 0x6CCA20 option 0x1: FILETIMEs at +4 / +12 / +20 / +28
inline constexpr uint8_t kRewardBoxDates = 0x1;
// Six u32 and three strings at +36 to +212. No client caller passes it
inline constexpr uint8_t kRewardBoxUnknownBlock36 = 0x2;
// RewardBoxItem_Decode 0x6CCA20 -> fixed description at +515
inline constexpr uint8_t kRewardBoxDescriptionBuffer = 0x4;
// The text at +1116 the entry draw shows
inline constexpr uint8_t kRewardBoxDescription = 0x8;
// CUIRewardBox_DrawEntry 0x11B8050 draws the text before it as a title
inline constexpr char kRewardBoxTitleSeparator = '/';
// A title that draws nothing, so an untitled description keeps its '/'
inline constexpr std::string_view kRewardBoxBlankTitle = " ";
// CWvsContext::OnRewardResult 0x16EE3B0 mode 9 decodes with option 9
inline constexpr uint8_t kRewardBoxListOptions =
    kRewardBoxDates | kRewardBoxDescription;
// CUIRewardBox::OnButtonClicked 0x11B60C0 encodes with option 0
inline constexpr uint8_t kRewardBoxRequestOptions = 0;

// The +36 block, never on the wire since no caller sets its option bit
struct RewardBoxUnknownBlock36 {
  std::array<uint32_t, 6> values{};
  std::string text_60;
  std::string text_161;
  std::string text_212;
};

// The entry RewardBoxItem_Decode reads into the CWvsContext+31840 list
struct RewardBoxItem {
  // The client hides an entry whose sn is 0
  uint32_t sn = 0;
  // Unix millis, 0 is unset. The draw shows "Without limit" for an unset start
  int64_t date_start = 0;
  int64_t date_end = 0;
  // FILETIMEs at +20 / +28. Decoded, never read, not sent back in CP 919
  int64_t unknown_date_20 = 0;
  int64_t unknown_date_28 = 0;
  RewardBoxUnknownBlock36 unknown_36;
  RewardBoxType type = RewardBoxType::kGameItem;
  int32_t item_id = 0;
  // Not drawn by the client. Only the claim reads it
  int32_t count = 0;
  // +276 to +464: no client reader, only echoed back in CP 919
  uint32_t unknown_276 = 0;
  int64_t unknown_280 = 0;
  uint32_t unknown_288 = 0;
  int32_t maple_point = 0;
  int32_t meso = 0;
  int32_t exp = 0;
  uint32_t unknown_304 = 0;
  uint32_t unknown_308 = 0;
  std::string unknown_text_312;
  std::string unknown_text_413;
  std::string unknown_text_464;
  // RewardBoxItem_Encode 0x6CC680 formats the display string from this buffer
  std::string description_buffer;
  // "title/body": the draw splits it at the first kRewardBoxTitleSeparator
  std::string description;

  // RewardBoxItem_Encode 0x6CC680 / RewardBoxItem_Decode 0x6CCA20, by options
  void Encode(net::OutPacket& packet, uint8_t options) const;
  void Decode(net::InPacket& packet, uint8_t options);

  [[nodiscard]] bool IsExpired(int64_t now) const {
    return date_end != 0 && date_end <= now;
  }
};

// The CWvsContext+31840 list, kept on the user for the session
class RewardBox {
 public:
  [[nodiscard]] const std::vector<RewardBoxItem>& items() const {
    return items_;
  }
  [[nodiscard]] const RewardBoxItem* Find(uint32_t sn) const;
  void Set(std::vector<RewardBoxItem> items);
  // False when the list is full
  [[nodiscard]] bool Add(RewardBoxItem item);
  void Remove(uint32_t sn);

  // The sn whose claim waits on the database
  [[nodiscard]] const std::optional<uint32_t>& pending_claim() const {
    return pending_claim_;
  }
  void set_pending_claim(const uint32_t sn) { pending_claim_ = sn; }
  void clear_pending_claim() { pending_claim_.reset(); }

  [[nodiscard]] bool dojang_gift_pending() const {
    return dojang_gift_pending_;
  }
  void set_dojang_gift_pending(const bool pending) {
    dojang_gift_pending_ = pending;
  }

 private:
  std::vector<RewardBoxItem> items_;
  std::optional<uint32_t> pending_claim_;
  bool dojang_gift_pending_ = false;
};

// When a new entry is listed, and the text the box shows with it
struct RewardBoxGrant {
  // Unix millis, 0 is unset. An end alone starts at the time it is given
  int64_t date_start = 0;
  int64_t date_end = 0;
  // Drawn above the description. A '/' in it ends the title there
  std::string title;
  std::string description;
};

// Pure: each builder sets only its type's payload, the sn is 0 until stored
[[nodiscard]] RewardBoxItem MakeGameItemReward(int32_t item_id, int32_t count,
                                               const RewardBoxGrant& grant,
                                               int64_t now);
[[nodiscard]] RewardBoxItem MakeMesoReward(int32_t meso,
                                           const RewardBoxGrant& grant,
                                           int64_t now);
[[nodiscard]] RewardBoxItem MakeExpReward(int32_t exp,
                                          const RewardBoxGrant& grant,
                                          int64_t now);
[[nodiscard]] RewardBoxItem MakeMaplePointReward(int32_t maple_point,
                                                 const RewardBoxGrant& grant,
                                                 int64_t now);

struct DojangRankingGift {
  uint16_t quest_id = 0;
  int32_t week = 0;
  uint32_t place = 0;
};

// Stores a reward for a user and shows it. The user's channel sets one
class RewardBoxGiver {
 public:
  RewardBoxGiver() = default;
  RewardBoxGiver(const RewardBoxGiver&) = delete;
  RewardBoxGiver& operator=(const RewardBoxGiver&) = delete;
  RewardBoxGiver(RewardBoxGiver&&) = delete;
  RewardBoxGiver& operator=(RewardBoxGiver&&) = delete;
  virtual ~RewardBoxGiver() = default;

  // Why the reward is refused, nullopt once it is on its way to the box
  [[nodiscard]] virtual std::optional<std::string_view> Give(
      user::User& user, RewardBoxItem item,
      std::optional<DojangRankingGift> ranking_gift) = 0;
};

}  // namespace lonems::game::reward_box

#endif  // LONEMS_GAME_REWARD_BOX_REWARD_BOX_H_
