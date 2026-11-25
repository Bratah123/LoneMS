#include "user/look/user_look.h"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/cosmetic/beauty_album.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/constants/character/beauty_album_constants.h"
#include "game/constants/character/damage_skin_constants.h"
#include "game/constants/job/a_burster_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "net/client_socket.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/user/beauty_album_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/active_look.h"
#include "user/inventory/user_inventory.h"
#include "user/quest/user_quests.h"
#include "user/social/user_mini_room.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::user {

namespace {

namespace cs = game::character::cs;

using game::character::CharacterStat;

using net::packets::wvs_context::ExclRequestAnswer;

}  // namespace

bool UserLook::SetSkin(const uint8_t skin) const {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  if (skin == stat.skin ||
      !game::character::IsValidLook(game::character::LookKind::kSkin, skin)) {
    return false;
  }
  stat.skin = skin;
  user_.MarkDirty();
  user_.stat().SendStatChanged(cs::kSkin);
  BroadcastAvatarModified();
  return true;
}

bool UserLook::SetFace(const int32_t face) const {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  if (face == stat.face ||
      !game::character::IsValidLook(game::character::LookKind::kFace, face)) {
    return false;
  }
  stat.face = face;
  user_.MarkDirty();
  user_.stat().SendStatChanged(cs::kFace);
  BroadcastAvatarModified();
  return true;
}

bool UserLook::SetHair(const int32_t hair) const {
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  if (hair == stat.hair ||
      !game::character::IsValidLook(game::character::LookKind::kHair, hair)) {
    return false;
  }
  stat.hair = hair;
  user_.MarkDirty();
  user_.stat().SendStatChanged(cs::kHair);
  BroadcastAvatarModified();
  return true;
}

namespace {

using game::character::CharacterData;

using game::inventory::InventoryType;

constexpr int32_t kItemCategoryDivisor = 10000;

bool HoldsItem(const CharacterData& character, const int16_t position,
               const int32_t item_id) {
  const game::item::ItemSlot* slot =
      character.GetItem(InventoryType::kInstall, position);
  return slot != nullptr && game::item::Base(*slot).item_id == item_id;
}

bool InInstallSlots(const CharacterData& character, const int32_t position) {
  return position >= 1 &&
         std::cmp_less_equal(
             position,
             character.inventory(InventoryType::kInstall).slot_count());
}

bool Throttled(const std::chrono::steady_clock::time_point last,
               const std::chrono::steady_clock::time_point now) {
  return now - last < kActiveLookChangeInterval;
}

// CWvsContext::SendEmotionChange 0x16FFAE6 waits 2000 ms after the last one
constexpr auto kEmotionChangeInterval = std::chrono::milliseconds(2000);

}  // namespace

bool IsCustomizeEffectItem(const int32_t item_id) {
  return item_id / kItemCategoryDivisor == kCustomizeEffectItemCategory;
}

int32_t GetDamageSkin(const CharacterData& character) {
  const int32_t basic_eff_skin =
      character.ex().basic_eff_damage_skin.damage_skin_id;
  if (basic_eff_skin > 0) {
    return basic_eff_skin;
  }
  return util::ParseInt32Prefix(character.GetQuest(kDamageSkinQuestId));
}

CustomizeEffect GetCustomizeEffect(const CharacterData& character) {
  const int32_t item_id =
      util::ParseInt32Prefix(character.GetQuest(kCustomizeEffectQuestId));
  if (item_id != kHalloweenCustomizeEffectItem) {
    return CustomizeEffect{.item_id = item_id, .effect = {}};
  }
  const std::string_view effect =
      character.GetQuestEx(kHalloweenEffectQuestId, kHalloweenEffectKey);
  return CustomizeEffect{.item_id = item_id,
                         .effect = effect.size() >= kHalloweenEffectMinLength
                                       ? effect
                                       : kDefaultHalloweenEffect};
}

