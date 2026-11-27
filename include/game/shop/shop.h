#ifndef LONEMS_GAME_SHOP_SHOP_H_
#define LONEMS_GAME_SHOP_SHOP_H_

#include <array>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game/character/character_records.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_slot.h"
#include "util/load_error.h"

namespace lonems::game::shop {

// CShopDlg::SetShopDlg 0xC629E0 draws canvas Shop2/TabShop/<nTabIndex>
// Names are read from the rendered UI.wz canvases
enum class ShopTab : uint8_t {
  // TabShop/enabled/0 EQUIP
  kEquip = 0,
  // TabShop/enabled/1 links TabSell/enabled/1 USE
  kUse = 1,
  // TabShop/enabled/2 SET-UP
  kSetup = 2,
  // TabShop/enabled/3 ETC
  kEtc = 3,
  // TabShop/enabled/4 RECIPE
  kRecipe = 4,
  // TabShop/enabled/5 SCROLL
  kScroll = 5,
  // TabShop/enabled/6 SPECIAL
  kSpecial = 6,
  // TabShop/enabled/7 8TH YEAR
  kEighthYear = 7,
  // TabShop/enabled/8 BUTTON
  kButton = 8,
  // TabShop/enabled/9 TICKET
  kTicket = 9,
  // TabShop/enabled/10 MATERIAL
  kMaterial = 10,
  // TabShop/enabled/11 MAPLE
  kMaple = 11,
  // TabShop/enabled/12 HOMECOMING
  kHomecoming = 12,
  // TabShop/enabled/13 CORE
  kCore = 13,
  // TabShop/enabled/14, the same CORE art as 13
  kCore2 = 14,
  // TabShop/enabled/20, the Korean Lunar New Year art
  kLunarNewYear = 20,
  // TabShop/enabled/80 JOE JOE
  kJoeJoe = 80,
  // TabShop/enabled/81 HERMONINNY
  kHermoninny = 81,
  // TabShop/enabled/82 LITTLE DRAGON
  kLittleDragon = 82,
  // TabShop/enabled/83 IKA
  kIka = 83,
  // TabShop/enabled/86 CAPTAIN FINGER
  kCaptainFinger = 86,
  // TabShop/enabled/87, the same EQUIP art as 0
  kEquip2 = 87,
};

struct ShopTabName {
  ShopTab tab = ShopTab::kEquip;
  std::string_view name;
  std::string_view label;
};

inline constexpr std::array kShopTabNames = {
    ShopTabName{.tab = ShopTab::kEquip, .name = "equip", .label = "EQUIP"},
    ShopTabName{.tab = ShopTab::kUse, .name = "use", .label = "USE"},
    ShopTabName{.tab = ShopTab::kSetup, .name = "setup", .label = "SET-UP"},
    ShopTabName{.tab = ShopTab::kEtc, .name = "etc", .label = "ETC"},
    ShopTabName{.tab = ShopTab::kRecipe, .name = "recipe", .label = "RECIPE"},
    ShopTabName{.tab = ShopTab::kScroll, .name = "scroll", .label = "SCROLL"},
    ShopTabName{
        .tab = ShopTab::kSpecial, .name = "special", .label = "SPECIAL"},
    ShopTabName{
        .tab = ShopTab::kEighthYear, .name = "8th_year", .label = "8TH YEAR"},
    ShopTabName{.tab = ShopTab::kButton, .name = "button", .label = "BUTTON"},
    ShopTabName{.tab = ShopTab::kTicket, .name = "ticket", .label = "TICKET"},
    ShopTabName{
        .tab = ShopTab::kMaterial, .name = "material", .label = "MATERIAL"},
    ShopTabName{.tab = ShopTab::kMaple, .name = "maple", .label = "MAPLE"},
    ShopTabName{.tab = ShopTab::kHomecoming,
                .name = "homecoming",
                .label = "HOMECOMING"},
    ShopTabName{.tab = ShopTab::kCore, .name = "core", .label = "CORE"},
    ShopTabName{.tab = ShopTab::kCore2, .name = "core_2", .label = "CORE"},
    ShopTabName{.tab = ShopTab::kLunarNewYear,
                .name = "lunar_new_year",
                .label = "LUNAR NEW YEAR"},
    ShopTabName{.tab = ShopTab::kJoeJoe, .name = "joe_joe", .label = "JOE JOE"},
    ShopTabName{.tab = ShopTab::kHermoninny,
                .name = "hermoninny",
                .label = "HERMONINNY"},
    ShopTabName{.tab = ShopTab::kLittleDragon,
                .name = "little_dragon",
                .label = "LITTLE DRAGON"},
    ShopTabName{.tab = ShopTab::kIka, .name = "ika", .label = "IKA"},
    ShopTabName{.tab = ShopTab::kCaptainFinger,
                .name = "captain_finger",
                .label = "CAPTAIN FINGER"},
    ShopTabName{.tab = ShopTab::kEquip2, .name = "equip_2", .label = "EQUIP"},
};

// A shop file with no [[tab]] puts its items here. One tab id
// in a shop makes SetShopDlg 0xC629E0 draw TabBuy/0 OVERALL, so the id
// is not seen
inline constexpr ShopTab kDefaultShopTab = ShopTab::kUse;

[[nodiscard]] std::optional<ShopTab> ShopTabFromName(std::string_view name);
[[nodiscard]] std::string_view ShopTabFileName(ShopTab tab);

// KMST ShopReq_*, the CP 137 mode byte
enum class ShopRequest : uint8_t {
  kBuy = 0,
  kSell = 1,
  kRecharge = 2,
  kClose = 3,
  // CShopDlg sends no 4 in v162, the server drops it
  kStarCoinRes = 4,
};

// KMST ShopRes_* (CShopDlg::OnPacket 0xC64EA0 case 1062), client spelling
enum class ShopResultCode : uint8_t {
  kBuySuccess = 0,
  kBuyNoStock = 1,
  kBuyNoMoney = 2,
  kBuyNoPoint = 3,
  // StringPool 12340 "...once you clear Floor %d.", u32 floor
  kBuyNoFloor = 4,
  kBuyNoQuestEx = 5,
  kBuyInvalidTime = 6,
  kBuyUnknown = 7,
  kSellSuccess = 8,
  kSellNoStock = 9,
  kSellIncorrectRequest = 10,
  kSellOverflow = 11,
  kSellLimitPriceAtOnetime = 12,
  kSellUnkonwn = 13,
  kRechargeSuccess = 14,
  kRechargeNoStock = 15,
  kRechargeNoMoney = 16,
  kRechargeIncorrectRequest = 17,
  kRechargeUnknown = 18,
  kBuyNoToken = 19,
  // StringPool 6430 "You must be under lv.%d", u32 shown negated. KMST
  // LimitLevel_More (21 there), v162 drops BuyNoStarCoin
  kLimitLevelMore = 20,
  // StringPool 6429 "You must be over lv.%d", u32 level. KMST 22 there
  kLimitLevelLess = 21,
  // StringPool 1135 "You can no longer purchase this item." No KMST match
  kNoLongerPurchasable = 22,
  // StringPool 9351 "%s" with the item name, u32 item id
  kCantBuyAnymore = 23,
  kFailedByBuyLimit = 24,
  kTradeBlocked = 25,
  kNpcRandomShopReset = 26,
  // StringPool 10367 "You only purchase %d more of that item.", u32 n
  kBuyStockOver = 27,
  kDisabledNpc = 28,
  kTradeBlockedNotActiveAccount = 29,
  // StringPool 9817 "You connected from a different IP...", u32
  kTradeBlockedSnapShot = 30,
  kMarketTempBlock = 31,
  // u8, then a str shown when it is 1
  kUnalbeWorld = 32,
  kUnalbeShopVersion = 33,
};

// BuyLimit::DecodeResetInfo 0xB686F0 nType. Only 1 reads the dates
enum class BuyLimitResetType : uint8_t {
  kNone = 0,
  kDates = 1,
};

// When a buy limit record stops counting
enum class BuyLimitReset : uint8_t {
  kNever,
  kDaily,
  kWeekly,
  kDates,
};

// CShopDlg::ITEM, every field CShopDlg::SetShopDlg 0xC629E0 decodes
struct ShopItem {
  int32_t item_id = 0;
  int32_t price = 0;
  uint8_t discount_rate = 0;
  int32_t token_item_id = 0;
  int32_t token_price = 0;
  int32_t point_quest_id = 0;
  int32_t point_price = 0;
  int32_t quest_ex_id = 0;
  std::string quest_ex_key;
  int32_t quest_ex_value = 0;
  int32_t item_period = 0;
  int32_t level_limited = 0;
  uint16_t show_level_min = 0;
  uint16_t show_level_max = 0;
  int32_t quest_id = 0;
  // Unix millis, 0 = unset
  int64_t sell_start = 0;
  int64_t sell_end = 0;
  ShopTab tab = kDefaultShopTab;
  int32_t potential_grade = 0;
  int32_t buy_limit = 0;
  BuyLimitReset buy_limit_reset = BuyLimitReset::kNever;
  // Unix millis, only for BuyLimitReset::kDates
  std::vector<int64_t> buy_limit_reset_dates;
  // Rechargeables only (207, 233)
  double unit_price = 0;
  // Every other item: copies per purchase
  uint16_t quantity = 1;
  uint16_t max_per_slot = 1;
  std::optional<uint8_t> coin_tier;
  // RedLeafFriendshipInfo entry 0: mob id, then points
  int32_t friendship_mob_id = 0;
  int32_t friendship_points = 0;
  // Original index of a buy entry, -1 for a recharge-only entry
  int32_t index = -1;
  int32_t line = 0;

