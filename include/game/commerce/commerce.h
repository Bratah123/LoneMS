#ifndef LONEMS_GAME_COMMERCE_COMMERCE_H_
#define LONEMS_GAME_COMMERCE_COMMERCE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/constants/instance/commerce_constants.h"
#include "wz/commerce_info.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {
class FieldManager;
}  // namespace lonems::game::field

namespace lonems::game::commerce {

// CommerceInfo::GetLicenseUnlockState 0x619CF0
enum class LicenseUnlockState : uint8_t {
  kNoData = 0,
  kLocked = 1,
  kAvailable = 2,
  kPurchasable = 3,
};

// CUICommerce_SendShipmentRequest 0x11C6AE0 / CP 923 mode
enum class CommerciWarpRequest : uint8_t {
  kVesselUpgrade = 0,
  kShipment = 1,
  kLicense = 4,
  kTutorial = 8,
};

// The margin a destination's item adv does not override
inline constexpr int32_t kDefaultGoodsMarginPercent = 10;

struct ShipmentLine {
  int32_t item_id = 0;
  int32_t count = 0;
};

// CP 923 mode 1 after the mode byte
struct ShipmentRequest {
  bool tutorial = false;
  uint8_t destination = 0;
  std::array<ShipmentLine, constants::kMaxShipmentRows> lines{};
  size_t line_count = 0;

  [[nodiscard]] std::span<const ShipmentLine> rows() const {
    return std::span(lines).first(line_count);
  }
};

struct CargoLine {
  int32_t item_id = 0;
  int32_t count = 0;
  wz::CommerceGoodsType type = wz::CommerceGoodsType::kNormal;
  // Denaros a unit costs, or what a rare unit delivers for
  int32_t unit_price = 0;
};

// A validated shipment, frozen on the run at departure
struct Cargo {
  std::array<CargoLine, constants::kMaxShipmentRows> lines{};
  size_t line_count = 0;

  [[nodiscard]] std::span<const CargoLine> rows() const {
    return std::span(lines).first(line_count);
  }
  [[nodiscard]] int32_t Units() const;
  // Rare cargo costs no Denaros
  [[nodiscard]] int64_t Principal() const;
};

// The VesselUI enhancements in Install 20049-20051 when the voyage departs
struct ShipLoadout {
  int32_t power_up = 0;
  int32_t cooltime_down = 0;
  int32_t attack_count_up = 0;
  std::array<int32_t, 3> gear_item_ids{};
};

struct VoyagePayout {
  uint32_t principal = 0;
  uint32_t earned = 0;
  uint32_t time_bonus = 0;

  [[nodiscard]] uint32_t total() const {
    return principal + earned + time_bonus;
  }
};

enum class VoyageOutcomeKind : uint8_t {
  kCompleted,
  kFailed,
};

struct VoyagePrizeItem {
  int32_t item_id = 0;
  int32_t quantity = 0;
};

// What one participant is owed when a voyage ends
struct VoyageOutcome {
  VoyageOutcomeKind kind = VoyageOutcomeKind::kFailed;
  uint8_t destination = 0;
  // A solo completion counts toward the destination's license
  bool solo = true;
  uint32_t denaro_due = 0;
  int64_t meso_due = 0;
  int64_t character_exp_due = 0;
  int32_t vessel_exp = 0;
  std::span<const VoyagePrizeItem> items;
};

enum class CommerceRefusal : uint8_t {
  kWrongPlace,
  kNoVessel,
  kBusy,
  kInventoryFull,
  kReceiptPending,
  kNothingToClaim,
  kVoyageUnderway,
  kNotInVoyage,
  kNotLeader,
  kPartySize,
  kPartyMember,
  kNoLicense,
  kNoStartsLeft,
  kUnavailable,
  kMesoFull,
};
[[nodiscard]] std::string_view CommerceRefusalMessage(CommerceRefusal refusal);

[[nodiscard]] LicenseUnlockState GetLicenseUnlockState(
    const character::CharacterData& character, uint8_t destination);
// Commerce_GetVoyageCount 0x6188A0, 0 without a license record
[[nodiscard]] uint32_t GetVoyageCount(const character::CharacterData& character,
                                      uint8_t destination);
// Commerce_GetDenaroCount 0x619570
[[nodiscard]] int32_t GetDenaroCount(const character::CharacterData& character);
[[nodiscard]] ShipLoadout ReadShipLoadout(
    const character::CharacterData& character);
// The cargo a vessel of this rank and level carries, 0 for a bad level
[[nodiscard]] int32_t GetCargoCapacity(const character::VoyageVessel& vessel);

// Integer percent of the nominal time cleared waves saved
[[nodiscard]] int32_t ShortenedPercent(int64_t shortened_ms,
                                       int64_t nominal_ms);
// The largest time adv bonus whose percent the voyage reached
[[nodiscard]] int32_t GetTimeBonus(const wz::CommerceLocal& local,
                                   int32_t shortened_percent);
// Sums every line's margin in hundredths and floors once, then adds the bonus
[[nodiscard]] VoyagePayout ComputeVoyagePayout(const wz::CommerceLocal& local,
                                               const Cargo& cargo,
                                               int32_t shortened_percent);
// Excess EXP past a level is discarded, and level 10 keeps no EXP
void GainVesselExp(character::VoyageVessel& vessel,
                   const wz::CommerceVessel& data, int64_t exp);

// Gives the first vessel, refreshes the trade day and opens UI 189
[[nodiscard]] std::optional<CommerceRefusal> OpenCommerce(user::User& user);
[[nodiscard]] std::optional<CommerceRefusal> OpenVessel(user::User& user);
// Refills energy and zeroes the daily goods and starts on a new Pacific day
void ApplyTradeDayReset(user::User& user, int64_t now_ms);
// At field entry outside a voyage: an underway receipt with no run refunds
void RecoverStaleSettlement(user::User& user);

void OnVesselUpgradeRequest(user::User& user);
void OnShipmentRequest(field::FieldManager& manager, user::User& user,
                       const ShipmentRequest& request);
void OnLicenseRequest(user::User& user, uint8_t destination);
void OnTutorialRequest(user::User& user, int32_t quest_id, int32_t step);

[[nodiscard]] std::optional<CommerceRefusal> ClaimVoyage(user::User& user);
// Records the outcome as the receipt. Returns the destination's voyage count
uint32_t SettleVoyage(user::User& user, const VoyageOutcome& outcome);
[[nodiscard]] bool HasOpenSettlement(const user::User& user);

[[nodiscard]] std::optional<CommerceRefusal> CheckMerchantUnionMember(
    const user::User& user, int64_t now_ms);
void CountMerchantUnionStart(user::User& user, int64_t now_ms);
[[nodiscard]] int32_t MerchantUnionStartsLeft(const user::User& user,
                                              int64_t now_ms);

}  // namespace lonems::game::commerce

#endif  // LONEMS_GAME_COMMERCE_COMMERCE_H_
