#include "game/android/android.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/android/android_info.h"
#include "game/character/character_data.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/character/new_character.h"
#include "game/constants/companion/android_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "net/packet.h"
#include "util/ascii.h"
#include "util/rng.h"
#include "wz/android_info.h"
#include "wz/item_info.h"

namespace lonems::game::android {

namespace {

using constants::kAndroidFaceBase;
using constants::kAndroidHairBase;
using constants::kAndroidSkinBase;

const item::ItemSlotEquip* FindNormalEquip(
    const character::CharacterData& character, const item::BodyPart part) {
  const inventory::InventoryItem* slot =
      character.inventory(inventory::InventoryType::kEquip)
          .Find(static_cast<int16_t>(-std::to_underlying(part)));
  return slot != nullptr ? std::get_if<item::ItemSlotEquip>(&slot->item)
                         : nullptr;
}

wz::EquipItem EquipItemOf(const wz::ItemTemplate& item) {
  const wz::EquipItem* found = wz::ItemInfo::Get().GetEquipItem(item);
  return found != nullptr ? *found : wz::MakeEquipItem(item);
}

// The grade and androidKey test of CItemInfo::IsAbleToEquip 0x98B420
bool IsPairedHeart(const int32_t android_id, const int32_t heart_id) {
  const wz::ItemTemplate* android = wz::ItemInfo::Get().GetItem(android_id);
  const wz::ItemTemplate* heart = wz::ItemInfo::Get().GetItem(heart_id);
  if (android == nullptr || heart == nullptr) {
    return false;
  }
  const wz::EquipItem android_item = EquipItemOf(*android);
  const wz::EquipItem heart_item = EquipItemOf(*heart);
  return android_item.grade >= heart_item.grade &&
         android_item.android_key == heart_item.android_key;
}

int32_t Pick(const std::span<const int32_t> ids, util::Rng& rng) {
  if (ids.empty()) {
    return 0;
  }
  return ids[static_cast<size_t>(
      rng.NextInt(0, static_cast<int32_t>(ids.size()) - 1))];
}

std::optional<int16_t> ToOffset(const int32_t id, const int32_t base) {
  const int32_t offset = id - base;
  if (offset < 0 || !std::in_range<int16_t>(offset)) {
    return std::nullopt;
  }
  return static_cast<int16_t>(offset);
}

// The AndroidInfo field is the id less this base, a skin is its index
int32_t LookBase(const character::LookKind kind) {
  switch (kind) {
    case character::LookKind::kHair:
      return kAndroidHairBase;
    case character::LookKind::kFace:
      return kAndroidFaceBase;
    case character::LookKind::kSkin:
      break;
  }
  return 0;
}

}  // namespace

int32_t AndroidInfo::HairId() const { return kAndroidHairBase + hair; }

int32_t AndroidInfo::FaceId() const { return kAndroidFaceBase + face; }

void AndroidInfo::Encode(net::OutPacket& packet) const {
  packet.Encode2(static_cast<uint16_t>(skin));
  packet.Encode2(static_cast<uint16_t>(hair));
  packet.Encode2(static_cast<uint16_t>(face));
  packet.EncodeStr(name);
}

const item::ItemSlotEquip* FindWornAndroid(
    const character::CharacterData& character) {
  const item::ItemSlotEquip* equip =
      FindNormalEquip(character, item::BodyPart::kAndroid);
  return equip != nullptr && item::IsAndroidItem(equip->base.item_id) ? equip
                                                                      : nullptr;
}

bool NeedsMachineHeart(const character::CharacterData& character) {
  const item::ItemSlotEquip* android = FindWornAndroid(character);
  const item::ItemSlotEquip* heart =
      FindNormalEquip(character, item::BodyPart::kMachineHeart);
  return android != nullptr &&
         (heart == nullptr || !item::IsMachineHeartItem(heart->base.item_id) ||
          !IsPairedHeart(android->base.item_id, heart->base.item_id));
}

std::optional<ShownAndroid> FindShownAndroid(
    const character::CharacterData& character) {
  const item::ItemSlotEquip* android = FindWornAndroid(character);
  if (android == nullptr || NeedsMachineHeart(character)) {
    return std::nullopt;
  }
  const wz::AndroidTemplate* android_template =
      wz::AndroidInfo::Get().Find(GetAndroidTemplateId(android->base.item_id));
  if (android_template == nullptr) {
    return std::nullopt;
  }
  return ShownAndroid{.item_sn = android->sn,
                      .equip = android,
                      .android_template = android_template};
}

uint8_t GetAndroidTemplateId(const int32_t item_id) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || !std::in_range<uint8_t>(item->android())) {
    return 0;
  }
  return static_cast<uint8_t>(item->android());
}

