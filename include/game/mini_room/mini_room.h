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

#include "game/constants/social/mini_room_constants.h"
#include "game/field/object_slots.h"
#include "game/mini_room/board_game/multi_yut_game.h"
#include "game/mini_room/board_game/one_card.h"
#include "game/mini_room/board_game/tenth_anni_board_game.h"
#include "game/mini_room/held_offer.h"
#include "game/mini_room/mini_games/mini_game.h"
#include "game/mini_room/shop/shop.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::mini_room {

using constants::MiniRoomType;

inline constexpr uint8_t kOwnerSlot = 0;

[[nodiscard]] std::string_view NameOf(const user::User& user);

// CTradingRoomDlg::PutItem 0xD99100: CP 321/0-3
struct TradePutItemRequest {
  inventory::InventoryType tab = inventory::InventoryType::kEquip;
  int16_t position = 0;
  int16_t count = 0;
  uint8_t slot = 0;
};

// CP 321/8-11 and 14 rows: the item id and its GetItemCRC 0x99A750
struct TradeItemCheck {
  int32_t item_id = 0;
  uint32_t crc = 0;
};
inline constexpr size_t kMaxTradeItemChecks =
    size_t{constants::kTradingRoomSlotCount} * constants::kTradingRoomMaxUsers;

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

using MiniRoomDetail = std::variant<TradingRoom, PersonalShop, EntrustedShop,
                                    OmokRoom, MemoryGameRoom, OneCardGameRoom,
                                    MultiYutGameRoom, TenthAnniBoardGameRoom>;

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
  // A Star Planet board game, opened and seated only by the server
  [[nodiscard]] bool IsBoardGame() const {
    return type_ == MiniRoomType::kMultiYutGame ||
           type_ == MiniRoomType::kTenthAnniBoardGame ||
           type_ == MiniRoomType::kOneCardGameRoom;
  }
  [[nodiscard]] OneCardGameRoom* one_card() {
    return std::get_if<OneCardGameRoom>(&detail_);
  }
  [[nodiscard]] MultiYutGameRoom* multi_yut_game() {
    return std::get_if<MultiYutGameRoom>(&detail_);
  }
  [[nodiscard]] TenthAnniBoardGameRoom* tenth_anni_board_game() {
    return std::get_if<TenthAnniBoardGameRoom>(&detail_);
  }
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

// The meso a trade offer delivers after the trade fee
[[nodiscard]] int64_t AfterTradeFee(int64_t money);

}  // namespace lonems::game::mini_room

#endif  // LONEMS_GAME_MINI_ROOM_MINI_ROOM_H_
