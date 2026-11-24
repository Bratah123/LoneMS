#ifndef LONEMS_GAME_ITEM_ITEM_MIXER_H_
#define LONEMS_GAME_ITEM_ITEM_MIXER_H_

#include <array>
#include <cstdint>

#include "game/inventory/inventory.h"
#include "game/item/item.h"

namespace lonems::game::item {

inline constexpr int32_t kMysteryMasteryBook = 2290893;

// CItemInfo::GetMixerType 0x9611C0 reads info/type, kMasteryBook when absent
enum class MixerType : int32_t {
  kMasteryBook = 1000,
  kJewelRecipe = 1001,
  kScroll = 1002,
  kJewel = 2000,
};

// is_synergy_machine_item 0x6DA180
[[nodiscard]] constexpr bool IsSynergyMachineItem(const int32_t item_id) {
  return item_id / 100 == 20484;
}

// CUIItemMixer::CanPutItemIntoSlot 0x101FB50, the id kinds per mixer type
[[nodiscard]] constexpr bool IsJewelRecipeMixerItem(const int32_t item_id) {
  return ItemSubType(item_id) == 251;
}

[[nodiscard]] constexpr bool IsScrollMixerItem(const int32_t item_id) {
  return (ItemSubType(item_id) == 204 || ItemSubType(item_id) == 264) &&
         !IsSynergyMachineItem(item_id);
}

[[nodiscard]] constexpr bool IsJewelMixerItem(const int32_t item_id) {
  return ItemSubType(item_id) == 444;
}
inline constexpr int32_t kWeaponSpectralScrollBook = 2028158;
inline constexpr int32_t kArmorSpectralScrollBook = 2028159;
inline constexpr int32_t kAccessorySpectralScrollBook = 2028160;

// CUIItemMixer::SendMixerRequest 0x1020EF0 writes the action first
enum class MixerAction : uint32_t { kCheck = 0, kMix = 1 };

// CUIItemMixer::OnResultSuccess 0x101FFA0 enables the button on 1000
enum class MixerResult : uint32_t {
  kReady = 1000,
  kComplete = 1001,
  kInvalidItem = 2000,
  kCannotMix = 2001,
  kInventoryFull = 2002,
};

struct MixerSlot {
  inventory::InventoryType tab = inventory::InventoryType::kConsume;
  int16_t position = 0;
  bool operator==(const MixerSlot&) const = default;
};

struct MixerRequest {
  MixerAction action = MixerAction::kCheck;
  int32_t machine_position = 0;
  std::array<MixerSlot, 2> ingredients;
};

[[nodiscard]] constexpr bool IsMixerBook(const int32_t item_id) {
  return item_id == kMysteryMasteryBook ||
         (item_id >= kWeaponSpectralScrollBook &&
          item_id <= kAccessorySpectralScrollBook);
}

}  // namespace lonems::game::item

#endif
