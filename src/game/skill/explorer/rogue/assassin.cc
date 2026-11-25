#include "game/skill/explorer/rogue/assassin.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>
#include <utility>

#include "game/character/character_data.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/inventory/inventory.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/user.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

constexpr int32_t kFullCircleDegrees = 360;
// The most stars one marked mob sends, above 4120018's bulletCount of 4
constexpr size_t kMaxMarkStars = 8;
// Effect.wz CharacterEff.img/forceAtom/11/info first and second impact ranges
constexpr int32_t kMarkStarImpactMin = 3;
constexpr int32_t kMarkStarImpactMax = 5;
// FORCE_ATOM_INFO ptStart, which no trace saw set for a mob's rect start
constexpr int32_t kUnknownMarkStarStartX = 0;
constexpr int32_t kUnknownMarkStarStartY = 0;
// CForceAtom+228, the hits one star may land
constexpr int32_t kMarkStarMaxHitCount = 1;

struct MarkedMob {
  uint32_t id = 0;
  int16_t x = 0;
  int16_t y = 0;
};

struct StarTarget {
  uint32_t id = 0;
  int64_t distance_squared = 0;
};

// The nearest live mobs within range of the marked one, the mob itself alone
[[nodiscard]] size_t PickStarTargets(const field::Field& field,
                                     const MarkedMob& marked,
                                     const int32_t range,
                                     std::span<uint32_t> targets) {
  std::array<StarTarget, kMaxMarkStars> nearest{};
  size_t count = 0;
  const int64_t range_squared = int64_t{range} * range;
  for (size_t index = 0; index < field.mob_pool().size(); ++index) {
    const mob::Mob& mob = field.mob_pool().mobs()[index];
    if (mob.dead() || mob.object_id() == marked.id) {
      continue;
    }
    const int64_t dx = int64_t{mob.x()} - marked.x;
    const int64_t dy = int64_t{mob.y()} - marked.y;
    const int64_t distance = dx * dx + dy * dy;
    if (distance > range_squared) {
      continue;
    }
    const size_t limit = std::min(targets.size(), nearest.size());
    if (count == limit && distance >= nearest[count - 1].distance_squared) {
      continue;
    }
    size_t slot = std::min(count, limit - 1);
    count = std::min(count + 1, limit);
    while (slot > 0 && nearest[slot - 1].distance_squared > distance) {
      nearest[slot] = nearest[slot - 1];
      --slot;
    }
    nearest[slot] = {.id = mob.object_id(), .distance_squared = distance};
  }
  if (count == 0) {
    targets[0] = marked.id;
    return 1;
  }
  for (size_t index = 0; index < count; ++index) {
    targets[index] = nearest[index].id;
  }
  return count;
}

// The shot's own star, else the first one held, 0 when none is
[[nodiscard]] int32_t FindMarkStarItem(
    const character::CharacterData& character,
    const combat::AttackRequest& request) {
  const int32_t shot = combat::GetBulletItemId(character, request);
  if (item::IsJavelinItem(shot)) {
    return shot;
  }
  const inventory::Inventory& consume =
      character.inventory(inventory::InventoryType::kConsume);
  for (int16_t position = 1;
       std::cmp_less_equal(position, consume.slot_count()); ++position) {
    const inventory::InventoryItem* slot = consume.Find(position);
    if (slot != nullptr &&
        item::IsJavelinItem(item::Base(slot->item).item_id)) {
      return item::Base(slot->item).item_id;
    }
  }
  return 0;
}

void DetonateMark(user::User& user, const field::Field& field,
                  const wz::SkillLevelData& data, const SkillId atom_skill,
                  const int32_t inc, const MarkedMob& marked,
                  const int32_t star_item_id,
                  const std::chrono::steady_clock::time_point now) {
  const auto stars = static_cast<size_t>(
      std::clamp<int32_t>(data.bullet_count(), 1, kMaxMarkStars));
  std::array<uint32_t, kMaxMarkStars> target_ids{};
  const size_t target_count = PickStarTargets(
      field, marked, data.range(), std::span(target_ids).first(stars));
  util::Rng* rng = field.rng();
  if (rng == nullptr) {
    return;
  }
  std::array<combat::ForceAtomInfo, kMaxMarkStars> atoms{};
  for (size_t index = 0; index < stars; ++index) {
    atoms[index] = combat::ForceAtomInfo{
        .key = 0,
        .inc = inc,
        .first_impact = rng->NextInt(kMarkStarImpactMin, kMarkStarImpactMax),
        .second_impact = rng->NextInt(kMarkStarImpactMin, kMarkStarImpactMax),
        .angle = static_cast<int32_t>(index) * kFullCircleDegrees /
                 static_cast<int32_t>(stars),
        .start_delay = constants::kMarkStarStartDelay,
        .start_x = kUnknownMarkStarStartX,
        .start_y = kUnknownMarkStarStartY,
        .create_time = 0,
        .max_hit_count = kMarkStarMaxHitCount};
  }
  const combat::ForceAtomRect rect{
      .left = marked.x - constants::kMarkStarRectHalf,
      .top = marked.y - constants::kMarkStarRectHalf,
      .right = marked.x + constants::kMarkStarRectHalf,
      .bottom = marked.y + constants::kMarkStarRectHalf};
  user.force_atom().IssueMobForceAtoms(
      SkillIdValue(atom_skill), marked.id,
      std::span<const uint32_t>(target_ids).first(target_count),
      std::span(atoms).first(stars), rect, star_item_id, now);
}

