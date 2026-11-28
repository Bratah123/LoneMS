#include "user/companion/user_android.h"

#include <algorithm>
#include <chrono>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/companion/companion.h"
#include "game/constants/companion/companion_constants.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/shop/shop.h"
#include "game/summoned/summoned.h"
#include "net/client_socket.h"
#include "net/packets/android/android_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/companion/user_summoned.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_shop.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/android_info.h"
#include "wz/item_info.h"

namespace lonems::user {

namespace {

using game::inventory::InventoryType;

}  // namespace

template <typename Edit>
bool UserAndroid::EditAndroidLook(const Edit& edit) {
  const auto position =
      static_cast<int16_t>(-std::to_underlying(game::item::BodyPart::kAndroid));
  game::inventory::Inventory& equips =
      user_.mutable_character_data().mutable_inventory(InventoryType::kEquip);
  const game::inventory::InventoryItem* found = equips.Find(position);
  if (found == nullptr ||
      !std::holds_alternative<game::item::ItemSlotEquip>(found->item)) {
    return false;
  }
  game::inventory::InventoryItem updated = *found;
  edit(std::get<game::item::ItemSlotEquip>(updated.item).android);
  equips.Put(std::move(updated));
  user_.MarkDirty();
  return true;
}

bool UserAndroid::EnsureAndroidLook(const game::android::ShownAndroid& shown) {
  if (shown.equip->android.HasLook()) {
    return true;
  }
  util::Rng* rng = user_.field() != nullptr ? user_.field()->rng() : nullptr;
  if (rng == nullptr) {
    return false;
  }
  const game::android::AndroidInfo look =
      game::android::RollAndroidInfo(*shown.android_template, *rng);
  util::LogInfo("[Android] {} item {} had no look, rolled one",
                user_.character_id(), shown.item_sn);
  return EditAndroidLook(
      [&look](game::android::AndroidInfo& info) { info = look; });
}

void UserAndroid::PlaceAndroid() {
  android_.reset();
  const std::optional<game::android::ShownAndroid> shown =
      game::android::FindShownAndroid(user_.character_data());
  if (!shown) {
    const game::item::ItemSlotEquip* worn =
        game::android::FindWornAndroid(user_.character_data());
    if (worn != nullptr &&
        !game::android::NeedsMachineHeart(user_.character_data())) {
      util::LogError("[Android] {} item {} names no Etc.wz/Android template",
                     user_.character_id(), worn->base.item_id);
    }
    return;
  }
  if (!EnsureAndroidLook(*shown)) {
    return;
  }
  game::companion::Companion place{
      .x = user_.position().x,
      .y = user_.position().y,
      .foothold = user_.position().foothold,
      .move_action =
          static_cast<uint8_t>(game::constants::kCompanionStandAction |
                               (user_.mutable_position().move_action & 1)),
      .npc_template_id = 0};
  // CAndroid::OnCreated 0x4D3B70 looks the foothold up, a spawn has none
  if (user_.field() != nullptr) {
    if (const auto floor = game::field::GetSpawnFloor(
            user_.field()->field_template(), place.x, place.y)) {
      place.foothold = static_cast<uint16_t>(floor->foothold);
      place.y = static_cast<int16_t>(floor->y);
    }
  }
  android_ = game::android::Android{.item_sn = shown->item_sn,
                                    .place = place,
                                    .last_emotion = {},
                                    .last_action = {}};
}

void UserAndroid::OnAndroidEnteredField(const bool session_start) {
  if (user_.field() == nullptr) {
    return;
  }
  if (const std::optional<net::OutPacket> created = AndroidEnterFieldPacket()) {
    user_.field()->user_pool().Broadcast(*created);
    if (session_start) {
      PlayAndroidAction(game::constants::AndroidActionSet::kHello);
    }
    return;
  }
  if (session_start &&
      game::android::NeedsMachineHeart(user_.character_data())) {
    user_.socket().SendPacket(
        net::packets::message::AndroidMachineHeartAlert());
  }
}

std::optional<net::OutPacket> UserAndroid::AndroidEnterFieldPacket() const {
  if (!android_) {
    return std::nullopt;
  }
  const std::optional<game::android::ShownAndroid> shown =
      game::android::FindShownAndroid(user_.character_data());
  if (!shown || shown->item_sn != android_->item_sn) {
    return std::nullopt;
  }
  return net::packets::android::AndroidEnterField(
      user_.character_id(), shown->android_template->template_id,
      android_->place, shown->equip->android,
      game::android::GetCostumeIds(user_.character_data()));
}

void UserAndroid::SyncAndroid(const bool android_slots,
                              const bool costume_slots) {
  if (user_.field() == nullptr || (!android_slots && !costume_slots)) {
    return;
  }
  const std::optional<game::android::ShownAndroid> shown =
      game::android::FindShownAndroid(user_.character_data());
  const game::field::UserPool& users = user_.field()->user_pool();
  if (!shown) {
    const bool was_shown = android_.has_value();
    android_.reset();
    if (was_shown) {
      users.Broadcast(
          net::packets::android::AndroidLeaveField(user_.character_id()));
    }
    if (android_slots &&
        game::android::NeedsMachineHeart(user_.character_data())) {
      user_.socket().SendPacket(
          net::packets::message::AndroidMachineHeartAlert());
    }
    return;
  }
  if (android_ && android_->item_sn == shown->item_sn) {
    if (costume_slots) {
      users.Broadcast(net::packets::android::AndroidModifiedItems(
                          user_.character_id(),
                          game::android::GetCostumeIds(user_.character_data()),
                          std::nullopt),
                      &user_);
      user_.socket().SendPacket(net::packets::android::AndroidModifiedItems(
          user_.character_id(),
          game::android::GetCostumeIds(user_.character_data()), false));
    }
    return;
  }
  const bool appeared = !android_.has_value();
  if (appeared) {
    PlaceAndroid();
  } else if (!EnsureAndroidLook(*shown)) {
    android_.reset();
  } else if (android_) {
    android_->item_sn = shown->item_sn;
  }
  if (const std::optional<net::OutPacket> created = AndroidEnterFieldPacket()) {
    users.Broadcast(*created);
    if (appeared) {
      PlayAndroidAction(game::constants::AndroidActionSet::kHello);
    }
  }
}

void UserAndroid::MoveAndroid(const int16_t x, const int16_t y,
                              const uint16_t foothold,
                              const uint8_t move_action) {
  if (!android_) {
    return;
  }
  android_->place.x = x;
  android_->place.y = y;
  android_->place.foothold = foothold;
  android_->place.move_action = move_action;
}

void UserAndroid::OnAndroidEmotion(
    const int32_t emotion, const std::chrono::steady_clock::time_point now) {
  if (!android_ || user_.field() == nullptr || emotion < 0 ||
      emotion > game::constants::kMaxAndroidEmotion ||
      now - android_->last_emotion <
          game::constants::kAndroidEmotionMinInterval) {
    util::LogDebug("[Android] {} CP 116 emotion {} dropped",
                   user_.character_id(), emotion);
    return;
  }
  android_->last_emotion = now;
  user_.field()->user_pool().BroadcastCoalesced(
      net::packets::android::AndroidEmotion(
          user_.character_id(), emotion,
          game::constants::kAndroidEmotionDefaultDuration),
      &user_);
}

void UserAndroid::OnAndroidActionSet(
    const uint8_t action, const uint8_t random,
    const std::chrono::steady_clock::time_point now) {
  using game::constants::AndroidActionSet;
  if (!android_ || user_.field() == nullptr ||
      action != std::to_underlying(AndroidActionSet::kAlert) ||
      random >= game::constants::kAndroidActionRandomRange ||
      now - android_->last_action <
          game::constants::kAndroidActionMinInterval) {
    util::LogDebug("[Android] {} CP 517 action {} dropped",
                   user_.character_id(), action);
    return;
  }
  android_->last_action = now;
  user_.field()->user_pool().BroadcastCoalesced(
      net::packets::android::AndroidActionSet(user_.character_id(),
                                              AndroidActionSet::kAlert, random),
      &user_);
}

void UserAndroid::PlayAndroidAction(
    const game::constants::AndroidActionSet action) {
  util::Rng* rng = user_.field() != nullptr ? user_.field()->rng() : nullptr;
  if (!android_ || rng == nullptr) {
    return;
  }
  const auto random = static_cast<uint8_t>(
      rng->NextInt(0, game::constants::kAndroidActionRandomRange - 1));
  user_.field()->user_pool().Broadcast(net::packets::android::AndroidActionSet(
      user_.character_id(), action, random));
}

void UserAndroid::OnSelectAndroid(
    const uint32_t owner_id, const uint32_t template_id,
    const std::shared_ptr<const game::shop::ShopInfo>& shops) {
  const std::optional<game::android::ShownAndroid> shown =
      android_ ? game::android::FindShownAndroid(user_.character_data())
               : std::nullopt;
  const game::shop::NpcShop* shop =
      shops != nullptr ? shops->GetShop(game::constants::kAndroidShopId)
                       : nullptr;
  const bool shop_template =
      shown && std::ranges::contains(game::constants::kAndroidShopTemplates,
                                     shown->android_template->template_id);
  if (owner_id != user_.character_id() || !shop_template ||
      shown->android_template->template_id != template_id || shop == nullptr ||
      user_.IsDoing(UserActivity::kConversation) ||
      !user_.shop().OpenShop(shops, *shop, shop->default_npc(), std::nullopt)) {
    util::LogDebug("[Android] {} CP 448 owner {} template {} refused",
                   user_.character_id(), owner_id, template_id);
  }
}

void UserAndroid::BroadcastAndroidLook(const bool unlock) {
  const game::item::ItemSlotEquip* worn =
      game::android::FindWornAndroid(user_.character_data());
  if (worn == nullptr || user_.field() == nullptr || !android_) {
    return;
  }
  user_.field()->user_pool().Broadcast(
      net::packets::android::AndroidModifiedLook(user_.character_id(),
                                                 worn->android, std::nullopt),
      &user_);
  user_.socket().SendPacket(net::packets::android::AndroidModifiedLook(
      user_.character_id(), worn->android, unlock));
}

void UserAndroid::OnAndroidRename(const int16_t position, const int32_t item_id,
                                  const int64_t serial,
                                  const std::string_view name) {
  const game::item::ItemSlotEquip* worn =
      game::android::FindWornAndroid(user_.character_data());
  auto change =
      game::inventory::PlanUse(user_.character_data(), InventoryType::kCash,
                               position, item_id, 1, util::NowUnixMillis());
  if (!android_ || worn == nullptr || worn->sn != serial ||
      worn->sn != android_->item_sn ||
      !game::android::IsAndroidNameItem(item_id) || !change ||
      !game::android::IsAndroidName(name, worn->android)) {
    util::LogDebug("[Android] {} rename to {} refused", user_.character_id(),
                   name);
    user_.inventory().ApplyInventoryChange({}, false);
    return;
  }
  if (!EditAndroidLook([name](game::android::AndroidInfo& look) {
        look.name = std::string(name);
      })) {
    user_.inventory().ApplyInventoryChange({}, false);
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, false);
  BroadcastAndroidLook(true);
}

void UserAndroid::OnConsumeHairItemUse(const int16_t position,
                                       const int32_t item_id,
                                       const bool dress_up, const bool android,
                                       const bool zero_beta) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[Android] {} CP 292 item {} refused: {}",
                   user_.character_id(), item_id, reason);
    user_.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  };
  if (!android) {
    refuse("character hair coupons are not handled");
    return;
  }
  const game::item::ItemSlotEquip* worn =
      game::android::FindWornAndroid(user_.character_data());
  const std::optional<game::android::ShownAndroid> shown =
      android_ ? game::android::FindShownAndroid(user_.character_data())
               : std::nullopt;
  const wz::ItemTemplate* coupon = wz::ItemInfo::Get().GetItem(item_id);
  if (dress_up || zero_beta ||
      !game::android::IsAndroidHairCouponItem(item_id) || coupon == nullptr ||
      !shown || worn == nullptr ||
      shown->android_template->gender !=
          game::android::GetHairCouponGender(item_id)) {
    refuse("not an android hair coupon for the shown android");
    return;
  }
  using game::constants::kAndroidHairColorDivisor;
  const int32_t current = worn->android.HairId();
  const int32_t hair = coupon->spec_cosmetic() / kAndroidHairColorDivisor *
                           kAndroidHairColorDivisor +
                       current % kAndroidHairColorDivisor;
  game::android::AndroidInfo look = worn->android;
  auto change =
      game::inventory::PlanUse(user_.character_data(), InventoryType::kConsume,
                               position, item_id, 1, util::NowUnixMillis());
  if (hair == current || !change ||
      !game::android::SetAndroidLook(look, game::character::LookKind::kHair,
                                     hair)) {
    refuse("no new hair");
    return;
  }
  static_cast<void>(EditAndroidLook(
      [&look](game::android::AndroidInfo& info) { info = look; }));
  user_.inventory().ApplyInventoryChange(*change, true);
  BroadcastAndroidLook(false);
}

bool UserAndroid::SetAndroidLook(const int32_t id) {
  const std::optional<game::android::ShownAndroid> shown =
      android_ ? game::android::FindShownAndroid(user_.character_data())
               : std::nullopt;
  if (!shown || shown->item_sn != android_->item_sn) {
    return false;
  }
  const game::character::LookKind kind = game::character::LookKindOf(id);
  game::android::AndroidInfo look = shown->equip->android;
  if (!game::android::IsTemplateLook(*shown->android_template, kind, id) ||
      !game::android::SetAndroidLook(look, kind, id) ||
      !EditAndroidLook(
          [&look](game::android::AndroidInfo& info) { info = look; })) {
    return false;
  }
  BroadcastAndroidLook(false);
  return true;
}

void UserAndroid::OnEnterField() {
  // CUser+0x8DB4 is empty until LP 502
  android_.reset();
}

UserAndroid::UserAndroid(User& user) : user_(user) {}

}  // namespace lonems::user
