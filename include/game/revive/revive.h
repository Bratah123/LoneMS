#ifndef LONEMS_GAME_REVIVE_REVIVE_H_
#define LONEMS_GAME_REVIVE_REVIVE_H_

#include <cstdint>
#include <optional>
#include <string_view>

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::revive {

// CUIBattleRevive 0x11B40C0: arg3 of CField::SendTransferFieldRequest
enum class ReviveType : uint8_t {
  // Button 1 or 7 (Cancel), and CField_Hekaton::Update's own return
  kReturn = 0,
  // Button 6 (OK) under the offer the window drew, CUIBattleRevive+468 0
  kAccept = 1,
  // Button 2000, which no AddButton of CUIRevive::OnCreate makes
  kUnknown2 = 2,
  // Button 6 after CWvsContext::OnReadyForRespawnByPoint set +26744
  kRespawnByPoint = 3,
};

// CUIRevive::OnCreate GetItemCount: the Respawn Token, one spent per revive
inline constexpr int32_t kUpgradeTombItemId = 5510000;
// CUIRevive::OnCreate GetItemCount: the Respawn Pass, which the window prefers
inline constexpr int32_t kPremiumUpgradeTombItemId = 5512000;
// CUser::OnEffect 0x14659E0 case 11 names this one with its counts
inline constexpr int32_t kSafetyCharmItemId = 5130000;

// What one death spent, until its revive
struct DeathProtection {
  // CUserLocal::OnSetBuffProtector 0x14CD9F0 -> CWvsContext+28672
  int32_t buff_protector_item_id = 0;
  // Item.wz recoveryRate of the Safety Charm the death spent, 0 for none
  int32_t recovery_rate = 0;
  // CP 124 comes once per revive window, from CUIRevive::OnCreate
  bool upgrade_tomb_shown = false;
};

// One unexpired stack in a main slot of the cash tab
struct HeldItem {
  int16_t position = 0;
  int32_t item_id = 0;
  int64_t date_expire = 0;
  // Every unexpired copy of item_id in the main slots
  int32_t count = 0;
};

// get_cashslot_item_type 0x55A1D0 type 7: 513xxxx but 5133000 and 5134000
[[nodiscard]] bool IsSafetyCharmItem(int32_t item_id);
// get_cashslot_item_type 0x55A1D0 type 111, the Buff Freezer
[[nodiscard]] bool IsBuffProtectorItem(int32_t item_id);

// The lowest cash slot holding an unexpired Safety Charm
[[nodiscard]] std::optional<HeldItem> FindSafetyCharm(
    const character::CharacterData& character, int64_t now);
// CWvsContext::IsBuffProtectorApplicable 0x16DBE10: the first in slot order
[[nodiscard]] std::optional<HeldItem> FindBuffProtector(
    const character::CharacterData& character, int64_t now);
// CUIRevive::OnCreate: the Respawn Pass before the Respawn Token
[[nodiscard]] std::optional<HeldItem> FindUpgradeTomb(
    const character::CharacterData& character, int64_t now);

// is_upgradetomb_usable_field 0x63E390 and CUIRevive::OnCreate's checks
[[nodiscard]] bool IsUpgradeTombUsableField(int32_t field_type,
                                            int32_t field_id);

struct UpgradeTombDeathCount {
  bool death_count_info_open = false;
  bool remain_life_open = false;
  int32_t remain_life_deaths = 0;
  bool out_of_lives = false;
};

[[nodiscard]] std::optional<std::string_view> FindDeathCountUpgradeTombRefusal(
    const UpgradeTombDeathCount& death_count, int32_t field_type);

}  // namespace lonems::game::revive

#endif  // LONEMS_GAME_REVIVE_REVIVE_H_
