#ifndef LONEMS_GAME_REWARD_BOX_REWARD_BOX_H_
#define LONEMS_GAME_REWARD_BOX_REWARD_BOX_H_

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "net/packet.h"

namespace lonems::game::reward_box {

// CUIRewardBox entry draw sub_11B8050 switches on the entry type (+264)
enum class RewardBoxType : uint32_t {
  kGameItem = 1,
  // Drawn with CItemInfo::GetSpecialName. LP 353 13 confirms it
  kCashItem = 2,
  kMaplePoint = 3,
  kMeso = 4,
  kExp = 5,
};

[[nodiscard]] constexpr bool IsRewardBoxType(const uint32_t value) {
  return value >= static_cast<uint32_t>(RewardBoxType::kGameItem) &&
         value <= static_cast<uint32_t>(RewardBoxType::kExp);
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
  // Button 4000 + n after 9672 "You really don't want the reward?"
  // The client drops the entry itself and expects no answer
  kDecline = 2,
};

enum class RewardFailReason : uint8_t {
  kFailed,
  kInventoryFull,
};

// sub_6CC680 / sub_6CCA20 option bits: which parts of an entry follow
// The four FILETIMEs at +4 / +12 / +20 / +28
inline constexpr uint8_t kRewardBoxDates = 0x1;
// Six u32 and three strings at +36 to +212, no reader traced
inline constexpr uint8_t kRewardBoxUnknownBlock36 = 0x2;
// One string at +515, no reader traced
inline constexpr uint8_t kRewardBoxUnknownText515 = 0x4;
// The text at +1116 the entry draw shows
inline constexpr uint8_t kRewardBoxDescription = 0x8;
// CWvsContext::OnRewardResult 0x16EE3B0 mode 9 decodes with option 9
inline constexpr uint8_t kRewardBoxListOptions =
    kRewardBoxDates | kRewardBoxDescription;
// CUIRewardBox::OnButtonClicked 0x11B60C0 encodes with option 0
inline constexpr uint8_t kRewardBoxRequestOptions = 0;

// The +36 block the client reads only under kRewardBoxUnknownBlock36
struct RewardBoxUnknownBlock36 {
  std::array<uint32_t, 6> values{};
  std::string text_60;
  std::string text_161;
  std::string text_212;
};

// The entry sub_6CCA20 decodes into the CWvsContext+31840 list (1120 bytes)
struct RewardBoxItem {
  // The client hides an entry whose sn is 0
  uint32_t sn = 0;
  // Unix millis, 0 is unset. The draw shows "Without limit" for an unset start
  int64_t date_start = 0;
  int64_t date_end = 0;
  // FILETIMEs at +20 / +28, no reader traced
  int64_t unknown_date_20 = 0;
  int64_t unknown_date_28 = 0;
  RewardBoxUnknownBlock36 unknown_36;
  RewardBoxType type = RewardBoxType::kGameItem;
  int32_t item_id = 0;
  int32_t count = 0;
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
  std::string unknown_text_515;
  std::string description;
  // Server side: 0 when any character of the account may claim it
  uint32_t character_id = 0;

  // sub_6CC680 / sub_6CCA20, the parts named by options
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

 private:
  std::vector<RewardBoxItem> items_;
  std::optional<uint32_t> pending_claim_;
};

}  // namespace lonems::game::reward_box

#endif  // LONEMS_GAME_REWARD_BOX_REWARD_BOX_H_