bool HasNickItemAt(const CharacterData& character, const int32_t item_id,
                   const int32_t position) {
  if (InInstallSlots(character, position)) {
    return HoldsItem(character, static_cast<int16_t>(position), item_id);
  }
  const std::optional<int16_t> bag_position =
      game::inventory::FromWireBagPosition(InventoryType::kInstall, position);
  return bag_position && HoldsItem(character, *bag_position, item_id);
}

bool HasCustomizeEffectItemAt(const CharacterData& character,
                              const int32_t item_id, const int32_t position) {
  return InInstallSlots(character, position) &&
         HoldsItem(character, static_cast<int16_t>(position), item_id);
}

ActiveLookChange UserLook::SetActiveEffectItem(
    const int32_t item_id, const std::chrono::steady_clock::time_point now) {
  if (item_id != 0 && Throttled(last_effect_item_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  if (item_id != 0 &&
      (!game::item::IsActiveEffectItem(item_id) ||
       game::inventory::GetItemCount(user_.character_data(), item_id) <= 0)) {
    return ActiveLookChange::kRejected;
  }
  if (user_.mutable_remote_state().active_effect_item == item_id) {
    return ActiveLookChange::kUnchanged;
  }
  if (item_id != 0) {
    last_effect_item_change_ = now;
  }
  user_.mutable_remote_state().active_effect_item = item_id;
  return ActiveLookChange::kChanged;
}

bool UserLook::StampActiveEffectItemChange(
    const std::chrono::steady_clock::time_point now) {
  if (Throttled(last_effect_item_change_, now)) {
    return false;
  }
  last_effect_item_change_ = now;
  return true;
}

ActiveLookChange UserLook::AnnounceDefaultWing(
    const int32_t item_id, const std::chrono::steady_clock::time_point now) {
  const int32_t job = user_.character_data().character_stat().job;
  const int32_t wing = game::job::GetDefaultWingItem(
      job, user_.mutable_remote_state().dress_changed);
  if (wing == 0 || item_id != wing ||
      user_.buffs().mutable_temporary_stats().GetValue(
          game::stat::CharacterTemporaryStat::kMorph) != 0) {
    return ActiveLookChange::kRejected;
  }
  if (announced_default_wing_ == wing) {
    return ActiveLookChange::kUnchanged;
  }
  const bool follows_dress = game::job::IsAngelicBursterJob(job);
  if (!follows_dress && Throttled(last_default_wing_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  last_default_wing_change_ = now;
  announced_default_wing_ = wing;
  return ActiveLookChange::kChanged;
}

void UserLook::OnSetDressChangedRequest(
    const bool dressed, const std::chrono::steady_clock::time_point now) {
  if (!game::job::IsAngelicBursterJob(
          user_.character_data().character_stat().job)) {
    util::LogWarn("[Channel] character {} refused dress change: not an AB",
                  user_.character_id());
    return;
  }
  if (user_.mutable_remote_state().dress_changed == dressed) {
    return;
  }
  if (now - previous_dress_change_ < game::constants::kDressChangeWindow) {
    util::LogDebug("[Channel] character {} dress change refused: throttled",
                   user_.character_id());
    return;
  }
  previous_dress_change_ = last_dress_change_;
  last_dress_change_ = now;
  user_.mutable_remote_state().dress_changed = dressed;
  BroadcastAvatarModified(false);
}

// SendConsumeCashItemUseRequest 0x16B4700 case 125, CItemInfo 0x656160
void UserLook::OnDressUpClotheItemUse(const int16_t position,
                                      const int32_t item_id) {
  const game::item::ItemSlot* slot =
      user_.character_data().GetItem(InventoryType::kCash, position);
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  const std::optional<int32_t> clothe =
      item != nullptr ? util::ParseInt32(item->dress_upgrade()) : std::nullopt;
  std::string_view refused;
  if (!game::job::IsAngelicBursterJob(
          user_.character_data().character_stat().job)) {
    refused = "not an AB";
  } else if (slot == nullptr || game::item::Base(*slot).item_id != item_id) {
    refused = "no outfit at the position";
  } else if (!clothe || *clothe <= 0) {
    refused = "no dressUpgrade";
  }
  if (!refused.empty() || !clothe.has_value()) {
    util::LogInfo("[Item] {} Dress-Up outfit {} at {} refused: {}",
                  user_.character_id(), item_id, position, refused);
    user_.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
    return;
  }
  game::character::DressUpInfo info = user_.character_data().ex().dress_up_info;
  // The client asks 506 "back to the default outfit?" for the worn one
  info.clothe = info.clothe == *clothe ? 0 : *clothe;
  SetDressUpInfo(info);
  util::LogInfo("[Item] {} Dress-Up outfit {} set clothes {}",
                user_.character_id(), item_id, info.clothe);
  user_.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
}

void UserLook::SetDressUpInfo(const game::character::DressUpInfo& info) {
  user_.mutable_character_data().mutable_ex().dress_up_info = info;
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::wvs_context::DressUpInfoModified(
      user_.character_data().ex().dress_up_info));
  user_.mutable_remote_state().dress_changed = true;
  BroadcastAvatarModified(false);
}

ActiveLookChange UserLook::SetActiveNickItem(
    const int32_t item_id, const int32_t position,
    const std::chrono::steady_clock::time_point now) {
  if (Throttled(last_nick_item_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  if (item_id != 0 &&
      (!game::item::IsNickItem(item_id) ||
       !HasNickItemAt(user_.character_data(), item_id, position))) {
    return ActiveLookChange::kRejected;
  }
  if (item_id != 0) {
    last_nick_item_change_ = now;
  }
  if (game::item::GetActiveNickItem(user_.character_data()) == item_id) {
    return ActiveLookChange::kUnchanged;
  }
  user_.mutable_character_data().SetQuest(game::item::kActiveNickItemQuestId,
                                          std::to_string(item_id));
  user_.MarkDirty();
  // SendActiveNickItemChange 0x16FFFC0 reruns UpdatePassiveSkillData
  user_.stat().ValidateStat();
  return ActiveLookChange::kChanged;
}

std::string_view DamageSkinChangeName(const DamageSkinChange change) {
  switch (change) {
    case DamageSkinChange::kChanged:
      return "changed";
    case DamageSkinChange::kUnchanged:
      return "unchanged";
    case DamageSkinChange::kInvalid:
      return "invalid";
    case DamageSkinChange::kZero:
      return "zero";
    case DamageSkinChange::kBasicEff:
      return "basiceff";
  }
  return "invalid";
}

ActiveLookChange UserLook::SetActiveDamageSkin(
    const int32_t skin, const std::chrono::steady_clock::time_point now) {
  if (!game::constants::IsDamageSkin(skin) ||
      (skin != game::constants::kDefaultDamageSkin &&
       skin != GetDamageSkin(user_.character_data()))) {
    return ActiveLookChange::kRejected;
  }
  const int32_t shown = active_damage_skin();
  if (shown == skin) {
    active_damage_skin_ = skin;
    return ActiveLookChange::kUnchanged;
  }
  if (Throttled(last_damage_skin_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  last_damage_skin_change_ = now;
  active_damage_skin_ = skin;
  return ActiveLookChange::kChanged;
}

bool UserLook::TryEmotionChange(
    const std::chrono::steady_clock::time_point now) {
  if (now - last_emotion_change_ < kEmotionChangeInterval) {
    return false;
  }
  last_emotion_change_ = now;
  return true;
}

namespace {

// SendSitOnPortableChairRequest 0x16A51D1 refuses a chair in field type 61
constexpr int32_t kNoPortableChairFieldType = 61;

// SendSitOnPortableChairRequest 0x16A51F7 allows this chair on noChair fields
constexpr int32_t kNoChairExemptChair = 3010587;

// is_text_chair_item 0x140DBF0: item id / 1000 == 3014
constexpr int32_t kTextChairGroup = 3014;

constexpr int32_t kTextChairGroupDivisor = 1000;

// SetUtilDlg_Input 0x16A5593: 10 characters, 12 for chair 3013749
constexpr size_t kChairMessageMax = 10;

constexpr size_t kLongChairMessageMax = 12;

constexpr int32_t kLongChairMessageChair = 3013749;

// SendSitOnPortableChairRequest 0x16A502A: CanSendExclRequest(500)
constexpr auto kPortableChairRequestInterval = std::chrono::milliseconds(500);

// SetPortableChairStatSetSent 0x148EB50 waits 20000 ms, less transit jitter
constexpr auto kPortableChairStatChangeDelay = std::chrono::milliseconds(18000);

// CUserLocal::SitResult 0x1493D50 x 10 / y 30, widened for unsent moves
constexpr int32_t kFieldSeatRangeX = 100;

constexpr int32_t kFieldSeatRangeY = 50;

bool IsTextChairItem(const int32_t item_id) {
  return item_id / kTextChairGroupDivisor == kTextChairGroup;
}

// CharacterData::GetItemInBag 0x6C2620 reads install bags only, never cash
const game::item::ItemSlot* FindChair(const CharacterData& character,
                                      const PortableChairSitRequest& request) {
  if (request.in_bag) {
    const std::optional<int16_t> bag_position =
        game::inventory::FromWireBagPosition(InventoryType::kInstall,
                                             request.position);
    const game::item::ItemSlot* slot =
        bag_position ? character.GetItem(InventoryType::kInstall, *bag_position)
                     : nullptr;
    return slot != nullptr && !game::item::Base(*slot).IsCashItem() ? slot
                                                                    : nullptr;
  }
  const std::optional<InventoryType> type =
      game::item::GetInventoryType(request.item_id);
  if (!type || request.position < 1 ||
      request.position > std::numeric_limits<int16_t>::max()) {
    return nullptr;
  }
  return character.GetItem(*type, static_cast<int16_t>(request.position));
}

// The client stops at the first missing randEffect child and sends its index
int32_t CountRandEffects(const wz::ItemTemplate& chair) {
  const wz::WzProperty effects = chair.info()["randEffect"];
  int32_t count = 0;
  while (effects && effects[std::to_string(count)]) {
    ++count;
  }
  return count;
}

std::string_view PortableChairRefusal(const CharacterData& character,
                                      const game::field::Field& field,
                                      const PortableChairSitRequest& request) {
  if (character.character_stat().hp <= 0) {
    return "dead";
  }
  if (!game::item::IsPortableChairItem(request.item_id)) {
    return "not a portable chair";
  }
  const game::item::ItemSlot* slot = FindChair(character, request);
  if (slot == nullptr || game::item::Base(*slot).item_id != request.item_id) {
    return "not held at that position";
  }
  const wz::ItemTemplate* chair = wz::ItemInfo::Get().GetItem(request.item_id);
  if (chair == nullptr) {
    return "missing from Item.wz";
  }
  if (chair->req_level() > character.character_stat().level) {
    return "level too low";
  }
  const wz::FieldTemplate& field_template = field.field_template();
  if (field_template.field_type() == kNoPortableChairFieldType ||
      (field_template.no_chair() != 0 &&
       request.item_id != kNoChairExemptChair)) {
    return "not allowed in this field";
  }
  const size_t message_max = request.item_id == kLongChairMessageChair
                                 ? kLongChairMessageMax
                                 : kChairMessageMax;
  if (request.has_message != IsTextChairItem(request.item_id) ||
      request.message.size() > message_max) {
    return "bad message";
  }
  if (request.rand_effect < 0 ||
      request.rand_effect > CountRandEffects(*chair)) {
    return "bad random effect";
  }
  return {};
}

}  // namespace

void UserLook::OnPortableChairSitRequest(
    const PortableChairSitRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr) {
    return;
  }
  if (now - last_portable_chair_request_ < kPortableChairRequestInterval) {
    if (user_.mutable_remote_state().field_seat_id != kNoFieldSeat ||
        user_.remote_state().portable_chair_id != 0) {
      StandUp();
    } else {
      user_.socket().SendPacket(net::packets::user_pool::UserSitResult(
          user_.character_id(), kNoFieldSeat));
    }
    return;
  }
  last_portable_chair_request_ = now;
  const std::string_view refusal =
      PortableChairRefusal(user_.character_data(), *user_.field(), request);
  if (!refusal.empty()) {
    util::LogWarn("[User] {} portable chair {} at {} refused: {}",
                  user_.character_id(), request.item_id, request.position,
                  refusal);
    StandUp();
    return;
  }
  user_.mutable_remote_state().field_seat_id = kNoFieldSeat;
  user_.mutable_remote_state().portable_chair_id = request.item_id;
  user_.mutable_remote_state().portable_chair_msg = request.message;
  user_.mutable_remote_state().chair_rand_effect = request.rand_effect;
  user_.socket().SendPacket(net::packets::wvs_context::StatChanged(
      user_.character_data(), 0, ExclRequestAnswer()));
  user_.field()->user_pool().BroadcastCoalesced(
      net::packets::user_pool::UserSetActivePortableChair(user_), &user_);
}

// SetPortableChairStatSetSent 0x148EB50 sends it once per sit
void UserLook::OnStatChangeByPortableChairRequest(
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.remote_state().portable_chair_id == 0) {
    util::LogDebug("[User] {} CP 162 while not on a portable chair",
                   user_.character_id());
    return;
  }
  if (now - last_portable_chair_request_ < kPortableChairStatChangeDelay ||
      portable_chair_stat_change_sit_ == last_portable_chair_request_) {
    util::LogWarn("[User] {} CP 162 on chair {} too early or repeated",
                  user_.character_id(),
                  user_.mutable_remote_state().portable_chair_id);
    return;
  }
  portable_chair_stat_change_sit_ = last_portable_chair_request_;
  util::LogDebug("[User] {} CP 162 on portable chair {}", user_.character_id(),
                 user_.mutable_remote_state().portable_chair_id);
}

void UserLook::OnSitRequest(const int16_t field_seat_id) {
  if (user_.field() == nullptr) {
    return;
  }
  if (field_seat_id == kNoFieldSeat) {
    StandUp();
    return;
  }
  const std::span<const wz::FieldSeat> seats =
      user_.field()->field_template().seats();
  const auto seat =
      std::ranges::find(seats, int32_t{field_seat_id}, &wz::FieldSeat::sn);
  if (seat == seats.end() || user_.character_data().character_stat().hp <= 0 ||
      std::abs(seat->position.x - user_.position().x) > kFieldSeatRangeX ||
      std::abs(seat->position.y - user_.position().y) > kFieldSeatRangeY) {
    util::LogWarn("[User] {} seat {} at ({}, {}) refused", user_.character_id(),
                  field_seat_id, user_.mutable_position().x,
                  user_.mutable_position().y);
    StandUp();
    return;
  }
  if (user_.mutable_remote_state().portable_chair_id != 0) {
    user_.mutable_remote_state().portable_chair_id = 0;
    user_.mutable_remote_state().portable_chair_msg.clear();
    user_.mutable_remote_state().chair_rand_effect = 0;
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user_pool::UserSetActivePortableChair(user_), &user_);
  }
  user_.mutable_remote_state().field_seat_id = field_seat_id;
  user_.field()->user_pool().Broadcast(net::packets::user_pool::UserSitResult(
      user_.character_id(), field_seat_id));
}

void UserLook::StandUp() {
  const bool had_chair = user_.remote_state().portable_chair_id != 0;
  user_.mutable_remote_state().field_seat_id = kNoFieldSeat;
  user_.mutable_remote_state().portable_chair_id = 0;
  user_.mutable_remote_state().portable_chair_msg.clear();
  user_.mutable_remote_state().chair_rand_effect = 0;
  user_.field()->user_pool().Broadcast(net::packets::user_pool::UserSitResult(
      user_.character_id(), kNoFieldSeat));
  if (had_chair) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user_pool::UserSetActivePortableChair(user_), &user_);
  }
}

int32_t UserLook::active_damage_skin() const {
  return active_damage_skin_.value_or(GetDamageSkin(user_.character_data()));
}

DamageSkinChange UserLook::SetDamageSkin(const int32_t skin) {
  if (!game::constants::IsDamageSkin(skin)) {
    util::LogWarn("[DamageSkin] {} refused damage skin {}, it has no art",
                  user_.character_id(), skin);
    return DamageSkinChange::kInvalid;
  }
  if (game::job::IsZeroJob(user_.character_data().character_stat().job)) {
    return DamageSkinChange::kZero;
  }
  if (user_.character_data().ex().basic_eff_damage_skin.damage_skin_id > 0) {
    util::LogWarn("[DamageSkin] {} refused damage skin {}, BasicEff hides it",
                  user_.character_id(), skin);
    return DamageSkinChange::kBasicEff;
  }
  if (skin == GetDamageSkin(user_.character_data())) {
    return DamageSkinChange::kUnchanged;
  }
  user_.quests().SetQuestRecord(kDamageSkinQuestId, std::to_string(skin));
  active_damage_skin_ = skin;
  last_damage_skin_change_ = std::chrono::steady_clock::now();
  const net::OutPacket packet =
      net::packets::user_pool::UserSetDamageSkin(user_);
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(packet);
  } else {
    user_.socket().SendPacket(packet);
  }
  util::LogInfo("[DamageSkin] {} wears damage skin {}", user_.character_id(),
                skin);
  return DamageSkinChange::kChanged;
}

ActiveLookChange UserLook::SetCustomizeEffect(
    const int32_t item_id, const int32_t position,
    const std::chrono::steady_clock::time_point now) {
  if (Throttled(last_customize_effect_change_, now)) {
    return ActiveLookChange::kThrottled;
  }
  if (item_id != 0 &&
      (!IsCustomizeEffectItem(item_id) ||
       !HasCustomizeEffectItemAt(user_.character_data(), item_id, position))) {
    return ActiveLookChange::kRejected;
  }
  if (item_id != 0) {
    last_customize_effect_change_ = now;
  }
  if (GetCustomizeEffect(user_.character_data()).item_id == item_id) {
    return ActiveLookChange::kUnchanged;
  }
  user_.mutable_character_data().SetQuest(kCustomizeEffectQuestId,
                                          std::to_string(item_id));
  user_.MarkDirty();
  return ActiveLookChange::kChanged;
}

void UserLook::OnBeautyAlbumRefreshRequest() {
  user_.socket().SendPacket(
      net::packets::user::BeautyAlbumRefreshResponse(user_.character_data()));
}

void UserLook::OnBeautyAlbumChangeRequest(const int32_t slot,
                                          const bool normal_look) {
  using game::character::BeautyAlbumKind;
  using net::packets::user::BeautyAlbumResult;
  const auto refuse = [&](const std::string_view reason) {
    util::LogInfo("[BeautyAlbum] {} change to slot {} refused: {}",
                  user_.character_id(), slot, reason);
    user_.socket().SendPacket(net::packets::user::BeautyAlbumChangeResponse(
        BeautyAlbumResult::kFailed));
  };
  const std::optional<BeautyAlbumKind> kind =
      game::character::BeautyAlbumKindOfSlot(slot);
  const game::character::BeautyAlbumSlot* saved =
      game::character::FindBeautyAlbumSlot(user_.character_data().records(),
                                           slot);
  if (!kind || saved == nullptr) {
    refuse("no saved look");
    return;
  }
  if (!normal_look) {
    refuse("dress-up and beta looks are not handled");
    return;
  }
  if (game::character::BeautyAlbumSlotIndex(slot) >=
      game::character::BeautyAlbumSlotCount(user_.character_data().ex(),
                                            *kind)) {
    refuse("locked slot");
    return;
  }
  const game::character::LookKind look_kind =
      *kind == BeautyAlbumKind::kHair ? game::character::LookKind::kHair
                                      : game::character::LookKind::kFace;
  if (!game::character::IsValidLook(look_kind, saved->look)) {
    refuse("no Character.wz image");
    return;
  }
  CharacterStat& stat = user_.mutable_character_data().mutable_character_stat();
  if (game::character::IsSameBeautyAlbumLook(
          game::character::WornBeautyAlbumLook(stat, *kind, slot), *saved,
          *kind)) {
    refuse("already worn");
    return;
  }
  if (!user_.inventory().CanIncMoney(
          -game::character::kBeautyAlbumChangePrice)) {
    refuse("not enough mesos");
    return;
  }
  uint64_t flags = cs::kMoney;
  if (*kind == BeautyAlbumKind::kHair) {
    stat.hair = saved->look;
    stat.mix_base_hair_color = saved->mix_base_hair_color;
    stat.mix_add_hair_color = saved->mix_add_hair_color;
    stat.mix_hair_base_prob = saved->mix_hair_base_prob;
    flags |= cs::kHair;
  } else {
    stat.face = saved->look;
    flags |= cs::kFace;
  }
  stat.money -= game::character::kBeautyAlbumChangePrice;
  user_.MarkDirty();
  user_.stat().SendStatChanged(flags);
  BroadcastAvatarModified();
  user_.socket().SendPacket(net::packets::user::BeautyAlbumChangeResponse(
      BeautyAlbumResult::kSuccess));
  util::LogInfo(
      "[BeautyAlbum] {} wore slot {} look {}", user_.character_id(), slot,
      look_kind == game::character::LookKind::kHair ? stat.hair : stat.face);
}

void UserLook::OnBeautyAlbumSaveRequest(const int32_t slot,
                                        const int32_t kind_id,
                                        const bool normal_look) {
  using game::character::BeautyAlbumKind;
  using game::character::BeautyAlbumSlot;
  const auto refuse = [&](const std::string_view reason) {
    util::LogInfo("[BeautyAlbum] {} save into slot {} refused: {}",
                  user_.character_id(), slot, reason);
    user_.socket().SendPacket(net::packets::user::BeautyAlbumSaveFailed());
  };
  const std::optional<BeautyAlbumKind> kind =
      game::character::BeautyAlbumKindOfSlot(slot);
  if (!kind || std::to_underlying(*kind) != kind_id) {
    refuse("the kind does not match the slot");
    return;
  }
  if (!normal_look) {
    refuse("dress-up and beta looks are not handled");
    return;
  }
  if (game::character::BeautyAlbumSlotIndex(slot) >=
      game::character::BeautyAlbumSlotCount(user_.character_data().ex(),
                                            *kind)) {
    refuse("locked slot");
    return;
  }
  std::vector<BeautyAlbumSlot>& slots =
      user_.mutable_character_data().mutable_records().beauty_album_slots;
  if (game::character::FindBeautyAlbumSlot(user_.character_data().records(),
                                           slot) != nullptr) {
    refuse("slot in use");
    return;
  }
  const BeautyAlbumSlot worn = game::character::WornBeautyAlbumLook(
      user_.character_data().character_stat(), *kind, slot);
  const bool already_saved =
      std::ranges::any_of(slots, [&](const BeautyAlbumSlot& saved) {
        return saved.look != 0 &&
               game::character::BeautyAlbumKindOfSlot(saved.slot) == kind &&
               game::character::IsSameBeautyAlbumLook(saved, worn, *kind);
      });
  if (already_saved) {
    refuse("the look is already saved");
    return;
  }
  std::erase_if(slots, [slot](const BeautyAlbumSlot& saved) {
    return saved.slot == slot;
  });
  slots.push_back(worn);
  user_.MarkDirty();
  user_.socket().SendPacket(
      net::packets::user::BeautyAlbumSaveResponse(worn, *kind));
  util::LogInfo("[BeautyAlbum] {} saved look {} into slot {}",
                user_.character_id(), worn.look, slot);
}

void UserLook::OnBeautyAlbumDeleteRequest(const int32_t slot) {
  using game::character::BeautyAlbumKind;
  using game::character::BeautyAlbumSlot;
  const std::optional<BeautyAlbumKind> kind =
      game::character::BeautyAlbumKindOfSlot(slot);
  if (!kind || game::character::FindBeautyAlbumSlot(
                   user_.character_data().records(), slot) == nullptr) {
    util::LogInfo("[BeautyAlbum] {} delete of slot {} refused: empty slot",
                  user_.character_id(), slot);
    user_.socket().SendPacket(net::packets::user::BeautyAlbumSaveFailed());
    return;
  }
  std::erase_if(
      user_.mutable_character_data().mutable_records().beauty_album_slots,
      [slot](const BeautyAlbumSlot& saved) { return saved.slot == slot; });
  user_.MarkDirty();
  user_.socket().SendPacket(net::packets::user::BeautyAlbumSaveResponse(
      BeautyAlbumSlot{.slot = slot}, *kind));
  util::LogInfo("[BeautyAlbum] {} emptied slot {}", user_.character_id(), slot);
}

void UserLook::OnBeautyAlbumSlotCouponUse(const int16_t position,
                                          const int32_t item_id) {
  using game::character::BeautyAlbumKind;
  const auto refuse = [&](const std::string_view reason) {
    util::LogInfo("[BeautyAlbum] {} slot coupon {} at {} refused: {}",
                  user_.character_id(), item_id, position, reason);
    user_.socket().SendPacket(net::packets::user::BeautyAlbumExtendFailed());
  };
  const std::optional<BeautyAlbumKind> kind =
      game::character::BeautyAlbumSlotCouponKind(item_id);
  const game::item::ItemSlot* coupon =
      user_.character_data().GetItem(InventoryType::kCash, position);
  if (!kind || coupon == nullptr ||
      game::item::Base(*coupon).item_id != item_id) {
    refuse("no coupon at the position");
    return;
  }
  const int32_t count =
      game::character::BeautyAlbumSlotCount(user_.character_data().ex(), *kind);
  if (count + game::character::kBeautyAlbumSlotsPerCoupon >
      game::constants::kBeautyAlbumMaxSlotCount) {
    refuse("every slot is unlocked");
    return;
  }
  game::inventory::PlanBuilder builder(user_.character_data());
  builder.RemoveAt(InventoryType::kCash, position, item_id, 1);
  const auto change = builder.Finish(user_.inventory().available_item_sns());
  if (!change) {
    refuse("the coupon cannot be taken");
    return;
  }
  user_.inventory().ApplyInventoryChange(*change, false);
  game::character::CharacterDataEx& ex =
      user_.mutable_character_data().mutable_ex();
  int32_t& extend = *kind == BeautyAlbumKind::kHair
                        ? ex.beauty_album_hair_slot_extend
                        : ex.beauty_album_face_slot_extend;
  extend += game::character::kBeautyAlbumSlotsPerCoupon;
  user_.MarkDirty();
  const int32_t unlocked = game::character::BeautyAlbumSlotCount(ex, *kind);
  user_.socket().SendPacket(
      net::packets::user::BeautyAlbumExtendResponse(*kind, unlocked));
  util::LogInfo("[BeautyAlbum] {} coupon {} unlocked slot {} of {}",
                user_.character_id(), item_id, unlocked,
                game::constants::kBeautyAlbumMaxSlotCount);
}

// Mini room (CMiniRoomBaseDlg)

void UserLook::BroadcastAvatarModified(const bool coalesced) const {
  if (user_.field() == nullptr) {
    return;
  }
  const auto packet = net::packets::user_pool::UserAvatarModified(user_);
  if (coalesced) {
    user_.field()->user_pool().BroadcastCoalesced(packet, &user_);
  } else {
    user_.field()->user_pool().Broadcast(packet, &user_);
  }
  if (user_.mini_room().mini_room_sn() != 0) {
    user_.field()->mini_room_pool().UpdateMemoryGameAvatar(user_);
  }
}

UserLook::UserLook(User& user) : user_(user) {}

}  // namespace lonems::user
