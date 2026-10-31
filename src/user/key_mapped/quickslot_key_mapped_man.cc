#include "user/key_mapped/quickslot_key_mapped_man.h"

#include <array>
#include <cstddef>
#include <cstdint>

#include "net/packet.h"
#include "user/key_mapped/func_key_mapped_man.h"

namespace lonems::user {

namespace {

// Table 0x1E01AC8: the key codes of the 28 slots for each key setting
constexpr std::array<QuickslotKeyMap::Array, 2> kDefaultQuickslotKeyMaps = {{
    {42, 82, 71, 73, 29, 83, 79, 81, 2,  3,  4,  5,  16, 17,
     18, 19, 6,  7,  8,  9,  20, 30, 31, 32, 10, 11, 33, 34},
    {16, 17, 18, 19, 30, 31, 32, 33, 2,  3,  4,  5,  29, 56,
     44, 45, 6,  7,  8,  9,  46, 22, 23, 36, 10, 11, 37, 49},
}};

}  // namespace

const QuickslotKeyMap& DefaultQuickslotKeyMap(const KeySettingType type) {
  static const std::array<QuickslotKeyMap, 2> kSharedDefaults = {
      QuickslotKeyMap(
          util::CowPtr<QuickslotKeyMap::Array>::Make(kDefaultQuickslotKeyMaps[0])),
      QuickslotKeyMap(
          util::CowPtr<QuickslotKeyMap::Array>::Make(kDefaultQuickslotKeyMaps[1])),
  };
  return kSharedDefaults[static_cast<size_t>(type)];
}

QuickslotKeyMappedMan QuickslotKeyMappedMan::Default(
    const KeySettingType type) {
  return {.quickslot_key_mapped = DefaultQuickslotKeyMap(type)};
}

void QuickslotKeyMappedMan::Encode(net::OutPacket& packet) const {
  for (const int32_t key : quickslot_key_mapped) {
    packet.Encode4(static_cast<uint32_t>(key));
  }
}

void QuickslotKeyMappedMan::Decode(net::InPacket& packet) {
  for (int32_t& key : quickslot_key_mapped) {
    key = static_cast<int32_t>(packet.Decode4());
  }
}

}  // namespace lonems::user
