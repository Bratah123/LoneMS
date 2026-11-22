#include <algorithm>
#include <chrono>
#include <cstdint>
#include <expected>
#include <span>
#include <utility>
#include <variant>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/rogue/rogue.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_combat.h"
#include "user/inventory/user_inventory.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// Its text: one throwing star comes back, never past the slot max
constexpr int32_t kExJablinRechargedStars = 1;

// A claw shot that hit, not a mark star coming back
[[nodiscard]] bool IsHittingClawShot(
    const user::User& user, const SkillEventData::AttackResolved& attack) {
  return attack.result != nullptr && attack.request != nullptr &&
         attack.request->type == combat::AttackType::kShoot &&
         !combat::IsServerForceAtomSkill(attack.skill_id) &&
         GetWornWeaponType(user.character_data(), item::BodyPart::kWeapon) ==
             item::WeaponType::kThrowingGlove &&
         std::ranges::any_of(attack.result->target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0;
                             });
}

void RechargeShotStar(user::User& user, const combat::AttackRequest& request) {
  const character::CharacterData& character = user.character_data();
  const inventory::InventoryItem* weapon =
      character.inventory(inventory::InventoryType::kEquip)
          .Find(static_cast<int16_t>(
              -std::to_underlying(item::BodyPart::kWeapon)));
  const auto position = static_cast<int16_t>(request.bullet_position);
  const inventory::InventoryItem* slot =
      character.inventory(inventory::InventoryType::kConsume).Find(position);
  const auto* bundle = slot != nullptr
                           ? std::get_if<item::ItemSlotBundle>(&slot->item)
                           : nullptr;
  if (weapon == nullptr || bundle == nullptr ||
      !combat::IsCorrectBulletItem(item::Base(weapon->item).item_id,
                                   bundle->base.item_id)) {
    return;
  }
  const int32_t item_id = bundle->base.item_id;
  const std::expected<inventory::InventoryChange, inventory::InventoryError>
      change = inventory::PlanAddToStack(
          character, inventory::InventoryType::kConsume, position, item_id,
          kExJablinRechargedStars, GetBundleItemMaxPerSlot(character, item_id),
          util::NowUnixMillis());
  if (change) {
    user.inventory().ApplyInventoryChange(*change, false);
  }
}

}  // namespace

LONEMS_SKILL_HANDLER(SkillId::kHermitShadowPartner) {
  ApplyShadowPartner(user, skill, level);
}

// GetNoBulletConsumeItemID 0x14964A0 named a stack whose kind totals the cost
LONEMS_SKILL_HANDLER(SkillId::kHermitShadowStars) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t item_id = request.bullet_item_id;
  if (!item::IsJavelinItem(item_id) || data.bullet_consume() <= 0) {
    util::LogWarn("[Skill] {} Shadow Stars with item {} set nothing",
                  user.character_id(), item_id);
    return;
  }
  const std::expected<inventory::InventoryChange, inventory::InventoryError>
      change = inventory::RemoveItemAcrossStacks(user.character_data(), item_id,
                                                 data.bullet_consume(),
                                                 util::NowUnixMillis());
  if (!change) {
    util::LogWarn(
        "[Skill] {} Shadow Stars with item {} set nothing: fewer than {} "
        "stars",
        user.character_id(), item_id, data.bullet_consume());
    return;
  }
  user.inventory().ApplyInventoryChange(*change, false);
  const stat::TemporaryStatEntry stars =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNoBulletConsume,
                             item_id - constants::kShadowStarsItemBase, skill,
                             level, stat::TemporaryStatClock::now());
  user.buffs().SetTemporaryStat(std::span(&stars, 1));
}

// Its text: a free shot, a star back unless Shadow Stars runs, then LP 622
LONEMS_SKILL_EVENT(SkillId::kHermitExpertThrowingStarHandling,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const field::Field* field = user.field();
  if (field == nullptr || user.dead() || level <= 0 ||
      !IsHittingClawShot(user, attack)) {
    return;
  }
  if (attack.ex_jablin && !user.buffs().temporary_stats().IsSet(
                              CharacterTemporaryStat::kNoBulletConsume)) {
    RechargeShotStar(user, *attack.request);
  }
  if (!user.combat().ex_jablin_granted() &&
      RollSkillProp(*field, skill.GetLevelData(level).prop())) {
    user.combat().GrantExJablin();
  }
}

LONEMS_SKILL_EVENT(SkillId::kHermitVenom, SkillEvent::kAttackResolved) {
  ApplyVenom(user, skill, level, SkillId::kNightLordToxicVenom,
             event.attack_resolved);
}

// Its text: tangles on prop for time (no bosses) and burns for dotTime
LONEMS_ATTACK_HANDLER(SkillId::kHermitShadowWeb) {
  const mob::MobTemporaryStatEntry web{
      .stat = mob::MobStatFlag::kWeb,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  BurnHitMobsOnProp(user, result,
                    SkillBurn{.skill_id = request.skill_id,
                              .lines = std::max<int32_t>(request.hit_count, 1),
                              .dot = skill.dot(),
                              .interval_seconds = skill.dot_interval(),
                              .time_seconds = skill.dot_time(),
                              .max_super_pos = 0,
                              .keep_one_hp = false},
                    std::span(&web, 1), skill.prop(), false);
}

LONEMS_SKILL_EVENT(SkillId::kHermitDarkFlare, SkillEvent::kSummonedAllyHit) {
  ReflectAllyHit(user, skill.GetLevelData(level), event.summoned_ally_hit);
}

}  // namespace lonems::game::skill
