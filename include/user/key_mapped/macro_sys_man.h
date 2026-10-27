#ifndef LONEMS_USER_KEY_MAPPED_MACRO_SYS_MAN_H_
#define LONEMS_USER_KEY_MAPPED_MACRO_SYS_MAN_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "net/packet.h"
#include "util/fixed_string.h"

namespace lonems::user {

// SINGLEMACRO aSkill: the skills one macro casts.
inline constexpr size_t kSingleMacroSkillCount = 3;

// SINGLEMACRO sName[13]: SINGLEMACRO::Decode 0x6CC390 keeps 12 characters.
inline constexpr size_t kSingleMacroNameLength = 12;

// MACROSYSDATA::Decode 0x6CC450 reads at most five macros.
inline constexpr size_t kMaxSingleMacroCount = 5;

// SINGLEMACRO: sName, bMute and aSkill.
struct SingleMacro {
  util::FixedString<kSingleMacroNameLength> name;
  bool mute = false;
  std::array<int32_t, kSingleMacroSkillCount> skill{};

  friend bool operator==(const SingleMacro&, const SingleMacro&) = default;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

// MACROSYSDATA: aMacroSkill, a u8 count of SINGLEMACRO.
struct MacroSysData {
  std::array<SingleMacro, kMaxSingleMacroCount> macro_skill{};
  uint8_t count = 0;

  [[nodiscard]] std::span<const SingleMacro> macros() const {
    return std::span(macro_skill).first(count);
  }

  friend bool operator==(const MacroSysData& a, const MacroSysData& b) {
    return std::ranges::equal(a.macros(), b.macros());
  }

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

}  // namespace lonems::user

#endif  // LONEMS_USER_KEY_MAPPED_MACRO_SYS_MAN_H_
