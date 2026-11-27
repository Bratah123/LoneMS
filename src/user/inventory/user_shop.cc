#include "user/inventory/user_shop.h"

#include <algorithm>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_data.h"
#include "game/combat/attack_handler.h"
#include "game/field/field.h"
#include "game/field/pool/npc_pool.h"
#include "game/inventory/inventory.h"
#include "game/shop/shop.h"
#include "net/client_socket.h"
#include "net/packets/gachapon_renewal/gachapon_renewal_packet.h"
#include "net/packets/shop_dlg/shop_dlg_packet.h"
#include "net/packets/wvs_context/buy_limit_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/script/user_conversation.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"

namespace lonems::user {

namespace {

constexpr UserActivities kShopWindowBlockers{UserActivity::kMiniRoom,
                                             UserActivity::kStoreBank};

bool CanOpenShopWindow(const User& user) {
  return user.field() != nullptr && !user.Busy(kShopWindowBlockers) &&
         std::holds_alternative<std::monostate>(
             user.conversation().npc_dialog());
}

}  // namespace

// NPC shops (CShopDlg)

bool UserShop::OpenShop(std::shared_ptr<const game::shop::ShopInfo> snapshot,
                        const game::shop::NpcShop& shop,
                        const int32_t npc_template_id,
                        const std::optional<uint32_t> npc_object_id,
                        const int32_t pet_template_id) {
  if (!CanOpenShopWindow(user_)) {
    return false;
  }
  ResetExpiredBuyLimits(shop, npc_template_id, util::NowUnixMillis());
  user_.conversation().mutable_npc_dialog() =
      OpenShopSession{.snapshot = std::move(snapshot),
                      .shop = &shop,
                      .npc_template_id = npc_template_id,
                      .npc_object_id = npc_object_id};
  user_.socket().SendPacket(net::packets::shop_dlg::OpenShopDlg(
      shop, npc_template_id, pet_template_id));
  return true;
}

void UserShop::CloseShop() {
  if (open_shop() != nullptr) {
    user_.conversation().mutable_npc_dialog() = std::monostate{};
  }
}

bool UserShop::OpenGachapon(
    std::shared_ptr<const game::gachapon::GachaponInfo> snapshot,
    const std::optional<game::gachapon::GachaponTab> tab) {
  using game::gachapon::GachaponTab;
  if (!CanOpenShopWindow(user_)) {
    util::LogDebug("[Gachapon] {} cannot open the window now",
                   user_.character_id());
    return false;
  }
  game::gachapon::GachaponTabs tabs;
  if (tab) {
    tabs.Add(*tab);
  } else {
    // CUIGachaponRenewal_Decode 0xF87230 counts every stack in the main slots
    for (size_t index = 0; index < game::gachapon::kOwnedTicketTabCount;
         ++index) {
      const auto owned = static_cast<GachaponTab>(index);
      if (game::inventory::GetSlotItemCount(
              user_.character_data(), game::gachapon::GachaponTicket(owned)) >
          0) {
        tabs.Add(owned);
      }
    }
  }
  if (tabs.empty()) {
    util::LogDebug("[Gachapon] {} holds no ticket of the window's tabs",
                   user_.character_id());
    return false;
  }
  user_.socket().SendPacket(net::packets::gachapon_renewal::GachaponOpen(
      tab, *snapshot, gachapon_history_));
  user_.conversation().mutable_npc_dialog() =
      OpenGachaponSession{.snapshot = std::move(snapshot), .tabs = tabs};
  return true;
}

void UserShop::CloseGachapon() {
  if (open_gachapon() != nullptr) {
    user_.conversation().mutable_npc_dialog() = std::monostate{};
  }
}

std::optional<game::shop::ShopRefusal> UserShop::CheckShopSession() const {
  using game::shop::ShopRefusal;
  using game::shop::ShopResultCode;
  const OpenShopSession* session = open_shop();
  if (session != nullptr && session->npc_object_id &&
      (user_.field() == nullptr ||
       user_.field()->npc_pool().Find(*session->npc_object_id) == nullptr)) {
    return ShopRefusal{.code = ShopResultCode::kSellIncorrectRequest,
                       .value = std::nullopt,
                       .reason = "the npc left the field"};
  }
  return std::nullopt;
}

void UserShop::RefuseShopRequest(const std::string_view mode,
                                 const game::shop::ShopRefusal& refusal) {
  util::LogDebug("[Shop] {} {} refused ({}): {}", user_.character_id(), mode,
                 static_cast<int>(std::to_underlying(refusal.code)),
                 refusal.reason);
  user_.socket().SendPacket(
      net::packets::shop_dlg::ShopResult(refusal.code, refusal.value));
}

void UserShop::ResetExpiredBuyLimits(const game::shop::NpcShop& shop,
                                     const int32_t npc_template_id,
                                     const int64_t now) {
  if (!std::ranges::contains(shop.npcs, npc_template_id)) {
    return;
  }
  std::vector<game::character::BuyLimitData>& limits =
      user_.mutable_character_data().mutable_records().npc_shop_buy_limits;
  std::vector<uint16_t> reset;
  std::erase_if(limits, [&](const game::character::BuyLimitData& limit) {
    if (std::cmp_not_equal(limit.npc_id, npc_template_id) ||
        limit.item_index >= shop.buy_item_count) {
      return false;
    }
    const game::shop::ShopItem& item = shop.items[limit.item_index];
    if (item.item_id == limit.item_id &&
        !game::shop::IsBuyLimitExpired(item, limit.bought_at, now)) {
      return false;
    }
    reset.push_back(limit.item_index);
    return true;
  });
  if (!reset.empty()) {
    user_.MarkDirty();
    user_.socket().SendPacket(net::packets::wvs_context::ResetBuyLimitCount(
        static_cast<uint32_t>(npc_template_id), reset));
  }
}

void UserShop::RecordShopBuyLimit(const int32_t npc_template_id,
                                  const game::shop::ShopItem& item,
                                  const uint16_t count, const int64_t now) {
  const auto npc_id = static_cast<uint32_t>(npc_template_id);
  std::vector<game::character::BuyLimitData>& limits =
      user_.mutable_character_data().mutable_records().npc_shop_buy_limits;
  auto found =
      std::ranges::find_if(limits, [&](const game::character::BuyLimitData& l) {
        return l.npc_id == npc_id && std::cmp_equal(l.item_index, item.index);
      });
  if (found == limits.end()) {
    limits.push_back({.npc_id = npc_id,
                      .item_index = static_cast<uint16_t>(item.index),
                      .item_id = item.item_id,
                      .count = 0,
                      .bought_at = 0});
    found = limits.end() - 1;
  }
  found->item_id = item.item_id;
  found->count = count;
  found->bought_at = now;
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::wvs_context::SetBuyLimitCount(*found));
}

