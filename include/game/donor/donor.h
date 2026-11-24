#ifndef LONEMS_GAME_DONOR_DONOR_H_
#define LONEMS_GAME_DONOR_DONOR_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

#include "game/donor/clone_item.h"

namespace lonems::user {
class User;
}

namespace lonems::game::donor {

inline constexpr int32_t kTetrisPiece = 4030002;
inline constexpr int32_t kTesterSupportBox = 2432667;

enum class Perk : uint8_t {
  kDefense,
  kSummonTime,
  kMpCost,
  kRecoverMp,
  kRecoverHp,
  kAllStat,
  kMeso,
  kDeathExp,
  kMovement,
  kDrop,
  kRecoveryChance,
  kDamage,
  kAttack,
  kCritical,
  kIgnoreDefense,
  kBuffTime,
  kExp,
  kResistance,
  kNoCool,
  kCount,
};

enum class PurchasedSkill : uint8_t { kBless, kTeleport, kHyperBody };
inline constexpr int64_t kPurchasedSkillReceipt =
    std::numeric_limits<int64_t>::max() - 1;

struct Benefits {
  std::optional<uint8_t> purchased_skills;
  int64_t purchased_skill_expiry = 0;
  uint32_t passives = 0;
  uint8_t recovery_hits = 0;
  int64_t pet_vac_serial = 0;
  int16_t pet_vac_position = 0;
  int64_t next_piece_expiry = 0;
  bool pet_vac_migration_pending = false;
  std::chrono::steady_clock::time_point next_pet_vac_migration;
  int64_t clone_until = 0;
  uint32_t clone_id = 0;
  CloneItemState clone_item;
  std::chrono::steady_clock::time_point next_update;
  std::chrono::steady_clock::time_point next_pet_vacuum;

  [[nodiscard]] bool Has(const Perk perk) const {
    return (passives & (uint32_t{1} << std::to_underlying(perk))) != 0;
  }
};

void Refresh(user::User& user);
[[nodiscard]] std::optional<PurchasedSkill> FindPurchasedSkill(
    std::string_view key);
[[nodiscard]] bool OwnsPurchasedSkill(user::User& user, PurchasedSkill skill);
[[nodiscard]] bool HasPermanentSkill(const user::User& user,
                                     PurchasedSkill offer);
[[nodiscard]] int32_t PurchasedSkillId(PurchasedSkill offer);
// Off-root skills never reach the skill window, so the NPC places the key
[[nodiscard]] bool BindPurchasedSkill(user::User& user, PurchasedSkill offer,
                                      size_t key);
[[nodiscard]] bool PetVacIsActive(const user::User& user, int64_t unix_now);
[[nodiscard]] int64_t PetVacExpiry(const user::User& user);
[[nodiscard]] bool BuyPetVac(user::User& user, int32_t price, int32_t minutes,
                             bool vote_points);
void TogglePetVac(user::User& user, int16_t position);
void UpdatePetVacInventory(user::User& user, bool piece_changed);
void Update(user::User& user, int64_t unix_now,
            std::chrono::steady_clock::time_point now);
void RecoverOnAttack(user::User& user, size_t lines);
[[nodiscard]] int32_t CloneDamageRate(const user::User& user);
[[nodiscard]] int32_t ItemDropBonus(const user::User& user);

}  // namespace lonems::game::donor

#endif
