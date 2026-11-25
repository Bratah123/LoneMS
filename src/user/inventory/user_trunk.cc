#include "user/inventory/user_trunk.h"

#include <array>
#include <chrono>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/npc_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/item_sn_allocator.h"
#include "game/item/item_slot.h"
#include "net/client_socket.h"
#include "net/packets/trunk_dlg/trunk_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/inventory/user_inventory.h"
#include "user/migration/user_save.h"
#include "user/script/user_conversation.h"
#include "user/social/user_mini_room.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rate_limit.h"
#include "util/time.h"

namespace lonems::user {

std::optional<world::trunk::TrunkSnapshot> UserTrunk::SnapshotDirtyTrunk() {
  if (trunk_save_ == TrunkSaveState::kSaved || trunk_ == nullptr) {
    return std::nullopt;
  }
  return trunk_->Snapshot();
}

namespace {

using util::TakeRequestBudget;

}  // namespace

// Trunk (CTrunkDlg)

std::optional<uint64_t> UserTrunk::BeginTrunkLoad(
    const OpenTrunkSession& session) {
  // A move in flight would answer into the new dialog, which disconnects it
  if (!std::holds_alternative<std::monostate>(
          user_.conversation().mutable_npc_dialog()) ||
      trunk_save_ != TrunkSaveState::kSaved ||
      user_.mini_room().mini_room_sn() != 0 ||
      user_.mini_room().store_bank_state() || !user_.in_field()) {
    util::LogDebug("[Trunk] {} cannot open a trunk now", user_.character_id());
    return std::nullopt;
  }
  user_.conversation().mutable_npc_dialog() =
      LoadingTrunkSession{.session = session, .load = ++trunk_load_seq_};
  return trunk_load_seq_;
}

void UserTrunk::FinishTrunkLoad(const uint64_t load,
                                const db::TrunkRows* rows) {
  const auto* loading = std::get_if<LoadingTrunkSession>(
      &user_.conversation().mutable_npc_dialog());
  if (loading == nullptr || loading->load != load) {
    return;
  }
  const OpenTrunkSession session = loading->session;
  user_.conversation().mutable_npc_dialog() = std::monostate{};
  if (rows == nullptr) {
    user_.socket().SendPacket(net::packets::user::UserChatMsg(
        net::packets::user::ChatLogType::kSystem,
        "The storage could not be opened. Please try again later."));
    return;
  }
  if (!user_.in_field() ||
      user_.field()->npc_pool().Find(session.npc_object_id) == nullptr) {
    return;
  }
  trunk_ = std::make_unique<world::trunk::Trunk>(*rows);
  user_.conversation().mutable_npc_dialog() = session;
  user_.socket().SendPacket(
      net::packets::trunk_dlg::OpenTrunkDlg(session.npc_template_id, *trunk_));
  util::LogDebug("[Trunk] {} opened the trunk at npc {}", user_.character_id(),
                 session.npc_template_id);
}

void UserTrunk::ReleaseIdleTrunk() {
  if (!trunk_open() && trunk_save_ == TrunkSaveState::kSaved) {
    trunk_.reset();
  }
}

void UserTrunk::RefuseTrunkRequest(const world::trunk::TrunkRefusal& refusal) {
  util::LogDebug("[Trunk] {} refused ({}): {}", user_.character_id(),
                 static_cast<int>(std::to_underlying(refusal.result)),
                 refusal.reason);
  // CTrunkDlg::OnPacket 0xDA2E90 result 15 always reads the body
  if (refusal.result == game::constants::TrunkResult::kSortItem) {
    user_.socket().SendPacket(net::packets::trunk_dlg::TrunkItems(
        refusal.result, *trunk_, game::constants::kTrunkFlagAll));
    return;
  }
  user_.socket().SendPacket(
      net::packets::trunk_dlg::TrunkRefused(refusal.result));
}

const OpenTrunkSession* UserTrunk::CheckTrunkRequest(
    const game::constants::TrunkResult refusal,
    const std::chrono::steady_clock::time_point now) {
  // An unasked result disconnects, so these two answer with nothing
  const auto* open =
      std::get_if<OpenTrunkSession>(&user_.conversation().mutable_npc_dialog());
  if (open == nullptr || trunk_save_ == TrunkSaveState::kSaving) {
    util::LogDebug("[Trunk] {} sent a request with no dialog free",
                   user_.character_id());
    return nullptr;
  }
  if (!user_.in_field() ||
      user_.field()->npc_pool().Find(open->npc_object_id) == nullptr) {
    RefuseTrunkRequest({.result = refusal, .reason = "the npc left the field"});
    return nullptr;
  }
  if (!TakeRequestBudget(
          {.burst = game::constants::kTrunkRequestBurst,
           .refill_per_second = game::constants::kTrunkRequestRefillPerSecond},
          trunk_request_budget_, trunk_request_refilled_, now)) {
    RefuseTrunkRequest({.result = refusal, .reason = "too many requests"});
    return nullptr;
  }
  return open;
}

std::optional<TrunkReply> UserTrunk::OnTrunkGet(
    const uint8_t type, const uint8_t index,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::TrunkResult;
  const OpenTrunkSession* session =
      CheckTrunkRequest(TrunkResult::kGetUnknown, now);
  if (session == nullptr) {
    return std::nullopt;
  }
  auto plan = world::trunk::PlanTrunkGet(
      user_.character_data(), *trunk_, type, index, session->cost_get,
      user_.inventory().available_item_sns(), util::NowUnixMillis());
  if (!plan) {
    RefuseTrunkRequest(plan.error());
    return std::nullopt;
  }
  trunk_->Remove(type, index);
  user_.inventory().ApplyInventoryChange(plan->change, false, nullptr,
                                         std::span(&plan->item, 1));
  if (plan->cost != 0 && !user_.inventory().IncMoney(-plan->cost, false)) {
    util::LogError("[Trunk] {} money change {} failed after the get",
                   user_.character_id(), -plan->cost);
  }
  util::LogDebug("[Item] trunk get char={} item={} cost={}",
                 user_.character_id(),
                 game::item::Base(plan->item.item).item_id, plan->cost);
  return TrunkReply{.result = TrunkResult::kGetSuccess,
                    .flags = game::constants::kTrunkFlagTypes[type - 1U]};
}

std::optional<TrunkReply> UserTrunk::OnTrunkPut(
    const world::trunk::TrunkPutRequest& request,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::TrunkResult;
  const OpenTrunkSession* session =
      CheckTrunkRequest(TrunkResult::kPutIncorrectRequest, now);
  if (session == nullptr) {
    return std::nullopt;
  }
  const int32_t cost = session->cost_put;
  auto plan = world::trunk::PlanTrunkPut(
      user_.character_data(), *trunk_, request, cost,
      user_.inventory().available_item_sns(), util::NowUnixMillis());
  if (!plan) {
    RefuseTrunkRequest(plan.error());
    return std::nullopt;
  }
  if (plan->split) {
    plan->item.sn = user_.inventory().mutable_item_sn_allocator()->Take();
    if (auto* bundle =
            std::get_if<game::item::ItemSlotBundle>(&plan->item.item)) {
      bundle->sn = plan->item.sn;
    }
  }
  user_.inventory().ApplyInventoryChange(plan->change, false);
  if (cost != 0 && !user_.inventory().IncMoney(-int64_t{cost}, false)) {
    util::LogError("[Trunk] {} money change {} failed after the put",
                   user_.character_id(), -cost);
  }
  trunk_->Add(plan->type, std::move(plan->item));
  util::LogDebug("[Item] trunk put char={} item={} cost={}",
                 user_.character_id(), request.item_id, cost);
  return TrunkReply{
      .result = TrunkResult::kPutSuccess,
      .flags = game::constants::kTrunkFlagTypes[plan->type - size_t{1}]};
}

std::optional<TrunkReply> UserTrunk::OnTrunkSort(
    const std::chrono::steady_clock::time_point now) {
  using game::constants::TrunkResult;
  if (CheckTrunkRequest(TrunkResult::kSortItem, now) == nullptr) {
    return std::nullopt;
  }
  // Within the interval the list is sent again unsorted, to answer the request
  if (now - last_trunk_sort_ < game::constants::kTrunkSortInterval) {
    user_.socket().SendPacket(net::packets::trunk_dlg::TrunkItems(
        TrunkResult::kSortItem, *trunk_, game::constants::kTrunkFlagAll));
    return std::nullopt;
  }
  last_trunk_sort_ = now;
  trunk_->Sort();
  user_.MarkDirty();
  return TrunkReply{.result = TrunkResult::kSortItem,
                    .flags = game::constants::kTrunkFlagAll};
}

std::optional<TrunkReply> UserTrunk::OnTrunkMoney(
    const int64_t amount, const std::chrono::steady_clock::time_point now) {
  using game::constants::TrunkResult;
  if (CheckTrunkRequest(TrunkResult::kMoneyUnknown, now) == nullptr) {
    return std::nullopt;
  }
  const auto delta = world::trunk::PlanTrunkMoney(
      user_.character_data().character_stat().money, trunk_->money(), amount);
  if (!delta) {
    RefuseTrunkRequest(delta.error());
    return std::nullopt;
  }
  if (!user_.inventory().IncMoney(*delta, false)) {
    RefuseTrunkRequest({.result = TrunkResult::kMoneyUnknown,
                        .reason = "the money change failed"});
    return std::nullopt;
  }
  trunk_->AddMoney(-*delta);
  util::LogDebug("[Item] trunk money char={} delta={}", user_.character_id(),
                 *delta);
  return TrunkReply{.result = TrunkResult::kMoneySuccess,
                    .flags = game::constants::kTrunkFlagMoney};
}

void UserTrunk::CloseTrunk() {
  if (trunk_open()) {
    user_.conversation().mutable_npc_dialog() = std::monostate{};
  }
  ReleaseIdleTrunk();
}

uint64_t UserTrunk::BeginTrunkSave() {
  trunk_save_ = TrunkSaveState::kSaving;
  return user_.save().BeginSave();
}

void UserTrunk::FinishTrunkSave(const TrunkReply& reply,
                                const uint64_t edit_seq, const bool committed) {
  trunk_save_ = committed ? TrunkSaveState::kSaved : TrunkSaveState::kUnsaved;
  user_.save().FinishSave(edit_seq, committed);
  if (trunk_open() && trunk_ != nullptr) {
    user_.socket().SendPacket(net::packets::trunk_dlg::TrunkItems(
        reply.result, *trunk_, reply.flags));
  }
  if (!committed) {
    util::LogError("[Trunk] {} lost a save, closing so logout carries it",
                   user_.character_id());
    user_.socket().Close();
    return;
  }
  ReleaseIdleTrunk();
}

bool UserTrunk::trunk_open() const {
  return std::holds_alternative<OpenTrunkSession>(
      user_.conversation().npc_dialog());
}

bool UserTrunk::trunk_loading() const {
  return std::holds_alternative<LoadingTrunkSession>(
      user_.conversation().npc_dialog());
}

UserTrunk::UserTrunk(User& user) : user_(user) {}

}  // namespace lonems::user
