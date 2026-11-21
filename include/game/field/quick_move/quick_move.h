#ifndef LONEMS_GAME_FIELD_QUICK_MOVE_QUICK_MOVE_H_
#define LONEMS_GAME_FIELD_QUICK_MOVE_QUICK_MOVE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/field/field_state.h"
#include "net/packet.h"
#include "wz/field_info.h"

namespace lonems::game::field {

// CUIQuickMove 0x11AC9A0 loads UI/UIWindow2.img/EasyMove/<code>
enum class QuickMoveCode : int32_t {
  kGladiator = 0,
  kMonsterPark = 1,
  kDimensionalPortal = 2,
  kFreeMarket = 3,
  kArdentmill = 4,
  kBoat = 5,
  kTaxi = 6,
  kBaret = 7,
  kCat = 8,
  kDojo = 9,
  kSpinningGlasses = 10,
  kBlueKnightOfCygnusWoman = 11,
  kBlueKnightOfCygnusMan = 12,
  kBigHeadward = 13,
  kNurse = 14,
  kPinkKnightOfCygnusWoman = 15,
  kPinkKnightOfCygnusMan = 16,
  kWaitress = 17,
  kBunny = 18,
  kGirl = 19,
  kAnnouncer = 20,
  kMobileWoman = 21,
};

struct QuickMoveScript {
  std::string_view name;
  int32_t speaker_id;
};

// Client QuickMoveInfo, read by QuickMoveInfo::Decode 0x881CF0 in this order
struct QuickMoveInfo {
  int32_t qmi_id = 0;
  // 0 makes the client send CP 445 with qmi_id instead of talking to an NPC
  int32_t template_id = 0;
  QuickMoveCode code = QuickMoveCode::kGladiator;
  int32_t level_min = 0;
  std::string_view message;
  // Unix millis. 0 leaves that end of the window open
  int64_t start = 0;
  int64_t end = 0;
  // Listed only in Map.wz info/town fields
  bool town_only = false;
  std::optional<QuickMoveScript> script = std::nullopt;

  void Encode(net::OutPacket& packet) const;
  [[nodiscard]] bool IsOpen(int64_t now_unix_millis) const;
};

// CUIQuickMove::CUIQuickMove 0x11AC9A0 shows at most 18 entries
inline constexpr size_t kMaxQuickMoveInfos = 18;

// The entries one field lists, in configuration order
class QuickMoveList {
 public:
  void Add(const QuickMoveInfo& info);

  [[nodiscard]] std::span<const QuickMoveInfo* const> entries() const {
    return std::span(entries_).first(count_);
  }
  [[nodiscard]] const QuickMoveInfo* FindByTemplate(int32_t template_id) const;
  [[nodiscard]] const QuickMoveInfo* FindByQmiId(int32_t qmi_id) const;

 private:
  std::array<const QuickMoveInfo*, kMaxQuickMoveInfos> entries_{};
  size_t count_ = 0;
};

// The configured entries open now that this field lists
[[nodiscard]] QuickMoveList QuickMoveInfosFor(
    const wz::FieldTemplate& field_template, InstanceId instance,
    int64_t now_unix_millis);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_QUICK_MOVE_QUICK_MOVE_H_