  [[nodiscard]] bool recharge_only() const {
    return price == 0 && token_price == 0 && point_price == 0;
  }
};

struct ShopCoin {
  int32_t item_id = 0;
  std::string name;
};

struct NpcShop {
  int32_t shop_id = 0;
  std::string path;
  std::vector<int32_t> npcs;
  int32_t speaker = 0;
  uint32_t select_npc_item_id = 0;
  // A coin shop: SetShopDlg flag 1 hides the sell button
  bool coin_shop = false;
  std::vector<ShopCoin> coins;
  // Buy entries in index order, then recharge-only entries
  std::vector<ShopItem> items;
  size_t buy_item_count = 0;

  [[nodiscard]] std::span<const ShopItem> buy_items() const {
    return std::span(items).first(buy_item_count);
  }
  // CShopDlg::SetSellItems 0xC5F7B0: the recharge entry of an item
  [[nodiscard]] const ShopItem* FindRecharge(int32_t item_id) const;
  // The template id sent in the shop header, the buy limit key
  [[nodiscard]] int32_t default_npc() const {
    if (speaker != 0) {
      return speaker;
    }
    return npcs.empty() ? shop_id : npcs.front();
  }
};

class ShopInfo {
 public:
  ShopInfo() = default;
  ShopInfo(std::vector<NpcShop> shops,
           std::vector<std::pair<int32_t, int32_t>> npc_index);

