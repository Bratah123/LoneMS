#include <cstdint>
#include <span>

#include "game/character/character_data.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

// DoActiveSkill 0x154B2B0: no Monster Riding where fieldLimit has 0x200
constexpr uint32_t kFieldOptTamingMobLimit = 0x200;
// RideVehicle is a two-state stat with no term, so a mount rides until reset
constexpr int32_t kRideVehicleNoExpire = 0;

const wz::ItemTemplate* GetEquippedTemplate(
    const character::CharacterData& character, const item::BodyPart part) {
  const item::ItemSlot* slot =
      character.GetItem(inventory::InventoryType::kEquip,
                        static_cast<int16_t>(-static_cast<int16_t>(part)));
  return slot != nullptr
             ? wz::ItemInfo::Get().GetItem(item::Base(*slot).item_id)
             : nullptr;
}

bool IsWearable(const wz::ItemTemplate* equip, const int32_t level) {
  return equip == nullptr || equip->req_level() <= level;
}

}  // namespace

// CUserLocal::DoActiveSkill 0x154B2B0 rides the BP 18 taming mob
LONEMS_SKILL_HANDLER(SkillId::kCommonMonsterRiding) {
  const character::CharacterData& character = user.character_data();
  const int32_t character_level = character.character_stat().level;
  const wz::ItemTemplate* taming_mob =
      GetEquippedTemplate(character, item::BodyPart::kTamingMob);
  const wz::ItemTemplate* saddle =
      GetEquippedTemplate(character, item::BodyPart::kSaddle);
  const bool field_allows =
      user.field() != nullptr &&
      (static_cast<uint32_t>(user.field()->field_template().field_limit()) &
       kFieldOptTamingMobLimit) == 0;
  if (taming_mob == nullptr || saddle == nullptr || !field_allows ||
      !IsWearable(saddle, character_level) ||
      !IsWearable(GetEquippedTemplate(character, item::BodyPart::kMobEquip),
                  character_level)) {
    return;
  }
  const stat::TemporaryStatEntry ride = stat::MakeTwoStateTemporaryStat(
      stat::CharacterTemporaryStat::kRideVehicle, taming_mob->item_id(),
      skill.skill_id(), kRideVehicleNoExpire, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&ride, 1));
}

}  // namespace lonems::game::skill
