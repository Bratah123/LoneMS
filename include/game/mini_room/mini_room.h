#ifndef LONEMS_GAME_MINI_ROOM_MINI_ROOM_H_
#define LONEMS_GAME_MINI_ROOM_MINI_ROOM_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/constants/mini_room_constants.h"
#include "game/field/object_slots.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "game/mini_room/mini_game.h"

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::mini_room {

using constants::MiniRoomType;

inline constexpr uint8_t kOwnerSlot = 0;

[[nodiscard]] std::string_view NameOf(const user::User& user);

// An offered or listed item. It stays in the owner's inventory, held
struct HeldOffer {
  inventory::InventoryType tab = inventory::InventoryType::kEquip;
  int16_t position = 0;
  int64_t sn = 0;
  int32_t item_id = 0;
  int32_t count = 0;
};

// One side of a CTradingRoomDlg, indexed by the user's room slot
struct TradeSide {
  std::array<std::optional<HeldOffer>, constants::kTradingRoomSlotCount> items;
  int64_t money = 0;
  bool confirmed = false;
};

struct TradingRoom {
  std::array<TradeSide, constants::kTradingRoomMaxUsers> sides;
  // The character CP 21 invited, who alone may enter
  uint32_t invited = 0;

  // A confirm from either side freezes both sides' offers
  [[nodiscard]] bool locked() const {
    return std::ranges::any_of(
        sides, [](const TradeSide& side) { return side.confirmed; });
  }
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

using MiniRoomDetail = std::variant<TradingRoom, PersonalShop, EntrustedShop,
                                    OmokRoom, MemoryGameRoom>;

// An open CStoreBankDlg: the closed store loaded at Fredrick
struct StoreBankSession {
  int32_t npc_template_id = 0;
  EntrustedShop shop;
  // CP 141 0x20 is being written. The dialog waits for LP 1088
  bool get_all_in_flight = false;
};

// One CMiniRoomBaseDlg room. Slot 0 is the owner, or the Hired Merchant
class MiniRoom {
 public:
  MiniRoom(MiniRoomType type, uint8_t max_users, MiniRoomDetail detail)
      : type_(type), max_users_(max_users), detail_(std::move(detail)) {}

  [[nodiscard]] MiniRoomType type() const { return type_; }
  [[nodiscard]] field::ObjectId sn() const { return sn_; }
  void set_sn(field::ObjectId sn) { sn_ = sn; }
  [[nodiscard]] uint8_t max_users() const { return max_users_; }
  [[nodiscard]] const std::string& title() const { return title_; }
  void set_title(std::string title) { title_ = std::move(title); }
  [[nodiscard]] const std::string& password() const { return password_; }
  void set_password(std::string password) { password_ = std::move(password); }
  [[nodiscard]] uint8_t spec() const { return spec_; }
  void set_spec(uint8_t spec) { spec_ = spec; }
  [[nodiscard]] bool open() const;
  [[nodiscard]] int16_t x() const { return x_; }
  [[nodiscard]] int16_t y() const { return y_; }
  void set_position(int16_t x, int16_t y) {
    x_ = x;
    y_ = y;
  }

  // Character ids by slot, 0 for an empty one
  [[nodiscard]] std::span<const uint32_t> users() const {
    return std::span(users_).first(max_users_);
  }
  [[nodiscard]] uint32_t user(uint8_t slot) const {
    return slot < max_users_ ? users_[slot] : 0;
  }
  [[nodiscard]] std::optional<uint8_t> SlotOf(uint32_t character_id) const;
  // The lowest free slot from first, nullopt when full
  [[nodiscard]] std::optional<uint8_t> FreeSlot(uint8_t first) const;
  [[nodiscard]] uint8_t user_count() const;
  void SetUser(uint8_t slot, uint32_t character_id) {
    users_[slot] = character_id;
  }

  [[nodiscard]] bool IsShop() const {
    return type_ == MiniRoomType::kPersonalShop ||
           type_ == MiniRoomType::kEntrustedShop;
  }
  [[nodiscard]] bool IsMiniGame() const { return mini_game() != nullptr; }
  [[nodiscard]] int32_t game_id() const { return std::to_underlying(type_); }
  [[nodiscard]] MiniGameRoom* mini_game();
  [[nodiscard]] const MiniGameRoom* mini_game() const;
  [[nodiscard]] MemoryGameRoom* memory_game() {
    return std::get_if<MemoryGameRoom>(&detail_);
  }
  [[nodiscard]] bool game_on() const;
  [[nodiscard]] OmokRoom* omok_room() {
    return std::get_if<OmokRoom>(&detail_);
  }
  [[nodiscard]] const OmokRoom* omok_room() const {
    return std::get_if<OmokRoom>(&detail_);
  }
  [[nodiscard]] TradingRoom* trading_room() {
    return std::get_if<TradingRoom>(&detail_);
  }
  [[nodiscard]] PersonalShop* personal_shop() {
    return std::get_if<PersonalShop>(&detail_);
  }
  [[nodiscard]] const PersonalShop* personal_shop() const {
    return std::get_if<PersonalShop>(&detail_);
  }
  [[nodiscard]] EntrustedShop* entrusted_shop() {
    return std::get_if<EntrustedShop>(&detail_);
  }
  [[nodiscard]] const EntrustedShop* entrusted_shop() const {
    return std::get_if<EntrustedShop>(&detail_);
  }

 private:
  MiniRoomType type_ = MiniRoomType::kNone;
  field::ObjectId sn_ = 0;
  uint8_t max_users_ = 0;
  std::string title_;
  std::string password_;
  uint8_t spec_ = 0;
  int16_t x_ = 0;
  int16_t y_ = 0;
  std::array<uint32_t, constants::kShopMaxUsers> users_{};
  MiniRoomDetail detail_;
};

// GetPersonalShopTax 0xBB2BD0 on a sale's total
[[nodiscard]] int64_t GetPersonalShopTax(int64_t total);

// The meso a trade offer delivers after the trade fee
[[nodiscard]] int64_t AfterTradeFee(int64_t money);

// Whether a held offer may be taken: same serial, enough units, not expired
[[nodiscard]] bool IsOfferIntact(const character::CharacterData& character,
                                 const HeldOffer& offer, int64_t now);

// The item as a room shows it: the owner's copy with count units
[[nodiscard]] std::optional<item::ItemSlot> OfferedItem(
    const character::CharacterData& character, const HeldOffer& offer,
    int32_t count);

// A Fredrick fee: 1% of the goods' worth a day after the first, at most all
[[nodiscard]] int64_t GetStoreBankFee(int64_t worth, int64_t closed_at,
                                      int64_t now);
[[nodiscard]] int64_t GetStoreBankDays(int64_t closed_at, int64_t now);

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_MINI_ROOM_H_
