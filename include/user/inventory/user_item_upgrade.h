#ifndef LONEMS_USER_INVENTORY_USER_ITEM_UPGRADE_H_
#define LONEMS_USER_INVENTORY_USER_ITEM_UPGRADE_H_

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

#include "game/constants/item/enchant_constants.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "game/item/nebulite.h"
#include "game/item/potential.h"
#include "game/item/soul_weapon.h"
#include "game/item/zero_weapon.h"
#include "user/user.h"
#include "util/rng.h"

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

struct VegaEnhanceQuote {
  int64_t meso = 0;
  int32_t cash = 0;
  int32_t success = 0;
  int32_t destroy_on_failure = 0;
  uint8_t stars = 0;
  bool downgrade = false;
  bool fever_available = false;
};

// A Theme Park Owner roll: the cube's family, the equip and what it costs
struct NpcCubeRequest {
  int32_t cube_id = 0;
  int32_t equip_position = 0;
  int64_t equip_sn = 0;
  // Use a carried cube, refused when the player has none or got one since
  bool carried = false;
  int32_t maple_points = 0;
};

struct SecondaryTransferEquip {
  int16_t position = 0;
  int32_t item_id = 0;
  int64_t sn = 0;
  game::item::ItemSlotEquip equip;
};

struct TargetStoneShield {
  int16_t position = 0;
  int64_t sn = 0;
};

struct StoneShieldTransferQuote {
  SecondaryTransferEquip secondary;
  std::optional<SecondaryTransferEquip> shield;
  int32_t price = 0;
};

class UserItemUpgrade {
 public:
  explicit UserItemUpgrade(User& user);
  UserItemUpgrade(const UserItemUpgrade&) = delete;
  UserItemUpgrade& operator=(const UserItemUpgrade&) = delete;
  UserItemUpgrade(UserItemUpgrade&&) = delete;
  UserItemUpgrade& operator=(UserItemUpgrade&&) = delete;
  ~UserItemUpgrade() = default;
  // The worn growth items' share of exp, LP 42 for every item it changed
  void GainEquipExp(int64_t exp, util::Rng& rng);
  // Hirrel: one paid level of the worn Codex at the quoted level and cost
  [[nodiscard]] std::expected<int32_t, std::string_view> UpgradeInverseCodex(
      int32_t level, int32_t cost);

