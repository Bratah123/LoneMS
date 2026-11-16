#ifndef LONEMS_USER_KEY_MAPPED_FUNC_KEY_MAPPED_MAN_H_
#define LONEMS_USER_KEY_MAPPED_FUNC_KEY_MAPPED_MAN_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>

#include "net/packet.h"

namespace lonems::user {

// SHORTCUT_NO: the keys of CFuncKeyMappedMan m_aFuncKeyMapped
inline constexpr size_t kShortcutNo = 89;

// CFuncKeyMappedMan::CFuncKeyMappedMan 0x8BA830: Beast Tamer layouts at +1140
inline constexpr size_t kBeastTamerFuncKeyLayoutCount = 5;
// ApplyBeastTamerLayout 0x8BB1B0 +219: Critter Select's key if unmapped
inline constexpr size_t kCritterSelectKey = 42;

// CLogin m_nKeySettingType picks a default layout. Any other value is basic
enum class KeySettingType : int32_t {
  kBasic = 0,
  kSecondary = 1,
};

[[nodiscard]] KeySettingType ToKeySettingType(int32_t value);

// FUNCKEY_MAPPED nType. Descriptive names, the KMST PDB has no enum
enum class FuncKeyType : uint8_t {
  kNone = 0,
  kSkill = 1,
  kConsumeItem = 2,
  kUnknownItem3 = 3,
  kMenu = 4,
  kAction = 5,
  kEmotion = 6,
  kUnknownItem7 = 7,
  kMacro = 8,
};

// FUNCKEY_MAPPED: nType and nID, five packed bytes
struct FuncKeyMapped {
  FuncKeyType type = FuncKeyType::kNone;
  int32_t id = 0;

  friend bool operator==(const FuncKeyMapped&, const FuncKeyMapped&) = default;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

[[nodiscard]] bool IsKnownFuncKeyType(uint8_t type);

using FuncKeyMap = std::array<FuncKeyMapped, kShortcutNo>;

// CFuncKeyMappedMan::DefaultFuncKeyMap 0x8BA790, the table at 0x1DFF2E8
[[nodiscard]] const FuncKeyMap& DefaultFuncKeyMap(KeySettingType type);

// CFuncKeyMappedMan::OnInit 0x8BB230 u8. Nonzero loads the client default
enum class FuncKeyMappedInitType : uint8_t {
  kMapped = 0,
  kDefault = 1,
};

// CP 346 first u32 (SaveFuncKeyMap, ChangePetConsume*ItemID)
enum class FuncKeyMappedModifiedType : int32_t {
  kFuncKeyMapped = 0,
  kPetConsumeItem = 1,
  kPetConsumeMpItem = 2,
  kPetConsumeAllCureItem = 3,
};

// The five Beast Tamer layouts, allocated only once one is written
class BeastTamerFuncKeyLayouts {
 public:
  using Layouts = std::array<FuncKeyMap, kBeastTamerFuncKeyLayoutCount>;

  BeastTamerFuncKeyLayouts() = default;
  BeastTamerFuncKeyLayouts(const BeastTamerFuncKeyLayouts& other);
  BeastTamerFuncKeyLayouts& operator=(const BeastTamerFuncKeyLayouts& other);
  BeastTamerFuncKeyLayouts(BeastTamerFuncKeyLayouts&&) noexcept = default;
  BeastTamerFuncKeyLayouts& operator=(BeastTamerFuncKeyLayouts&&) noexcept =
      default;
  ~BeastTamerFuncKeyLayouts() = default;

  [[nodiscard]] bool allocated() const { return layouts_ != nullptr; }
  // An unallocated layout reads as empty keys
  [[nodiscard]] const FuncKeyMap& operator[](size_t layout) const;
  [[nodiscard]] FuncKeyMap& operator[](size_t layout);
  void Fill(const FuncKeyMap& map);
  void Release() { layouts_.reset(); }

  friend bool operator==(const BeastTamerFuncKeyLayouts& left,
                         const BeastTamerFuncKeyLayouts& right);

 private:
  Layouts& Allocate();

  std::unique_ptr<Layouts> layouts_;
};

// CFuncKeyMappedMan: the key map and the pet potion items of one character
struct FuncKeyMappedMan {
  FuncKeyMap func_key_mapped{};
  BeastTamerFuncKeyLayouts beast_tamer_func_key_mapped;
  int32_t pet_consume_item_id = 0;
  int32_t pet_consume_mp_item_id = 0;
  int32_t pet_consume_all_cure_item_id = 0;

  // CFuncKeyMappedMan::CFuncKeyMappedMan 0x8BA830: Beast Tamer layouts default
  [[nodiscard]] static FuncKeyMappedMan Default(KeySettingType type);

  // CFuncKeyMappedMan::OnInit 0x8BB230 after the u8. Beast Tamers read 5
  void EncodeFuncKeyMapped(net::OutPacket& packet, bool beast_tamer) const;

  // SaveFuncKeyMap 0x8BAE50, one key. A Beast Tamer names its mode's layout
  void SetFuncKeyMapped(size_t key, const FuncKeyMapped& mapped,
                        std::optional<size_t> beast_tamer_layout);
  // 0x8BB1B0: the active map becomes the layout, then Critter Select's key
  void ApplyBeastTamerLayout(size_t layout);
  // The creation default: Critter Select on its key in every map
  void MapCritterSelect();
  // CFuncKeyMappedMan::ChangePetConsume*ItemID 0x8BAAA0, 0x8BAB40, 0x8BABE0
  [[nodiscard]] bool SetPetConsumeItemId(FuncKeyMappedModifiedType type,
                                         int32_t item_id);

  friend bool operator==(const FuncKeyMappedMan&,
                         const FuncKeyMappedMan&) = default;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_KEY_MAPPED_FUNC_KEY_MAPPED_MAN_H_
