#ifndef LONEMS_USER_STAT_USER_INNER_ABILITY_H_
#define LONEMS_USER_STAT_USER_INNER_ABILITY_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_records.h"
#include "game/character/core_aura/core_aura.h"
#include "game/inventory/inventory.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

class UserInnerAbility {
 public:
  explicit UserInnerAbility(User& user);
  UserInnerAbility(const UserInnerAbility&) = delete;
  UserInnerAbility& operator=(const UserInnerAbility&) = delete;
  UserInnerAbility(UserInnerAbility&&) = delete;
  UserInnerAbility& operator=(UserInnerAbility&&) = delete;
  ~UserInnerAbility() = default;
  // Stops at 0 and int32 max, LP 224. A gain may raise the Honor Level
  [[nodiscard]] bool IncHonorExp(int32_t delta);
  // A mob kill's Honor EXP for its last hitter
  void GainMobHonorExp(int32_t mob_level, bool boss);
  // PlanCoreAuraRefresh, LP 351 when send and something changed
  void RefreshCoreAura(bool send);
  // CP 466 / 467 / 468 with the u32 slot, every path answered with LP 351
  void OnJettCoreRequest(game::character::JettCoreRequest kind, uint32_t slot);
  // Stores the aura and rebuilds the stats, LP 351 when send
  void SetCoreAura(const game::character::CoreAura& aura, bool send);
  // An Ability Circulator from the Use tab, LP 42 then LP 222
  void OnCharacterPotentialItemUse(int32_t item_id, int32_t position);
  // A Miracle Circulator from the Cash tab, LP 42 then LP 222
  void OnMiracleCirculatorUse(int16_t position, int32_t item_id);
  // An Honor EXP reset, LP 224 then LP 222, or the LP 222 unlock
  void OnCharacterPotentialUiUse(int32_t rank_lock,
                                 std::span<const int32_t> locked_positions);
  // The next inner ability line, as quests 12394 to 12396 give. False at 3
  [[nodiscard]] bool UnlockCharacterPotentialLine();
  // One line as given, false for a gap in the keys or a skill not in the pool
  [[nodiscard]] bool SetCharacterPotentialLine(
      const game::character::CharacterPotentialSkill& line);
  void ClearCharacterPotentialLines();

 private:
  User& user_;
  // Why an inner ability reset is refused: no field, dead, no valid lines
  [[nodiscard]] std::optional<std::string_view> CheckCharacterPotentialRequest()
      const;
  // A circulator from tab: the client's grade gate, the item, the roll
  void UseCirculatorItem(game::inventory::InventoryType tab, int16_t position,
                         int32_t item_id);
  // Writes the lines, one LP 222 each with the passive update on the last
  void ApplyCharacterPotentialLines(
      std::span<const game::character::CharacterPotentialSkill> lines,
      bool excl_unlock);
  // The Honor Level's Circulators, LP 230, or QR 3995 when the Use tab is full
  void GiveHonorLevelCirculators(int32_t count);
};

}  // namespace lonems::user

#endif  // LONEMS_USER_STAT_USER_INNER_ABILITY_H_