  // Always answered by LP 42 and LP 445
  void OnUpgradeItemUseRequest(const game::item::UpgradeItemUseRequest& request,
                               std::chrono::steady_clock::time_point now);
  void OnPamsSongDialogResult(bool accept);
  void OnAdvancedPotentialUse(int16_t cash_position, int32_t equip_position,
                              std::chrono::steady_clock::time_point now);
  [[nodiscard]] std::string_view UseVegaScroll(
      const game::item::UpgradeItemUseRequest& request, int32_t spell_id);
  [[nodiscard]] std::optional<VegaEnhanceQuote> QuoteVegaEnhance(
      const game::item::UpgradeTarget& target, int32_t scroll_id,
      bool fever) const;
  [[nodiscard]] std::string_view VegaEnhance(
      const game::item::UpgradeItemUseRequest& request, bool fever,
      int32_t quoted_stars, int64_t quoted_meso, int32_t quoted_cash);
  // CP 202 and the CP 172 assists: sets the nAttribute bit, LP 42
  void OnUpgradeAssistItemUseRequest(
      const game::item::UpgradeItemUseRequest& request, bool cash,
      std::chrono::steady_clock::time_point now);
  // A cash Innocence, answered like CP 201
  void OnCashInnocentItemUseRequest(
      const game::item::UpgradeItemUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // Always answered by LP 42 and LP 445
  void OnHyperUpgradeItemUseRequest(
      const game::item::UpgradeItemUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // A rebirth flame: always answered by LP 42 and LP 445
  void OnExItemUpgradeItemUseRequest(
      const game::item::UpgradeItemUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // CP 204 to 212 families the server does not roll yet: refused, unlocked
  void RefuseUpgradeItemUse(const game::item::UpgradeItemUseRequest& request,
                            std::string_view why);
  // CP 207 / 208: a potential or bonus potential scroll, LP 42 and LP 445
  void OnItemOptionUpgradeItemUseRequest(
      const game::item::UpgradeItemUseRequest& request, bool additional,
      std::chrono::steady_clock::time_point now);
  // CP 172 cube and stamp types, always answered by LP 42
  void OnCubeItemUseRequest(int16_t cube_position, int32_t cube_id,
                            int32_t equip_position,
                            std::chrono::steady_clock::time_point now);
  // A Use tab cube, LP 42 and LP 450
  void OnFreeCubeItemUseRequest(int16_t cube_position, int16_t equip_position,
                                std::chrono::steady_clock::time_point now);
  void OnItemSlotExtendItemUseRequest(
      int16_t stamp_position, int16_t equip_position, bool additional,
      std::chrono::steady_clock::time_point now);
  // A glass, or Insight for kInsightReleaseSlot. LP 42 and LP 449
  void OnItemReleaseRequest(int16_t glass_position, int16_t equip_position,
                            std::chrono::steady_clock::time_point now);
  // The meso reveal fee of the cube on the equip, or why it cannot roll there
  [[nodiscard]] std::expected<int64_t, std::string_view> QuoteNpcCube(
      int32_t cube_id, int32_t equip_position, int64_t equip_sn) const;
  // The usable cubes of that id the player carries
  [[nodiscard]] int32_t CountCarriedCubes(int32_t cube_id) const;
  // Rolls and applies one cube without the client's cube windows
  [[nodiscard]] std::expected<game::item::ItemSlotEquip, std::string_view>
  UseNpcCube(const NpcCubeRequest& request);
  // Sells one Stone Shield for Maple Points, returning its new Equip slot
  [[nodiscard]] std::expected<int16_t, std::string_view> BuyStoneShield();
  [[nodiscard]] std::vector<SecondaryTransferEquip> ListTransferableSecondaries(
      bool require_potential) const;
  [[nodiscard]] std::vector<SecondaryTransferEquip>
  ListTransferableStoneShields() const;
  [[nodiscard]] std::vector<SecondaryTransferEquip> ListEmptyStoneShields()
      const;
  [[nodiscard]] std::expected<StoneShieldTransferQuote, std::string_view>
  QuoteSecondaryToStoneShield(
      int16_t secondary_position, int64_t secondary_sn,
      std::optional<TargetStoneShield> target_shield = std::nullopt) const;
  [[nodiscard]] std::expected<int16_t, std::string_view>
  TransferSecondaryToStoneShield(
      int16_t secondary_position, int64_t secondary_sn,
      std::optional<TargetStoneShield> target_shield = std::nullopt);
  [[nodiscard]] std::expected<StoneShieldTransferQuote, std::string_view>
  QuoteStoneShieldToSecondary(int16_t shield_position, int64_t shield_sn,
                              int16_t secondary_position,
                              int64_t secondary_sn) const;
  [[nodiscard]] std::expected<void, std::string_view>
  TransferStoneShieldToSecondary(int16_t shield_position, int64_t shield_sn,
                                 int16_t secondary_position,
                                 int64_t secondary_sn);
  // Not exclusive: applies or drops the pending Black or Memory result
  void OnMemorialCubeOptionRequest(uint16_t choice, uint64_t token);
  [[nodiscard]] bool ShowReturnEffect();
  void OnReturnEffectResponse(bool restore);
  // LP 1196 mode 0 or 1, or mode 3 refused
  void OnGoldHammerRequest(int16_t hammer_position, int32_t hammer_id,
                           int16_t equip_position,
                           std::chrono::steady_clock::time_point now);
  // CP 848 after the gauge: LP 1196 mode 2 with the stored roll
  void OnGoldHammerComplete();
  // Sends LP 1233 mode 162, or mode 164 refused
  void OnViciousHammerUseRequest(int16_t hammer_position, int32_t hammer_id,
                                 int16_t equip_position,
                                 std::chrono::steady_clock::time_point now);
  // CP 849 after the gauge: LP 1233 mode 163 with the stored roll
  void OnViciousHammerComplete();
  // LP 42 for the creator used, then LP 1223, refusals included
  void OnSocketCreateRequest(int16_t creator_position, int32_t creator_id,
                             int32_t equip_position,
                             std::chrono::steady_clock::time_point now);
  // CP 170 after the creator's gauge: LP 1223 with the stored roll
  void OnSocketCreateResultAck();
  // LP 42 with the unlock on every path, LP 458
  void OnNebuliteMountRequest(int16_t nebulite_position, int32_t nebulite_id,
                              int32_t equip_position, uint32_t socket,
                              std::chrono::steady_clock::time_point now);
  // LP 42 with the unlock on every path, LP 458
  void OnAlienCubeUse(int16_t cube_position, int32_t nebulite_position,
                      std::chrono::steady_clock::time_point now);
  // LP 42 with the unlock on every path, LP 458
  void OnNebuliteDiffuserUse(int16_t diffuser_position, int32_t equip_position,
                             uint32_t socket,
                             std::chrono::steady_clock::time_point now);
  // Not exclusive: LP 459 on every path, LP 460 on success
  void OnNebuliteFusionRequest(const game::item::NebuliteFusionRequest& request,
                               std::chrono::steady_clock::time_point now);
  // A Nebulite Box roll on the field's RNG, 0 outside a field
  [[nodiscard]] int32_t RollNebuliteBox();
  // An exclusive LP 42 on every path, LP 447 once rolled
  void OnItemSkillSocketUpgradeItemUseRequest(
      const game::item::UpgradeItemUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // An exclusive LP 42 on every path, LP 448 once applied
  void OnItemSkillOptionUpgradeItemUseRequest(
      const game::item::UpgradeItemUseRequest& request,
      std::chrono::steady_clock::time_point now);
  // CTS FullSoulMP set or reset, then an exclusive LP 44
  void OnWeaponTempItemOptionRequest(bool on,
                                     std::chrono::steady_clock::time_point now);
  // LP 480 to the field, the requester included
  void OnSoulEffectRequest(bool on, std::chrono::steady_clock::time_point now);
  // LP 303 with the page's bits on every path
  void OnChangeSoulCollectionRequest(int32_t page, int32_t position,
                                     int64_t serial,
                                     std::chrono::steady_clock::time_point now);
  // QuestEx 26467 for a complete page, LP 304 on every path
  void OnSelectSoulSkillUpRequest(int32_t page,
                                  std::chrono::steady_clock::time_point now);
  // The worn Soul Weapon's gauge, capped at its soulMax, with CTS SoulMP
  void GainSoulMp(int32_t amount);
  // Sets the gauge. False with no Soul Weapon worn
  bool SetSoulMp(int32_t value);
  // CTS SoulMP and FullSoulMP from the gauge and the worn Soul Weapon
  void SyncSoulWeapon();
  [[nodiscard]] const game::item::WornSoulWeapon& worn_soul_weapon() const {
    return worn_soul_weapon_;
  }
  // CP 214 0x32 / 0x33: the Spell Trace tiers and the fever flag
  void OnScrollUpgradeDisplayRequest(int32_t equip_position);
  void OnScrollUpgradeRefreshRequest();
  // CP 214 0: always answered by LP 319 100 or 104
  void OnScrollUpgradeRequest(int16_t equip_position, uint32_t index,
                              std::chrono::steady_clock::time_point now);
  // CP 214 0x34 / 0x35: the Star Force odds and a mini game seed
  void OnHyperUpgradeDisplayRequest(int32_t equip_position);
  void OnMiniGameDisplayRequest();
  // CP 214 1: always answered by LP 319 101 or 104
  void OnHyperUpgradeRequest(int16_t equip_position,
                             std::optional<uint32_t> proof,
                             std::chrono::steady_clock::time_point now);
  // CP 214 2: always answered by LP 319 103 or 104
  void OnTransmissionRequest(int16_t item_position, int16_t trace_position,
                             std::chrono::steady_clock::time_point now);
  // LP 319/104, which clears the window's request lock
  void RefuseEquipmentEnchant(std::string_view request, std::string_view why);
  // CP 536 after the window's 1 s gauge: LP 1199 sends the selected item
  void OnEgoEquipGaugeComplete(std::chrono::steady_clock::time_point now);
  // CP 537 after the cost dialog: Change Potential on both weapons, LP 1202
  void OnEgoEquipCreateUpgradeItem(uint32_t index,
                                   std::chrono::steady_clock::time_point now);
  // LP 1200 for the cost slot
  void OnEgoEquipCostRequest(uint32_t index, bool confirm);
  // LP 1201 for the item dropped on the window
  void OnEgoEquipCheckUpgradeItem(game::inventory::InventoryType tab,
                                  int16_t position, uint32_t visible_index);
  // The worn Zero weapon tier, -1 without the pair
  [[nodiscard]] int32_t GetZeroWeaponTier() const;
  // Both weapons to the next tier when the level allows, in one LP 42
  [[nodiscard]] bool UpgradeZeroWeapon(bool keep_upgrades);
  // Both weapons replaced by fresh items of the tier
  [[nodiscard]] bool SetZeroWeaponTier(int32_t tier);
  // The gates every upgrade request passes first, nullopt when it may go on
  [[nodiscard]] std::optional<std::string_view> CheckUpgradeRequest(
      std::chrono::steady_clock::time_point now);
  // CheckUpgradeRequest without the packet rate limit, for a paced NPC dialog
  [[nodiscard]] std::optional<std::string_view> CheckUpgradeState() const;
  // One LP 42: the scroll used (when given) and the equip replaced or removed
  void ApplyEquipUpgrade(const game::inventory::InventoryChange& scroll_use,
                         int16_t equip_position,
                         const game::item::ItemSlotEquip* updated, bool excl,
                         bool keep_return_effect = false);
  // The equip and its template, or why the position holds none
  [[nodiscard]] std::expected<game::item::UpgradeTarget, std::string_view>
  FindUpgradeTarget(int32_t position) const;
  // Drops the held Black or Memory result, LP 257 cleared when send
  void ClearMemorialCube(bool send);
  void SpendSoulMp(int32_t amount);
  // The gauge back to 0 on a weapon change or a Giant Potion
  void ResetSoulMp();

  [[nodiscard]] game::item::WornSoulWeapon& mutable_worn_soul_weapon() {
    return worn_soul_weapon_;
  }

 private:
  User& user_;
  std::optional<int16_t> return_effect_position_;
  [[nodiscard]] bool PrepareReturnEffect(const game::item::ItemSlotEquip& equip,
                                         int32_t scroll_id);
  void ClearReturnEffect();
  // CUser::OnEffect 20 to the user, the field sees it through LP 550
  void ShowItemLevelUpEffect();
  [[nodiscard]] game::item::UpgradeRates GetUpgradeRates() const;
  // LP 445 to the field, the user included. A refusal goes to the user only
  void ShowItemUpgradeEffect(const game::item::UpgradeItemUseRequest& request,
                             int32_t equip_id,
                             game::constants::ItemUpgradeResult result,
                             bool offer_pams_song = false);
  [[nodiscard]] bool PreparePamsSong(int16_t equip_position);
  // CP 201 or a cash Innocence: the scroll in tab, then LP 42 and LP 445
  void UseUpgradeScroll(const game::item::UpgradeItemUseRequest& request,
                        game::inventory::InventoryType tab,
                        std::chrono::steady_clock::time_point now);
  [[nodiscard]] std::expected<game::constants::ItemUpgradeResult,
                              std::string_view>
  TryUseUpgradeScroll(const game::item::UpgradeItemUseRequest& request,
                      game::inventory::InventoryType tab,
                      std::chrono::steady_clock::time_point now,
                      std::optional<int32_t> vega_spell);
  // The Star Force fail streak of the item it was counted on
  [[nodiscard]] int32_t GetHyperUpgradeFailStreak(int64_t item_sn) const;
  struct CubeTarget {
    game::item::UpgradeTarget target;
    int64_t fee = 0;
  };
  // The cube and equip checks every cube use passes, wherever it comes from
  [[nodiscard]] std::expected<CubeTarget, std::string_view> CheckCubeTarget(
      int32_t cube_id, int32_t equip_position) const;
  // Rolls, charges the reveal fee and logs, nothing applied yet
  [[nodiscard]] game::item::CubeOutcome RollCubeTarget(
      int32_t cube_id, int32_t equip_position, const CubeTarget& checked);
  // CheckCubeTarget for a Theme Park Owner roll, the equip still the one shown
  [[nodiscard]] std::expected<CubeTarget, std::string_view> CheckNpcCube(
      int32_t cube_id, int32_t equip_position, int64_t equip_sn) const;
  // The first carried cube of that id a use may take
  [[nodiscard]] const game::inventory::InventoryItem* FindCarriedCube(
      int32_t cube_id) const;
  // A cube or stamp from tab, CP 172, 209 or 213
  void UseCubeItem(game::inventory::InventoryType tab, int16_t cube_position,
                   int32_t cube_id, int32_t equip_position,
                   std::chrono::steady_clock::time_point now);
  void UseItemSlotExtendItem(game::inventory::InventoryType tab,
                             int16_t stamp_position, int32_t stamp_id,
                             int32_t equip_position, bool additional,
                             std::chrono::steady_clock::time_point now);
  // LP 42 unlock and the cube family's failure effect to the user
  void RefuseCube(int32_t cube_id, int32_t equip_position, std::string_view why,
                  bool inventory_full);
  // Sends LP 450, 452 or 453 by the cube. Success shows to the field
  void ShowCubeEffect(int32_t cube_id, bool success);
  // CheckUpgradeRequest and the senders' field type 36 refusal
  [[nodiscard]] std::optional<std::string_view> CheckNebuliteRequest(
      std::chrono::steady_clock::time_point now);
  // An Equip tab slot, or the Zero weapon UI position for a Zero
  [[nodiscard]] std::expected<game::item::UpgradeTarget, std::string_view>
  FindSocketTarget(int32_t position) const;
  // Puts both weapons of the pair, one kAdd each, then the pair's look
  [[nodiscard]] bool ReplaceZeroWeapons(const game::item::ItemSlotEquip& lazuli,
                                        const game::item::ItemSlotEquip& lapis);
  // Sends LP 458, a success to the field and a refusal to the user only
  void ShowNebuliteEffect(bool success, std::string_view chat_line);
  // The reveal fee by Insight, what the Red and Black Cube charge too
  [[nodiscard]] int64_t GetItemReleaseFee(
      const game::item::UpgradeTarget& target) const;
  // CUserLocal::GetSoulMPCon 0x149AE80, 0 when the soul skill cannot cast
  [[nodiscard]] int32_t GetSoulMpCon() const;
  // The last real equip's Soul Weapon, read by the soul syncs
  game::item::WornSoulWeapon worn_soul_weapon_;
  // The Soul Weapon the gauge was last synced for, unset before the first
  std::optional<int64_t> soul_weapon_sn_;
  bool syncing_soul_weapon_ = false;
  std::chrono::steady_clock::time_point last_weapon_temp_item_option_request_;
  std::chrono::steady_clock::time_point last_soul_effect_request_;
  std::chrono::steady_clock::time_point last_upgrade_request_;
  // Session only state of the enchant window and the hammers
  struct EquipmentEnchantSession {
    std::optional<uint32_t> mini_game_seed;
    int64_t fail_streak_sn = 0;
    int32_t fail_streak = 0;
    int64_t vega_fever_sn = 0;
    uint8_t vega_fever_stars = 0;
    struct PendingRoll {
      bool success = false;
    };
    // A hammer roll waiting for the CP 848 or 849 that ends its gauge
    std::optional<PendingRoll> gold_hammer_roll;
    std::optional<PendingRoll> vicious_hammer_roll;
    // A socket creator roll waiting for the CP 170 that ends its gauge
    std::optional<PendingRoll> socket_create_roll;
  };
  EquipmentEnchantSession enchant_session_;
  struct PamsSongTarget {
    int64_t serial;
    int16_t position;
    uint8_t remaining;
  };
  std::optional<PamsSongTarget> pams_song_target_;
  game::item::ZeroWeaponSession zero_weapon_session_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_INVENTORY_USER_ITEM_UPGRADE_H_