void UserShop::ShopBuy(const game::shop::ShopBuyRequest& request) {
  if (open_shop() == nullptr) {
    util::LogDebug("[Shop] {} sent a {} request with no shop open",
                   user_.character_id(), "buy");
    return;
  }
  const OpenShopSession& session = *open_shop();
  if (const auto refusal = CheckShopSession()) {
    RefuseShopRequest("buy", *refusal);
    return;
  }
  const int64_t now = util::NowUnixMillis();
  auto plan = game::shop::PlanShopBuy(
      user_.character_data(), *session.shop, session.npc_template_id, request,
      user_.stat().mutable_passive_skill_data().dis_count_r,
      user_.stat().mutable_passive_skill_data().pq_point_r,
      user_.inventory().available_item_sns(), now);
  if (!plan) {
    RefuseShopRequest("buy", plan.error());
    return;
  }
  user_.inventory().ApplyInventoryChange(
      plan->change, false, plan->placed_item ? &*plan->placed_item : nullptr);
  if (plan->money != 0 && !user_.inventory().IncMoney(plan->money, false)) {
    util::LogError("[Shop] {} money change {} failed after the buy",
                   user_.character_id(), plan->money);
  }
  if (plan->limit_count) {
    RecordShopBuyLimit(session.npc_template_id, *plan->item, *plan->limit_count,
                       now);
  }
  if (plan->point_quest_id != 0) {
    user_.quests().SetQuestEx(plan->point_quest_id,
                              game::shop::kPointQuestExKey,
                              std::to_string(plan->points_left));
  }
  util::LogDebug("[Item] shop char={} item={} count={} money={} shop={}",
                 user_.character_id(), request.item_id, plan->bought,
                 plan->money, session.shop->shop_id);
  user_.socket().SendPacket(net::packets::shop_dlg::ShopBuySuccess());
}

