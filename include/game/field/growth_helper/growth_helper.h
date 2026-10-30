#ifndef LONEMS_GAME_FIELD_GROWTH_HELPER_GROWTH_HELPER_H_
#define LONEMS_GAME_FIELD_GROWTH_HELPER_GROWTH_HELPER_H_

#include <cstdint>

namespace lonems::game::field {
    /*
     * Maple Guide
     */

// CUIGrowthHelper::TryFieldTransfer 0xF98A50 sends u16 0 then the field id
inline constexpr uint16_t kGrowthHelperFieldTransfer = 0;

// Whether Etc.wz GrowHelp.img lists the field as a field or nfield target
[[nodiscard]] bool IsGrowthHelperField(int32_t field_id);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_GROWTH_HELPER_GROWTH_HELPER_H_