[[nodiscard]] mob::BurnedInfo MakeMarkBurn(
    const uint32_t character_id, const int32_t skill_id,
    const wz::SkillLevelData& data,
    const std::chrono::steady_clock::time_point now) {
  const auto interval =
      static_cast<int32_t>(constants::kMarkBurnInterval.count());
  const int32_t duration =
      std::max(data.dot_time(), 1) * util::kMillisPerSecond32;
  return mob::BurnedInfo{.character_id = character_id,
                         .skill_id = skill_id,
                         .damage = constants::kMarkBurnDamage,
                         .interval = interval,
                         .end = now + std::chrono::milliseconds(duration),
                         .dot_animation = interval + duration,
                         .dot_count = duration / interval,
                         .super_pos = 0,
                         .max_super_pos = 0};
}

}  // namespace

// The mark is a burn of the passive (CMob::DotDamageUpdate 0xAD4240)
void ApplyAssassinMark(user::User& user, const wz::SkillEntry& mark,
                       const int32_t level, const SkillId atom_skill,
                       const int32_t inc,
                       const SkillEventData::AttackResolved& attack) {
  field::Field* field = user.field();
  if (field == nullptr || user.dead() || level <= 0 ||
      attack.result == nullptr || attack.request == nullptr ||
      combat::IsServerForceAtomSkill(attack.skill_id)) {
    return;
  }
  const wz::SkillLevelData data = mark.GetLevelData(level);
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const uint32_t owner = user.character_id();
  // CForceAtom::CreateForceAtom 0x8A52B0 draws the atoms with this item
  const int32_t star_item_id =
      FindMarkStarItem(user.character_data(), *attack.request);
  std::array<uint32_t, combat::kMaxAttackTargets> detonated{};
  size_t detonated_count = 0;
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    if (user.field() != field) {
      return;
    }
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (star_item_id == 0 || target.killed || target.damage <= 0 ||
        mob == nullptr || mob->dead() ||
        mob->FindBurn(owner, mark.skill_id(), now) == nullptr) {
      continue;
    }
    const MarkedMob marked{.id = target.mob_id, .x = mob->x(), .y = mob->y()};
    std::ignore =
        field->RemoveMobBurned(target.mob_id, owner, mark.skill_id(), now);
    detonated[detonated_count++] = target.mob_id;
    DetonateMark(user, *field, data, atom_skill, inc, marked, star_item_id,
                 now);
  }
  const std::span<const uint32_t> done =
      std::span(detonated).first(detonated_count);
  ForEachLiveHitMob(
      *field, *attack.result, HitDamage::kDamaged,
      [&](const combat::AttackTargetResult& target, const mob::Mob& mob) {
        if (std::ranges::contains(done, target.mob_id) ||
            mob.FindBurn(owner, mark.skill_id(), now) != nullptr ||
            !RollSkillProp(*field, data.prop())) {
          return;
        }
        std::ignore = field->SetMobBurned(
            target.mob_id, MakeMarkBurn(owner, mark.skill_id(), data, now),
            now);
      });
}

LONEMS_SKILL_HANDLER(SkillId::kAssassinClawBooster) {
  ApplyWeaponBooster(user, skill, level);
}

// 4120018 replaces it once learned
LONEMS_SKILL_EVENT(SkillId::kAssassinAssassinMark11,
                   SkillEvent::kAttackResolved) {
  if (user.skills()
          .GetLearnedSkill(SkillIdValue(SkillId::kNightLordNightLordMark18))
          .learned()) {
    return;
  }
  // FORCE_ATOM_INFO nInc picks forceAtom/11/atom/1
  constexpr int32_t kAssassinMarkInc = 1;
  ApplyAssassinMark(user, skill, level, SkillId::kAssassinAssassinMark12,
                    kAssassinMarkInc, event.attack_resolved);
}

}  // namespace lonems::game::skill
