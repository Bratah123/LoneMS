#ifndef LONEMS_GAME_MINI_ROOM_SHOP_SHOP_H_
#define LONEMS_GAME_MINI_ROOM_SHOP_SHOP_H_

#include <cstdint>
#include <string>
#include <vector>

#include "game/constants/social/mini_room_constants.h"
#include "game/field/field_state.h"
#include "game/mini_room/held_offer.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::mini_room {

// SendOpenShopRequest 0x16FEA60: CP 321/16 type 5 or 6
struct ShopCreateRequest {
  constants::MiniRoomType type = constants::MiniRoomType::kPersonalShop;
  std::string title;
  int16_t position = 0;
  int32_t item_id = 0;
};

// CP 321/33-36 and 62-65, the KMST layout
struct ShopPutItemRequest {
  inventory::InventoryType tab = inventory::InventoryType::kEquip;
  int16_t position = 0;
  uint16_t bundles = 0;
  uint16_t per_bundle = 0;
  int64_t price = 0;
};

// A Personal Shop row (OnRefresh 0xBB3CA0): bundles of per_bundle units
struct ShopItem {
  HeldOffer held;
  // The listed item with per_bundle units, shown after the stock is gone
  item::ItemSlot item;
  uint16_t bundles = 0;
  uint16_t per_bundle = 0;
  int64_t price = 0;
};

struct PersonalShop {
  std::vector<ShopItem> items;
  // Names the owner's CP 83 added, refused at CP 19 with code 17
  std::vector<std::string> blacklist;
  // CP 26 published the balloon: the shop takes visitors from now on
  bool open = false;
};

// A Hired Merchant row. The item left its owner and the store holds it
struct EntrustedShopItem {
  inventory::InventoryItem item;
  uint16_t bundles = 0;
  uint16_t per_bundle = 0;
  int64_t price = 0;
};

// DecodeSoldItemList 0x706850 row
struct EntrustedShopSold {
  int32_t item_id = 0;
  uint16_t quantity = 0;
  int64_t money = 0;
  std::string buyer;
};

// CVisitListDlg::Draw 0x705B90 row
struct EntrustedShopVisit {
  std::string name;
  int64_t entered_at = 0;
  int64_t stay = 0;
};

// The entrusted EnterResult tail's chat lines
struct EntrustedShopChat {
  std::string text;
  uint8_t slot = 0;
};

enum class EntrustedShopState : uint8_t {
  // Listed in the owner's dialog, nothing saved yet
  kPreparing = 0,
  kOpen = 1,
  // Its goods wait at Fredrick
  kClosed = 2,
};

// A Hired Merchant. Its rows are the source, memory mirrors the last write
struct EntrustedShop {
  uint32_t account_id = 0;
  uint8_t world_id = 0;
  uint32_t employer_id = 0;
  std::string employer_name;
  int32_t template_id = 0;
  uint8_t slot_count = constants::kDefaultEntrustedShopSlots;
  EntrustedShopState state = EntrustedShopState::kPreparing;
  int64_t money = 0;
  int64_t opened_at = 0;
  int64_t closed_at = 0;
  uint64_t save_seq = 0;
  int16_t foothold = 0;
  // Listings while preparing, held in the owner's inventory
  std::vector<ShopItem> preparing;
  std::vector<EntrustedShopItem> items;
  std::vector<EntrustedShopSold> sold;
  std::vector<std::string> blacklist;
  std::vector<EntrustedShopVisit> visits;
  std::vector<EntrustedShopChat> chat;
};

// An open CStoreBankDlg: the closed store loaded at Fredrick
struct StoreBankSession {
  int32_t npc_template_id = 0;
  EntrustedShop shop;
  // CP 141 0x20 is being written. The dialog waits for LP 1088
  bool get_all_in_flight = false;
};

// OnEntrustedShopCheckResult 0x17007D0 case 17, echoed by CP 321/19
struct RemoteShopControl {
  int16_t position = 0;
  int64_t cash_item_sn = 0;

  friend bool operator==(const RemoteShopControl&,
                         const RemoteShopControl&) = default;
};

// A Hired Merchant a Store Remote Controller may open, until CP 321/19
struct RemoteShopPermit {
  field::FieldKey field;
  uint32_t sn = 0;
  RemoteShopControl control;
};

// The Store Remote Controller is still in its cash slot and not expired
[[nodiscard]] bool HoldsRemoteShopControl(
    const character::CharacterData& character, const RemoteShopControl& control,
    int64_t now);

// GetPersonalShopTax 0xBB2BD0 on a sale's total
[[nodiscard]] int64_t GetPersonalShopTax(int64_t total);

// A Fredrick fee: 1% of the goods' worth a day after the first, at most all
[[nodiscard]] int64_t GetStoreBankFee(int64_t worth, int64_t closed_at,
                                      int64_t now);
[[nodiscard]] int64_t GetStoreBankDays(int64_t closed_at, int64_t now);

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_SHOP_SHOP_H_
