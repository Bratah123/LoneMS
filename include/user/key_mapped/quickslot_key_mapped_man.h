#ifndef LONEMS_USER_KEY_MAPPED_QUICKSLOT_KEY_MAPPED_MAN_H_
#define LONEMS_USER_KEY_MAPPED_QUICKSLOT_KEY_MAPPED_MAN_H_

#include <array>
#include <cstddef>
#include <cstdint>

#include "net/packet.h"
#include "user/key_mapped/func_key_mapped_man.h"

namespace lonems::user {

// SHORTCUT_DISPLAY_NO: the slots of CQuickslotKeyMappedMan.
inline constexpr size_t kShortcutDisplayNo = 28;

using QuickslotKeyMap = std::array<int32_t, kShortcutDisplayNo>;

// CQuickslotKeyMappedMan::OnInit 0xC13FB0 u8. Zero loads the client default.
enum class QuickslotKeyMappedInitType : uint8_t {
  kDefault = 0,
  kMapped = 1,
};

// CQuickslotKeyMappedMan::DefaultQuickslotKeyMap 0xC13E60, table 0x1E01AC8.
[[nodiscard]] const QuickslotKeyMap& DefaultQuickslotKeyMap(
    KeySettingType type);

// CQuickslotKeyMappedMan: the key code of every quick slot.
struct QuickslotKeyMappedMan {
  QuickslotKeyMap quickslot_key_mapped{};

  [[nodiscard]] static QuickslotKeyMappedMan Default(KeySettingType type);

  // CQuickslotKeyMappedMan::OnInit 0xC13FB0 and SaveQuickslotKeyMap.
  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);

  friend bool operator==(const QuickslotKeyMappedMan&,
                         const QuickslotKeyMappedMan&) = default;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_KEY_MAPPED_QUICKSLOT_KEY_MAPPED_MAN_H_