void UserShop::ShopSell(const game::shop::ShopSellRequest& request) {
  if (open_shop() == nullptr) {
    util::LogDebug("[Shop] {} sent a {} request with no shop open",
                   user_.character_id(), "sell");
    return;
  }
  const OpenShopSession& session = *open_shop();
  if (const auto refusal = CheckShopSession()) {
    RefuseShopRequest("sell", *refusal);
    return;
  }
  auto plan = game::shop::PlanShopSell(user_.character_data(), *session.shop,
                                       request, util::NowUnixMillis());
  if (!plan) {
    RefuseShopRequest("sell", plan.error());
    return;
  }
  user_.inventory().ApplyInventoryChange(plan->change, false);
  if (plan->money != 0 && !user_.inventory().IncMoney(plan->money, false)) {
    util::LogError("[Shop] {} money change {} failed after the sale",
                   user_.character_id(), plan->money);
  }
  util::LogDebug("[Item] shop sell char={} item={} count={} money={}",
                 user_.character_id(), request.item_id, request.count,
                 plan->money);
  user_.socket().SendPacket(net::packets::shop_dlg::ShopSellSuccess(
      *session.shop, session.npc_template_id));
}

std::vector<game::shop::SellableItem> UserShop::ListSellableItems(
    const game::inventory::InventoryType tab) const {
  return game::shop::ListSellableItems(user_.character_data(), tab,
                                       util::NowUnixMillis());
}

std::expected<SellRangeResult, game::shop::ShopRefusal> UserShop::SellItemRange(
    const game::shop::ShopSellRangeRequest& request) {
  if (user_.field() == nullptr || user_.Busy(kShopWindowBlockers) ||
      open_shop() != nullptr) {
    return std::unexpected(game::shop::ShopRefusal{
        .code = game::shop::ShopResultCode::kSellIncorrectRequest,
        .value = std::nullopt,
        .reason = "busy"});
  }
  const auto plan = game::shop::PlanShopSellRange(
      user_.character_data(), request, util::NowUnixMillis());
  if (!plan) {
    util::LogDebug("[Shop] {} bulk sell refused ({}): {}", user_.character_id(),
                   static_cast<int>(std::to_underlying(plan.error().code)),
                   plan.error().reason);
    return std::unexpected(plan.error());
  }
  user_.inventory().ApplyInventoryChange(plan->change, false);
  if (plan->money != 0 && !user_.inventory().IncMoney(plan->money, false)) {
    util::LogError("[Shop] {} money change {} failed after the bulk sale",
                   user_.character_id(), plan->money);
  }
  util::LogDebug(
      "[Item] bulk sell char={} tab={} range={}..{} count={} money={}",
      user_.character_id(), static_cast<int>(std::to_underlying(request.tab)),
      request.start_position, request.end_position, plan->sold_count,
      plan->money);
  return SellRangeResult{.sold_count = plan->sold_count, .money = plan->money};
}

void UserShop::ShopRecharge(const int16_t position) {
  if (open_shop() == nullptr) {
    util::LogDebug("[Shop] {} sent a {} request with no shop open",
                   user_.character_id(), "recharge");
    return;
  }
  const OpenShopSession& session = *open_shop();
  if (const auto refusal = CheckShopSession()) {
    RefuseShopRequest("recharge", *refusal);
    return;
  }
  auto plan = game::shop::PlanShopRecharge(
      user_.character_data(), *session.shop, position, util::NowUnixMillis());
  if (!plan) {
    RefuseShopRequest("recharge", plan.error());
    return;
  }
  user_.inventory().ApplyInventoryChange(plan->change, false);
  if (plan->money != 0 && !user_.inventory().IncMoney(plan->money, false)) {
    util::LogError("[Shop] {} money change {} failed after the recharge",
                   user_.character_id(), plan->money);
  }
  user_.socket().SendPacket(net::packets::shop_dlg::ShopResult(
      game::shop::ShopResultCode::kRechargeSuccess, std::nullopt));
}

const OpenShopSession* UserShop::open_shop() const {
  return std::get_if<OpenShopSession>(&user_.conversation().npc_dialog());
}

OpenGachaponSession* UserShop::open_gachapon() {
  return std::get_if<OpenGachaponSession>(
      &user_.conversation().mutable_npc_dialog());
}

const OpenGachaponSession* UserShop::open_gachapon() const {
  return std::get_if<OpenGachaponSession>(&user_.conversation().npc_dialog());
}

UserShop::UserShop(User& user) : user_(user) {}

}  // namespace lonems::user
