#ifndef LONEMS_GAME_GACHAPON_GACHAPON_H_
#define LONEMS_GAME_GACHAPON_GACHAPON_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "util/rng.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::gachapon {

// CUIGachaponRenewal_SendDrawRequest 0xF84F10 and its siblings: CP 138 mode
enum class GachaponRequest : uint8_t {
  kDraw = 0,
  kCancel = 1,
  kOpen = 2,
};

// CUIGachaponRenewal_Decode 0xF87230 first byte: 0 builds tabs from tickets
enum class GachaponOpenMode : uint8_t {
  kOwnedTickets = 0,
  kSingleTab = 1,
};

// CUIGachaponRenewal_GetTicketItemID 0xF83F50 maps a tab to its ticket
enum class GachaponTab : uint8_t {
  kGachapon = 0,
  kGachaponAlt = 1,
  kNebulite = 2,
  kChair = 3,
  kMount = 4,
  kPowergacha = 5,
  kRemote = 6,
};

// CUIGachaponRenewal_OnPacket 0xF89190 case 1064. Above 2: StringPool 1136
enum class GachaponResultCode : uint8_t {
  kSuccess = 0,
  kClose = 1,
  kMessage = 2,
  kError = 3,
};

inline constexpr size_t kGachaponTabCount = 7;
// CUIGachaponRenewal_GetTicketItemID 0xF83F50: the tickets of tabs 0 to 6
inline constexpr std::array<int32_t, kGachaponTabCount> kGachaponTickets = {
    5220000, 5220023, 5220098, 5220097, 5220099, 5220100, 5451000};
// CUIGachaponRenewal_Decode 0xF87230 mode 0 looks at tabs 0 to 4 only
inline constexpr size_t kOwnedTicketTabCount = 5;

[[nodiscard]] constexpr int32_t GachaponTicket(const GachaponTab tab) {
  return kGachaponTickets[std::to_underlying(tab)];
}

[[nodiscard]] constexpr std::optional<GachaponTab> GachaponTabOfTicket(
    const int32_t ticket_id) {
  for (size_t tab = 0; tab < kGachaponTabCount; ++tab) {
    if (kGachaponTickets[tab] == ticket_id) {
      return static_cast<GachaponTab>(tab);
    }
  }
  return std::nullopt;
}

[[nodiscard]] constexpr std::optional<GachaponTab> GachaponTabFromIndex(
    const int64_t index) {
  if (index < 0 || std::cmp_greater_equal(index, kGachaponTabCount)) {
    return std::nullopt;
  }
  return static_cast<GachaponTab>(index);
}

class GachaponTabs {
 public:
  constexpr void Add(const GachaponTab tab) {
    bits_ = static_cast<uint8_t>(bits_ | (1U << std::to_underlying(tab)));
  }
  [[nodiscard]] constexpr bool Has(const GachaponTab tab) const {
    return (bits_ & (1U << std::to_underlying(tab))) != 0;
  }
  [[nodiscard]] constexpr bool empty() const { return bits_ == 0; }

 private:
  uint8_t bits_ = 0;
};

// CUIGachaponRenewal_AddHistory 0xF890B0 drops the oldest entry at 10
inline constexpr size_t kMaxGachaponHistory = 10;
inline constexpr size_t kMaxGachaponNotices = 16;
inline constexpr size_t kMaxGachaponNoticeLength = 120;
inline constexpr size_t kMaxGachaponFeatured = 32;
inline constexpr size_t kMaxGachaponPoolEntries = 4096;
// The client waits 1000 ms after each LP 1064 before the next draw
inline constexpr std::chrono::milliseconds kMinGachaponDrawInterval{800};
// StringPool 5889, the phrase GMS put after the name in the win line
inline constexpr std::string_view kGachaponWinPhrase = "got a(n)";

struct GachaponEntry {
  int32_t item_id = 0;
  uint16_t min = 1;
  uint16_t max = 1;
  int32_t period_days = 0;
  item::ItemVariance variance = item::ItemVariance::kNone;
  bool announce = false;
  bool featured = false;
  int32_t line = 0;
};

struct GachaponPool {
  int32_t ticket_id = 0;
  std::string path;
  std::vector<GachaponEntry> entries;
  std::vector<uint64_t> cumulative_weights;
};

struct GachaponFeatured {
  GachaponTab tab = GachaponTab::kGachapon;
  int32_t item_id = 0;
};

class GachaponInfo {
 public:
  GachaponInfo() = default;
  GachaponInfo(std::vector<GachaponPool> pools,
               std::array<int8_t, kGachaponTabCount> pool_of_tab,
               std::vector<std::string> notices,
               std::vector<GachaponFeatured> featured);

  [[nodiscard]] const GachaponPool* GetPool(int32_t ticket_id) const;
  [[nodiscard]] std::span<const GachaponPool> pools() const { return pools_; }
  [[nodiscard]] std::span<const std::string> notices() const {
    return notices_;
  }
  [[nodiscard]] std::span<const GachaponFeatured> featured() const {
    return featured_;
  }
  [[nodiscard]] size_t entry_count() const;

 private:
  static constexpr int8_t kNoPool = -1;

  std::vector<GachaponPool> pools_;
  std::array<int8_t, kGachaponTabCount> pool_of_tab_ = {
      kNoPool, kNoPool, kNoPool, kNoPool, kNoPool, kNoPool, kNoPool};
  std::vector<std::string> notices_;
  std::vector<GachaponFeatured> featured_;
};

struct GachaponLoadError {
  std::string path;
  int32_t line = 0;
  std::string key;
  std::string message;

  [[nodiscard]] std::string ToString() const;
};

struct GachaponLoadResult {
  std::shared_ptr<const GachaponInfo> info =
      std::make_shared<const GachaponInfo>();
  std::vector<GachaponLoadError> errors;
  std::vector<std::string> warnings;
};

[[nodiscard]] std::filesystem::path GachaponRootFromEnvironment();

// Errors leave info empty
[[nodiscard]] GachaponLoadResult LoadGachaponInfo(
    const std::filesystem::path& root);

// The pool has at least one entry
[[nodiscard]] const GachaponEntry& Roll(const GachaponPool& pool,
                                        util::Rng& rng);

[[nodiscard]] uint16_t PrizeQuantity(const item::ItemSlot& item);

class GachaponHistory {
 public:
  [[nodiscard]] std::span<const item::ItemSlot> prizes() const {
    return prizes_;
  }
  void Push(item::ItemSlot prize);
  // Outlives the window, so reopening it does not reset the draw interval
  [[nodiscard]] std::optional<std::chrono::steady_clock::time_point> last_draw()
      const {
    return last_draw_;
  }
  void set_last_draw(const std::chrono::steady_clock::time_point last_draw) {
    last_draw_ = last_draw;
  }

 private:
  std::vector<item::ItemSlot> prizes_;
  std::optional<std::chrono::steady_clock::time_point> last_draw_;
};

struct GachaponAnnouncement {
  int32_t ticket_id = 0;
  item::ItemSlot prize;
};

// Sends exactly one LP 1064. Any refusal closes the window
[[nodiscard]] std::optional<GachaponAnnouncement> DrawGachapon(
    user::User& user, int32_t ticket_id, int64_t now,
    std::chrono::steady_clock::time_point steady_now, util::Rng& rng);

// Answers LP 1064 even with no window open, the client waits for it
void CancelGachapon(user::User& user);

}  // namespace lonems::game::gachapon

#endif  // LONEMS_GAME_GACHAPON_GACHAPON_H_
