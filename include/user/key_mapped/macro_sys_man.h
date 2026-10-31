#ifndef LONEMS_USER_KEY_MAPPED_MACRO_SYS_MAN_H_
#define LONEMS_USER_KEY_MAPPED_MACRO_SYS_MAN_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "net/packet.h"
#include "util/cow_ptr.h"
#include "util/fixed_string.h"

namespace lonems::user {

// SINGLEMACRO aSkill: the skills one macro casts
inline constexpr size_t kSingleMacroSkillCount = 3;

// SINGLEMACRO sName[13]: SINGLEMACRO::Decode 0x6CC390 keeps 12 characters
inline constexpr size_t kSingleMacroNameLength = 12;

// MACROSYSDATA::Decode 0x6CC450 reads at most five macros
inline constexpr size_t kMaxSingleMacroCount = 5;

// Compact 14-byte inline string replacing 24-byte MYSQL_BIND FixedString in RAM
class MacroName {
 public:
  constexpr MacroName() = default;
  // NOLINTNEXTLINE(google-explicit-constructor)
  constexpr MacroName(
      const util::FixedString<kSingleMacroNameLength>& fixed) noexcept {
    assign(fixed.view());
  }

  constexpr void clear() noexcept {
    data_[0] = '\0';
    size_ = 0;
  }

  constexpr void assign(const std::string_view value) noexcept {
    const size_t n = std::min(value.size(), kSingleMacroNameLength);
    for (size_t i = 0; i < n; ++i) {
      data_[i] = value[i];
    }
    data_[n] = '\0';
    size_ = static_cast<uint8_t>(n);
  }

  [[nodiscard]] constexpr const char* c_str() const noexcept {
    return data_.data();
  }
  [[nodiscard]] constexpr size_t size() const noexcept { return size_; }
  [[nodiscard]] constexpr bool empty() const noexcept { return size_ == 0; }
  [[nodiscard]] constexpr std::string_view view() const noexcept {
    return {data_.data(), size_};
  }
  // NOLINTNEXTLINE(google-explicit-constructor)
  constexpr operator std::string_view() const noexcept { return view(); }
  // NOLINTNEXTLINE(google-explicit-constructor)
  operator util::FixedString<kSingleMacroNameLength>() const noexcept {
    util::FixedString<kSingleMacroNameLength> out;
    out.assign(view());
    return out;
  }

  friend constexpr bool operator==(const MacroName& a,
                                   const MacroName& b) noexcept {
    return a.view() == b.view();
  }

 private:
  std::array<char, kSingleMacroNameLength + 1> data_{};
  uint8_t size_ = 0;
};

static_assert(sizeof(MacroName) == 14);

// SINGLEMACRO: sName, bMute and aSkill
struct SingleMacro {
  MacroName name;
  bool mute = false;
  std::array<int32_t, kSingleMacroSkillCount> skill{};

  friend bool operator==(const SingleMacro&, const SingleMacro&) = default;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

static_assert(sizeof(SingleMacro) == 28);

// Lazily allocated CoW macro slot array: zero heap bytes until count > 0
class MacroSkillArray {
 public:
  using Array = std::array<SingleMacro, kMaxSingleMacroCount>;

  MacroSkillArray() = default;

  [[nodiscard]] static constexpr size_t size() noexcept {
    return kMaxSingleMacroCount;
  }
  [[nodiscard]] bool allocated() const noexcept {
    return static_cast<bool>(slab_);
  }
  void Clear() noexcept { slab_.reset(); }

  [[nodiscard]] const SingleMacro* data() const noexcept {
    static const Array kEmpty{};
    return slab_ ? slab_->data() : kEmpty.data();
  }
  [[nodiscard]] const SingleMacro* begin() const noexcept { return data(); }
  [[nodiscard]] const SingleMacro* end() const noexcept {
    return data() + kMaxSingleMacroCount;
  }

  [[nodiscard]] const SingleMacro& operator[](size_t index) const noexcept {
    return data()[index];
  }
  [[nodiscard]] SingleMacro& operator[](size_t index) {
    return slab_.GetOrCreate()[index];
  }

 private:
  util::CowPtr<Array> slab_;
};

static_assert(sizeof(MacroSkillArray) == 8);

// MACROSYSDATA: aMacroSkill, a u8 count of SINGLEMACRO
struct MacroSysData {
  MacroSkillArray macro_skill;
  uint8_t count = 0;

  [[nodiscard]] std::span<const SingleMacro> macros() const {
    return count == 0
               ? std::span<const SingleMacro>{}
               : std::span<const SingleMacro>(macro_skill.data(), count);
  }

  friend bool operator==(const MacroSysData& a, const MacroSysData& b) {
    return std::ranges::equal(a.macros(), b.macros());
  }

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

static_assert(sizeof(MacroSysData) == 16);

}  // namespace lonems::user

#endif  // LONEMS_USER_KEY_MAPPED_MACRO_SYS_MAN_H_
