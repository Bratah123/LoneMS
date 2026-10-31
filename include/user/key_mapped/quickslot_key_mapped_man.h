#ifndef LONEMS_USER_KEY_MAPPED_QUICKSLOT_KEY_MAPPED_MAN_H_
#define LONEMS_USER_KEY_MAPPED_QUICKSLOT_KEY_MAPPED_MAN_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

#include "net/packet.h"
#include "user/key_mapped/func_key_mapped_man.h"
#include "util/cow_ptr.h"

namespace lonems::user {

// SHORTCUT_DISPLAY_NO: the slots of CQuickslotKeyMappedMan
inline constexpr size_t kShortcutDisplayNo = 28;

// Compact CoW wrapper over the 28 quickslot key codes. Default layouts share a
// process-wide immutable slab with zero per-user heap allocations.
class QuickslotKeyMap {
 public:
  using Array = std::array<int32_t, kShortcutDisplayNo>;

  QuickslotKeyMap() = default;
  explicit QuickslotKeyMap(util::CowPtr<Array> shared) noexcept
      : slab_(std::move(shared)) {}

  [[nodiscard]] static constexpr size_t size() noexcept {
    return kShortcutDisplayNo;
  }

  [[nodiscard]] const int32_t* data() const noexcept {
    return slab_ ? slab_->data() : kZeroArray.data();
  }
  [[nodiscard]] const int32_t* begin() const noexcept { return data(); }
  [[nodiscard]] const int32_t* end() const noexcept {
    return data() + kShortcutDisplayNo;
  }

  [[nodiscard]] int32_t* data() { return slab_.GetOrCreate().data(); }
  [[nodiscard]] int32_t* begin() { return data(); }
  [[nodiscard]] int32_t* end() { return data() + kShortcutDisplayNo; }

  [[nodiscard]] const int32_t& operator[](size_t slot) const noexcept {
    return data()[slot];
  }
  [[nodiscard]] int32_t& operator[](size_t slot) {
    return slab_.GetOrCreate()[slot];
  }

  friend bool operator==(const QuickslotKeyMap& left,
                         const QuickslotKeyMap& right) noexcept {
    return left.data() == right.data() ||
           std::equal(left.begin(), left.end(), right.begin());
  }

 private:
  static constexpr Array kZeroArray{};
  util::CowPtr<Array> slab_;
};

static_assert(sizeof(QuickslotKeyMap) == 8);

// CQuickslotKeyMappedMan::OnInit 0xC13FB0 u8. Zero loads the client default
enum class QuickslotKeyMappedInitType : uint8_t {
  kDefault = 0,
  kMapped = 1,
};

// CQuickslotKeyMappedMan::DefaultQuickslotKeyMap 0xC13E60, table 0x1E01AC8
[[nodiscard]] const QuickslotKeyMap& DefaultQuickslotKeyMap(
    KeySettingType type);

// CQuickslotKeyMappedMan: the key code of every quick slot
struct QuickslotKeyMappedMan {
  QuickslotKeyMap quickslot_key_mapped;

  [[nodiscard]] static QuickslotKeyMappedMan Default(KeySettingType type);

  // CQuickslotKeyMappedMan::OnInit 0xC13FB0 and SaveQuickslotKeyMap
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);

  friend bool operator==(const QuickslotKeyMappedMan&,
                         const QuickslotKeyMappedMan&) = default;
};

static_assert(sizeof(QuickslotKeyMappedMan) == 8);

}  // namespace lonems::user

#endif  // LONEMS_USER_KEY_MAPPED_QUICKSLOT_KEY_MAPPED_MAN_H_
