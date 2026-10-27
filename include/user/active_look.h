#ifndef LONEMS_USER_ACTIVE_LOOK_H_
#define LONEMS_USER_ACTIVE_LOOK_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "game/character/character_data.h"

namespace lonems::user {

// CUserLocal::SetActiveNickItemForFirstLocalUserLoading 0x14ABD90 QR 7290
inline constexpr uint16_t kActiveNickItemQuestId = 7290;
// CUserLocal_UpdateDamageSkin 0x14ABE70 atoi(QR 7291) is the damage skin
inline constexpr uint16_t kDamageSkinQuestId = 7291;
// sub_14B4690 atoi(QR 7292) is the customize effect item on first load
inline constexpr uint16_t kCustomizeEffectQuestId = 7292;
// CWvsContext::SendActiveCustomizeEffect 0x16E3980 reads QuestEx 14243
inline constexpr uint16_t kHalloweenEffectQuestId = 14243;
// CWvsContext::SendActiveCustomizeEffect 0x16E3980 QuestEx 14243 key
inline constexpr std::string_view kHalloweenEffectKey = "effect";
// CWvsContext::SendActiveCustomizeEffect 0x16E3980 uses "0000" when short
inline constexpr std::string_view kDefaultHalloweenEffect = "0000";
// CWvsContext::SendActiveCustomizeEffect 0x16E3980 needs 4 or more chars
inline constexpr size_t kHalloweenEffectMinLength = 4;
// CUser::SetCustomizeEffect 0x141F560 parses the effect only for 3110000
inline constexpr int32_t kHalloweenCustomizeEffectItem = 3110000;
// is_nick_item 0x6DA0D0: item id / 10000 == 370
inline constexpr int32_t kNickItemCategory = 370;
// CWvsContext::SendActiveCustomizeEffect 0x16E3980 needs id / 10000 == 311
inline constexpr int32_t kCustomizeEffectItemCategory = 311;
// CUserLocal::CheckHavingNickItem 0x1499790 bag slot is 101 + bag * 100
inline constexpr int32_t kNickItemBagPositionBase = 101;
// CUserLocal::CheckHavingNickItem 0x1499790 bag stride in the position
inline constexpr int32_t kNickItemBagPositionStride = 100;
// SendActiveNickItemChange 0x16FFFC0, SendActiveDamageSkinCheck 0x16DAE4D
inline constexpr std::chrono::milliseconds kActiveLookChangeInterval{2000};

// kThrottled is dropped without a log, so a flood cannot fill the log
enum class ActiveLookChange : uint8_t {
  kRejected,
  kThrottled,
  kUnchanged,
  kChanged,
};

struct CustomizeEffect {
  int32_t item_id = 0;
  std::string_view effect;
};

[[nodiscard]] bool IsNickItem(int32_t item_id);
[[nodiscard]] bool IsCustomizeEffectItem(int32_t item_id);

// CUser+44488, restored from QR 7290 on first load
[[nodiscard]] int32_t GetActiveNickItem(
    const game::character::CharacterData& character);
// CUserLocal_UpdateDamageSkin 0x14ABE70: BasicEff skin if set, else QR 7291
[[nodiscard]] int32_t GetDamageSkin(
    const game::character::CharacterData& character);
// CUser+47400 item from QR 7292 and the CUser+47404 effect string
[[nodiscard]] CustomizeEffect GetCustomizeEffect(
    const game::character::CharacterData& character);

// CUserLocal::CheckHavingNickItem 0x1499790: kInstall slot or a bag slot
[[nodiscard]] bool HasNickItemAt(
    const game::character::CharacterData& character, int32_t item_id,
    int32_t position);
// CUserLocal::CheckHavingCustomizeEffectItem 0x149D730: kInstall slot only
[[nodiscard]] bool HasCustomizeEffectItemAt(
    const game::character::CharacterData& character, int32_t item_id,
    int32_t position);

}  // namespace lonems::user

#endif  // LONEMS_USER_ACTIVE_LOOK_H_
