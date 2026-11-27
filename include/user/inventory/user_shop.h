#ifndef LONEMS_USER_INVENTORY_USER_SHOP_H_
#define LONEMS_USER_INVENTORY_USER_SHOP_H_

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

#include "game/gachapon/gachapon.h"
#include "game/shop/shop.h"
#include "user/script/user_conversation.h"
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

struct SellRangeResult {
  int32_t sold_count = 0;
  int64_t money = 0;
};

class UserShop {
 public:
  explicit UserShop(User& user);
  UserShop(const UserShop&) = delete;
  UserShop& operator=(const UserShop&) = delete;
  UserShop(UserShop&&) = delete;
  UserShop& operator=(UserShop&&) = delete;
  ~UserShop() = default;

  // NPC shop (CShopDlg). The session keeps the snapshot it opened with
  [[nodiscard]] const OpenShopSession* open_shop() const;
  // Sends LP 1061. False when open (a second CUniqueModeless disconnects)
  [[nodiscard]] bool OpenShop(
      std::shared_ptr<const game::shop::ShopInfo> snapshot,
      const game::shop::NpcShop& shop, int32_t npc_template_id,
      std::optional<uint32_t> npc_object_id, int32_t pet_template_id = 0);
  // CP 137 modes 0-2. Each answers exactly one LP 1062
  void ShopBuy(const game::shop::ShopBuyRequest& request);
  void ShopSell(const game::shop::ShopSellRequest& request);
  void ShopRecharge(int16_t position);
  // Answered with nothing
  void CloseShop();

  [[nodiscard]] std::vector<game::shop::SellableItem> ListSellableItems(
      game::inventory::InventoryType tab) const;
  [[nodiscard]] std::expected<SellRangeResult, game::shop::ShopRefusal>
  SellItemRange(const game::shop::ShopSellRangeRequest& request);

  [[nodiscard]] OpenGachaponSession* open_gachapon();
  [[nodiscard]] const OpenGachaponSession* open_gachapon() const;
  // No tab shows the held tickets of tabs 0 to 4
  [[nodiscard]] bool OpenGachapon(
      std::shared_ptr<const game::gachapon::GachaponInfo> snapshot,
      std::optional<game::gachapon::GachaponTab> tab);
  void CloseGachapon();
  [[nodiscard]] game::gachapon::GachaponHistory& gachapon_history() {
    return gachapon_history_;
  }

 private:
  User& user_;
  [[nodiscard]] std::optional<game::shop::ShopRefusal> CheckShopSession() const;
  void RefuseShopRequest(std::string_view mode,
                         const game::shop::ShopRefusal& refusal);
  void RecordShopBuyLimit(int32_t npc_template_id,
                          const game::shop::ShopItem& item, uint16_t count,
                          int64_t now);
  void ResetExpiredBuyLimits(const game::shop::NpcShop& shop,
                             int32_t npc_template_id, int64_t now);
  game::gachapon::GachaponHistory gachapon_history_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_INVENTORY_USER_SHOP_H_
