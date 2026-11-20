#ifndef LONEMS_GAME_FIELD_VOYAGE_VOYAGE_H_
#define LONEMS_GAME_FIELD_VOYAGE_VOYAGE_H_

#include <cstdint>
#include <optional>
#include <string_view>

#include "game/commerce/commerce.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

class FieldInstance;
class FieldManager;

// CVoyageField_SendCommerciOutRequest0 0x84B980 and its siblings: CP 808
enum class CommerciOutRequest : uint8_t {
  kReady = 0,
  kWaveTimeout = 1,
  kCashShop = 2,
  kDismiss = 3,
};

struct SoloVoyageDeparture {
  uint8_t destination = 0;
  commerce::Cargo cargo;
  commerce::ShipLoadout loadout;
  uint8_t vessel_rank = 0;
  uint32_t paid_principal = 0;
};

// What the voyage skills 80011001-80011003 read in a voyage field
struct VoyageSkillContext {
  int32_t field_type = 0;
  int32_t action_bar = 0;
  int32_t skill_level = 0;
  int32_t vessel_pad = 0;
  int32_t power_up = 0;
  int32_t target_up = 0;
  int32_t cooltime_down = 0;
};

// The private sea of one solo voyage, nothing charged yet. Null on failure
[[nodiscard]] FieldInstance* CreateSoloVoyage(
    FieldManager& manager, const user::User& user,
    const SoloVoyageDeparture& departure);
// Warps the user aboard. False closes the instance and nothing ran
[[nodiscard]] bool BoardSoloVoyage(FieldManager& manager, user::User& user,
                                   FieldInstance& instance);
// The leader's party of three sails a random Merchant Union route
[[nodiscard]] std::optional<commerce::CommerceRefusal> StartMerchantUnionVoyage(
    FieldManager& manager, user::User& leader);

void OnCommerciOutRequest(user::User& user, CommerciOutRequest request);
// False when the bar is not the one the user was given
bool OnVoyageActionBarExit(user::User& user, int32_t action_bar);
// Tepes on deck: the same confirmed retreat
bool RetreatVoyage(user::User& user);

[[nodiscard]] bool IsInVoyage(const user::User& user);
[[nodiscard]] std::optional<VoyageSkillContext> GetVoyageSkillContext(
    const user::User& user);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_VOYAGE_VOYAGE_H_
