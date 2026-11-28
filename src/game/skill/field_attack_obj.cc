#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/field/field.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "user/combat/user_combat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// The boarding buffs and the airplane's vehicle, each by its reason
struct FieldAttackObjBuff {
  SkillId reason;
  CharacterTemporaryStat stat;
};
constexpr auto kFieldAttackObjBuffs = std::to_array<FieldAttackObjBuff>({
    {.reason = SkillId::kEventCannon1002,
     .stat = CharacterTemporaryStat::kAimBox2D},
    {.reason = SkillId::kEventSealHarpoon,
     .stat = CharacterTemporaryStat::kCursorSniping},
    {.reason = SkillId::kCommonFlyingBattleChairMount1331,
     .stat = CharacterTemporaryStat::kRideVehicle},
});

// SetField keeps a boarding's buff, which the new field has no object for
void ResetFieldAttackObjBuff(user::User& user, const SkillId reason) {
  for (const FieldAttackObjBuff& buff : kFieldAttackObjBuffs) {
    if (buff.reason == reason && user.buffs().temporary_stats().GetReason(
                                     buff.stat) == SkillIdValue(reason)) {
      user.buffs().ResetTemporaryStat(SkillIdValue(reason));
    }
  }
}

void GetOffFieldAttackObj(user::User& user) {
  field::Field* field = user.field();
  if (field != nullptr) {
    field->field_attack_obj_pool().GetOff(
        user.character_id(), field::FieldClock::now(), field->user_pool());
  }
}

}  // namespace

// The installation skills come only from a boarding, never from CP 229
LONEMS_SKILL_USE_GATE(SkillId::kEventCannon1002) {
  return std::string_view("only a boarded cannon gives it");
}

LONEMS_SKILL_USE_GATE(SkillId::kEventSealHarpoon) {
  return std::string_view("only a boarded harpoon gives it");
}

LONEMS_SKILL_USE_GATE(SkillId::kCommonFlyingBattleChairMount1331) {
  return std::string_view("only an airplane's takeoff gives it");
}

// DoActiveSkill 0x154D83A refuses every other skill while boarded
LONEMS_HELD_SKILL_USE_GATE(SkillId::kEventCannon1002) {
  return std::string_view("boarded on a cannon");
}

LONEMS_HELD_SKILL_USE_GATE(SkillId::kEventSealHarpoon) {
  return std::string_view("boarded on a harpoon");
}

// TryDoingBox2DAttack 0x1549670 is the cannon's only attack, a ball's hit
LONEMS_ATTACK_GATE(SkillId::kEventCannon1002) {
  if (!request.box_attack) {
    return combat::AttackGate{.result = combat::AttackGateResult::kRefuse,
                              .reason = "not a cannon ball's box attack"};
  }
  return combat::AttackGate{};
}

// The scope scrolls the camera up to s pixels from the harpoon
LONEMS_ATTACK_GATE(SkillId::kEventSealHarpoon) {
  const field::Field* field = user.field();
  const field::FieldAttackObj* harpoon =
      field != nullptr
          ? field->field_attack_obj_pool().FindBoarded(user.character_id())
          : nullptr;
  if (harpoon == nullptr || harpoon->attack_skill_id != request.skill_id ||
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kCursorSniping) != request.skill_id) {
    return combat::AttackGate{.result = combat::AttackGateResult::kRefuse,
                              .reason = "no sniping from a boarded harpoon"};
  }
  user.combat().SetAttackOrigin(request.skill_id,
                                {.x = static_cast<int16_t>(harpoon->x),
                                 .y = static_cast<int16_t>(harpoon->y)},
                                skill.s());
  return combat::AttackGate{};
}

// DoActiveSkill 0x154E26E allows 95001001 only on the airplane's vehicle
LONEMS_ATTACK_GATE(SkillId::kEventFlyingBattleChairMount) {
  const field::Field* field = user.field();
  if (field == nullptr ||
      !field->field_attack_obj_pool().HasAirplaneRide(user.character_id()) ||
      user.buffs().temporary_stats().GetReason(
          CharacterTemporaryStat::kRideVehicle) !=
          SkillIdValue(SkillId::kCommonFlyingBattleChairMount1331)) {
    return combat::AttackGate{.result = combat::AttackGateResult::kRefuse,
                              .reason = "not on an airplane's vehicle"};
  }
  return combat::AttackGate{.result = combat::AttackGateResult::kAllowFree,
                            .reason = {}};
}

// CMob::ProcessStatReset 0xAEDD41: the harpoon's seal is Freeze with its id
LONEMS_ATTACK_HANDLER(SkillId::kEventSealHarpoon) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    const int32_t sealed_cooltime = mob->mob_template().sealed_cooltime();
    if (sealed_cooltime <= 0 ||
        !field->field_attack_obj_pool().TakeHarpoonSeal(
            target.mob_id, std::chrono::seconds(sealed_cooltime), now)) {
      continue;
    }
    mob::MobTemporaryStatEntry freeze;
    freeze.stat = mob::MobStatFlag::kFreeze;
    freeze.value = kSkillMobStatusActive;
    freeze.reason = request.skill_id;
    freeze.expire = now + std::chrono::seconds(skill.time());
    std::ignore =
        field->SetMobTemporaryStat(target.mob_id, std::span(&freeze, 1), now);
  }
}

// The client cancels the aim after its last shot, and the sniping by a click
LONEMS_SKILL_EVENT(SkillId::kEventCannon1002, SkillEvent::kTemporaryStatEnded) {
  GetOffFieldAttackObj(user);
}

LONEMS_SKILL_EVENT(SkillId::kEventSealHarpoon,
                   SkillEvent::kTemporaryStatEnded) {
  GetOffFieldAttackObj(user);
}

LONEMS_SKILL_EVENT(SkillId::kCommonFlyingBattleChairMount1331,
                   SkillEvent::kTemporaryStatEnded) {
  if (field::Field* field = user.field()) {
    field->field_attack_obj_pool().EndAirplaneRide(user.character_id());
  }
}

LONEMS_SKILL_EVENT(SkillId::kEventCannon1002, SkillEvent::kEnterField) {
  ResetFieldAttackObjBuff(user, SkillId::kEventCannon1002);
}

LONEMS_SKILL_EVENT(SkillId::kEventSealHarpoon, SkillEvent::kEnterField) {
  ResetFieldAttackObjBuff(user, SkillId::kEventSealHarpoon);
}

LONEMS_SKILL_EVENT(SkillId::kCommonFlyingBattleChairMount1331,
                   SkillEvent::kEnterField) {
  ResetFieldAttackObjBuff(user, SkillId::kCommonFlyingBattleChairMount1331);
}

}  // namespace lonems::game::skill