CostumeIds GetCostumeIds(const character::CharacterData& character) {
  const inventory::Inventory& equips =
      character.inventory(inventory::InventoryType::kEquip);
  CostumeIds ids{};
  for (size_t index = 0; index < ids.size(); ++index) {
    const inventory::InventoryItem* slot = equips.Find(static_cast<int16_t>(
        -(constants::kAndroidCostumeFirst + static_cast<int16_t>(index))));
    ids[index] = slot != nullptr ? item::Base(slot->item).item_id : 0;
  }
  return ids;
}

AndroidInfo RollAndroidInfo(const wz::AndroidTemplate& android_template,
                            util::Rng& rng) {
  const wz::AndroidInfo& info = wz::AndroidInfo::Get();
  AndroidInfo look{.name = std::string(constants::kDefaultAndroidName)};
  look.skin =
      ToOffset(Pick(info.skins(android_template), rng), kAndroidSkinBase)
          .value_or(0);
  look.hair =
      ToOffset(Pick(info.hairs(android_template), rng), kAndroidHairBase)
          .value_or(0);
  look.face =
      ToOffset(Pick(info.faces(android_template), rng), kAndroidFaceBase)
          .value_or(0);
  return look;
}

bool IsAndroidName(const std::string_view name, const AndroidInfo& current) {
  return name.size() >= constants::kAndroidNameMinBytes &&
         util::IsPrintableAscii(name, constants::kAndroidNameMaxBytes) &&
         !character::IsForbiddenName(name) &&
         !util::EqualsIgnoreCase(name, constants::kDefaultAndroidName) &&
         name != current.name;
}

bool SetAndroidLook(AndroidInfo& info, const character::LookKind kind,
                    const int32_t id) {
  if (!character::IsValidLook(kind, id)) {
    return false;
  }
  const std::optional<int16_t> offset = ToOffset(id, LookBase(kind));
  if (!offset) {
    return false;
  }
  switch (kind) {
    case character::LookKind::kSkin:
      info.skin = *offset;
      break;
    case character::LookKind::kFace:
      info.face = *offset;
      break;
    case character::LookKind::kHair:
      info.hair = *offset;
      break;
  }
  return true;
}

bool IsTemplateLook(const wz::AndroidTemplate& android_template,
                    const character::LookKind kind, const int32_t id) {
  const wz::AndroidInfo& info = wz::AndroidInfo::Get();
  switch (kind) {
    case character::LookKind::kSkin:
      return std::ranges::contains(info.skins(android_template),
                                   kAndroidSkinBase + id);
    case character::LookKind::kFace:
      return std::ranges::contains(info.faces(android_template), id);
    case character::LookKind::kHair:
      return std::ranges::contains(info.hairs(android_template), id);
  }
  return false;
}

int32_t GetLookId(const AndroidInfo& info, const character::LookKind kind) {
  switch (kind) {
    case character::LookKind::kSkin:
      return info.skin;
    case character::LookKind::kFace:
      return info.FaceId();
    case character::LookKind::kHair:
      return info.HairId();
  }
  return 0;
}

}  // namespace lonems::game::android