  [[nodiscard]] const NpcShop* GetShop(int32_t shop_id) const;
  [[nodiscard]] const NpcShop* GetShopByNpc(int32_t npc_template_id) const;
  [[nodiscard]] std::span<const NpcShop> shops() const { return shops_; }
  [[nodiscard]] bool SellsItem(int32_t item_id) const;

 private:
  std::vector<NpcShop> shops_;
  std::vector<std::pair<int32_t, int32_t>> npc_index_;
  std::vector<int32_t> sold_item_ids_;
};

using ShopLoadError = util::LoadError;

struct ShopLoadResult {
  std::shared_ptr<const ShopInfo> info = std::make_shared<const ShopInfo>();
  std::vector<ShopLoadError> errors;
  std::vector<std::string> warnings;
};

// data/shop under LONEMS_DATA_DIR
[[nodiscard]] std::filesystem::path ShopRootFromEnvironment();

// Every <root>/<shop id>.toml plus recharge.toml. Errors leave info empty
[[nodiscard]] ShopLoadResult LoadShopInfo(const std::filesystem::path& root);

// Logs the Npc.wz info/shop NPCs no shop file serves
void LogShopCoverage(const ShopInfo& shops);

// The RedLeafFriendshipInfo block a shop item carries
[[nodiscard]] character::RedLeafFriendshipInfo MakeFriendshipPrice(
    const ShopItem& item);

// CShopDlg::GetDiscountPrice 0xC57880: the lowest of the item's discount and
// the guild skill one (PassiveSkillData::dis_count_r)
[[nodiscard]] int64_t GetBuyUnitPrice(const ShopItem& item,
                                      int32_t guild_discount_r);

// CShopDlg::SendBuyRequest 0xC5FC70 reads QuestEx(point quest, aPoint_0)
inline constexpr std::string_view kPointQuestExKey = "point";
// CShopDlg::DrawPoint 0xC5E660 reads the balance with atoi
inline constexpr int64_t kMaxPointBalance = std::numeric_limits<int32_t>::max();

[[nodiscard]] int32_t GetPointBalance(const character::CharacterData& character,
                                      uint16_t point_quest);

// GetDiscountPointByGuildSkill 0xC57000: pqPointR only for quest 7907
[[nodiscard]] int64_t GetBuyUnitPoints(const ShopItem& item,
                                       int32_t point_discount_r);

// CShopDlg::SetSellItems 0xC5F7B0: Item.wz price plus ceil(count *
// unitPrice), times count for anything that is not rechargeable
[[nodiscard]] int64_t GetSellPrice(int32_t item_id, int32_t count);

// When a buy limit record bought at bought_at stops counting
[[nodiscard]] bool IsBuyLimitExpired(const ShopItem& item, int64_t bought_at,
                                     int64_t now);

struct ShopBuyRequest {
  uint16_t index = 0;
  int32_t item_id = 0;
  uint16_t count = 0;
  int32_t unit_price = 0;
};

struct ShopSellRequest {
  int16_t position = 0;
  int32_t item_id = 0;
  uint16_t count = 0;
};

// A refusal: the code, and the u32 some codes carry
struct ShopRefusal {
  ShopResultCode code = ShopResultCode::kSellIncorrectRequest;
  std::optional<int32_t> value;
  std::string_view reason;
};

struct ShopBuyPlan {
  inventory::InventoryChange change;
  const ShopItem* item = nullptr;
  int64_t money = 0;
  int32_t bought = 0;
  std::optional<item::ItemSlot> placed_item;
  // The buy limit count after the buy, when the item has a limit
  std::optional<uint16_t> limit_count;
  // A point price: QuestEx(point_quest_id, "point") becomes points_left
  uint16_t point_quest_id = 0;
  int64_t points_left = 0;
};

struct ShopSellPlan {
  inventory::InventoryChange change;
  int64_t money = 0;
};

struct SellableItem {
  int16_t position = 0;
  int32_t item_id = 0;
  int64_t sn = 0;
  int32_t count = 0;
  int64_t price = 0;
};

struct ExpectedSellSlot {
  int16_t position = 0;
  int64_t sn = 0;
  int32_t count = 0;
};

struct ShopSellRangeRequest {
  inventory::InventoryType tab = inventory::InventoryType::kEquip;
  int16_t start_position = 0;
  int16_t end_position = 0;
  std::span<const ExpectedSellSlot> expected;
};

struct ShopSellRangePlan {
  inventory::InventoryChange change;
  int32_t sold_count = 0;
  int64_t money = 0;
};

struct ShopRechargePlan {
  inventory::InventoryChange change;
  int64_t money = 0;
};

[[nodiscard]] std::expected<ShopBuyPlan, ShopRefusal> PlanShopBuy(
    const character::CharacterData& character, const NpcShop& shop,
    int32_t npc_template_id, const ShopBuyRequest& request,
    int32_t guild_discount_r, int32_t point_discount_r, size_t sns_available,
    int64_t now);

[[nodiscard]] std::expected<ShopSellPlan, ShopRefusal> PlanShopSell(
    const character::CharacterData& character, const NpcShop& shop,
    const ShopSellRequest& request, int64_t now);

[[nodiscard]] std::vector<SellableItem> ListSellableItems(
    const character::CharacterData& character, inventory::InventoryType tab,
    int64_t now);

[[nodiscard]] std::expected<ShopSellRangePlan, ShopRefusal> PlanShopSellRange(
    const character::CharacterData& character,
    const ShopSellRangeRequest& request, int64_t now);

[[nodiscard]] std::expected<ShopRechargePlan, ShopRefusal> PlanShopRecharge(
    const character::CharacterData& character, const NpcShop& shop,
    int16_t position, int64_t now);

// The shop's record of an item, nullptr when none or reset
[[nodiscard]] const character::BuyLimitData* FindBuyLimit(
    const character::CharacterRecords& records, int32_t npc_template_id,
    const ShopItem& item, int64_t now);

}  // namespace lonems::game::shop

#endif  // LONEMS_GAME_SHOP_SHOP_H_
