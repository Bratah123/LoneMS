#ifndef LONEMS_USER_COMPANION_USER_FAMILIARS_H_
#define LONEMS_USER_COMPANION_USER_FAMILIARS_H_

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
#include "game/familiar/familiar.h"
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

class UserFamiliars {
 public:
  explicit UserFamiliars(User& user);
  UserFamiliars(const UserFamiliars&) = delete;
  UserFamiliars& operator=(const UserFamiliars&) = delete;
  UserFamiliars(UserFamiliars&&) = delete;
  UserFamiliars& operator=(UserFamiliars&&) = delete;
  ~UserFamiliars() = default;

  // Client CUser +0xBB30, the one summoned familiar
  [[nodiscard]] const std::optional<game::familiar::Familiar>&
  summoned_familiar() const {
    return familiar_;
  }
  [[nodiscard]] game::familiar::Familiar* mutable_summoned_familiar() {
    return familiar_ ? &*familiar_ : nullptr;
  }
  [[nodiscard]] const game::character::FamiliarRecord* FindFamiliarRecord(
      uint32_t familiar_id) const;
  // The summoned familiar when a CP 525 / 526 from it may attack, else null
  [[nodiscard]] game::familiar::Familiar* FindActiveFamiliar(
      uint8_t slot, uint32_t familiar_id, uint8_t field_key);
  // Always answered by LP 42. CP 240 and CP 527 refuse with no reply
  void OnFamiliarRegisterRequest(int16_t position, int32_t item_id,
                                 std::chrono::steady_clock::time_point now);
  void OpenBoosterPack(int16_t position);
  void RevealBoosterPack();
  void OnFamiliarSummonRequest(
      const game::familiar::FamiliarSummonRequest& request,
      std::chrono::steady_clock::time_point now);
  // LP 631 and LP 517, or LP 632
  void OnFamiliarRenameRequest(uint32_t familiar_id, std::string_view name,
                               std::chrono::steady_clock::time_point now);
  void OnFamiliarSkillRequest(
      const game::familiar::FamiliarSkillRequest& request,
      std::chrono::steady_clock::time_point now);
  // LP 513 off to the field, and effect 69 when it left tired
  void DismissFamiliar(bool escaped);
  // Dismisses it at full fatigue
  void IncFamiliarFatigue(uint32_t delta);
  // !familiar fatigue: sets the record's fatigue and sends LP 519
  [[nodiscard]] bool SetFamiliarFatigue(uint32_t familiar_id, uint32_t fatigue);
  // The heal of a familiar that is not summoned, with LP 519 when it changed
  void RefreshFamiliarFatigue(uint32_t familiar_id);
  // Field tick: expiry and the batched LP 519
  void UpdateFamiliar(std::chrono::steady_clock::time_point now);
  // Field::AddUser: moves it to the user or restores the one a move carried
  void PlaceFamiliar(std::chrono::steady_clock::time_point now);
  // Field::AddUser, after the enter packets: LP 518 to the owner
  void OnFamiliarEnteredField();
  // Ends its buffs and drops it, and the id comes back on arrival
  [[nodiscard]] uint32_t TakeFamiliarForMigration();
  [[nodiscard]] uint32_t carried_familiar_id() const {
    return carried_familiar_id_;
  }
  void set_carried_familiar_id(const uint32_t familiar_id) {
    carried_familiar_id_ = familiar_id;
  }

 private:
  User& user_;
  bool booster_pack_open_ = false;

  void RestoreCarriedFamiliar(std::chrono::steady_clock::time_point now);
  std::optional<game::familiar::Familiar> familiar_;
  uint32_t carried_familiar_id_ = 0;
  std::chrono::steady_clock::time_point last_familiar_register_;
  std::chrono::steady_clock::time_point last_familiar_summon_;
  std::chrono::steady_clock::time_point last_familiar_rename_;
  std::chrono::steady_clock::time_point last_familiar_fatigue_send_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_COMPANION_USER_FAMILIARS_H_
