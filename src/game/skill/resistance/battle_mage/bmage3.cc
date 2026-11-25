#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/bonus_attack_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/resistance/battle_mage/battle_mage.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int32_t kDarkShock = SkillIdValue(SkillId::kBMage3DarkShock1016);
constexpr int32_t kDarkShockBonus = SkillIdValue(SkillId::kBMage3DarkShock20);
constexpr int32_t kCombatTeleport = SkillIdValue(SkillId::kBMageCombatTeleport);
// The landing snaps to a foothold a few pixels past Combat Teleport's x / y
constexpr int32_t kDarkShockPathSlack = 20;

// TryRegisterTeleport 0x14D2402 tests DarkLighting n above 0
constexpr int32_t kDarkShockOn = 1;
// DecodeTemporary 0xD29020 bit 54 n -> +1040, MDamageForPvM tests above 0
constexpr int32_t kDarkLightningMark = 1;
// MobStat::DecodeTemporary 0xD29020 bit 54 trailer u32 -> +1052, the owner
constexpr size_t kDarkLightningOwnerExtra = 0;

// The mob's emblem when the user left it, nullptr for none or another's
[[nodiscard]] const mob::MobTemporaryStatEntry* FindOwnEmblem(
    const user::User& user, const field::Field& field,
    const combat::AttackTargetResult& target) {
  const mob::Mob* mob =
      target.killed ? nullptr : field.mob_pool().Find(target.mob_id);
  const mob::MobTemporaryStatEntry* emblem =
      mob == nullptr || mob->dead()
          ? nullptr
          : mob->GetTemporaryStat(mob::MobStatFlag::kDarkLightning);
  return emblem != nullptr && emblem->value > 0 &&
                 static_cast<uint32_t>(
                     emblem->extra[kDarkLightningOwnerExtra]) ==
                     user.character_id()
             ? emblem
             : nullptr;
}

}  // namespace

// Its text: Dark Chain and Battle Burst never replace a Dark Shock emblem
void SetDarknessEmblem(const user::User& user,
                       const combat::AttackResult& result,
                       const int32_t reason) {
  const stat::LearnedSkill shock = user.skills().GetLearnedSkill(kDarkShock);
  field::Field* field = user.field();
  if (!shock.learned() || field == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  mob::MobTemporaryStatEntry emblem{
      .stat = mob::MobStatFlag::kDarkLightning,
      .value = kDarkLightningMark,
      .reason = reason,
      .expire = now + std::chrono::seconds(shock.data().time())};
  emblem.extra[kDarkLightningOwnerExtra] =
      static_cast<int32_t>(user.character_id());
  ForEachLiveHitMob(
      *field, result, HitDamage::kDamaged,
      [&](const combat::AttackTargetResult& target, const mob::Mob& mob) {
        const mob::MobTemporaryStatEntry* held =
            mob.GetTemporaryStat(mob::MobStatFlag::kDarkLightning);
        if (reason != kDarkShock && held != nullptr &&
            held->reason == kDarkShock) {
          return;
        }
        std::ignore = field->SetMobTemporaryStat(target.mob_id,
                                                 std::span(&emblem, 1), now);
      });
}

LONEMS_SKILL_HANDLER(SkillId::kBMage3BlueAura) {
  CastBMageAura(user, skill, level);
}

// DoActiveSkill casts the toggle, CP 230 ends it
LONEMS_SKILL_HANDLER(SkillId::kBMage3DarkShock1016) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry shock = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kDarkLighting, kDarkShockOn, skill, level, now);
  HoldUntilToggledOff(shock, now);
  user.buffs().SetTemporaryStat(std::span(&shock, 1));
}

// TryRegisterTeleport 0x14D2402 attacks only while DarkLighting is on
LONEMS_ATTACK_GATE(SkillId::kBMage3DarkShock1016) {
  if (user.buffs().temporary_stats().GetValue(
          CharacterTemporaryStat::kDarkLighting) <= 0) {
    return combat::AttackGate{.result = combat::AttackGateResult::kRefuse,
                              .reason = "Dark Shock is off"};
  }
  const stat::LearnedSkill teleport =
      user.skills().GetLearnedSkill(kCombatTeleport);
  if (!request.teleport_start || !request.has_user_position ||
      !teleport.learned() ||
      std::abs(request.teleport_start->x - request.user_x) >
          teleport.data().x() + kDarkShockPathSlack ||
      std::abs(request.teleport_start->y - request.user_y) >
          teleport.data().y() + kDarkShockPathSlack) {
    return combat::AttackGate{.result = combat::AttackGateResult::kRefuse,
                              .reason = "start beyond Combat Teleport's range"};
  }
  return combat::AttackGate{};
}

LONEMS_ATTACK_HANDLER(SkillId::kBMage3DarkShock1016) {
  SetDarknessEmblem(user, result, request.skill_id);
}

LONEMS_ATTACK_HANDLER(SkillId::kBMage3BattleBurst) {
  SetDarknessEmblem(user, result, request.skill_id);
}

// Its text: an attack on an emblem holder adds 32110020 through LP 723
LONEMS_SKILL_EVENT(SkillId::kBMage3DarkShock1016, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const field::Field* field = user.field();
  const wz::SkillEntry* bonus = wz::SkillInfo::Get().GetSkill(kDarkShockBonus);
  if (level <= 0 || attack.result == nullptr || field == nullptr ||
      bonus == nullptr || user.dead() || attack.skill_id == kDarkShock ||
      attack.skill_id == kDarkShockBonus) {
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  std::array<uint32_t, constants::kMaxBonusAttackMobs> mobs{};
  size_t count = 0;
  for (const combat::AttackTargetResult& target :
       attack.result->target_list()) {
    if (count == mobs.size()) {
      break;
    }
    if (target.damage <= 0 || FindOwnEmblem(user, *field, target) == nullptr ||
        user.combat().HasBonusAttackOn(kDarkShockBonus, target.mob_id, now)) {
      continue;
    }
    mobs[count++] = target.mob_id;
  }
  if (count > 0) {
    std::ignore = user.combat().RequestBonusAttack(
        kDarkShockBonus, std::span(mobs).first(count),
        bonus->GetLevelData(level).attack_count(), now);
  }
}

// Its text: the bonus uses up the emblems Dark Shock itself left
LONEMS_ATTACK_HANDLER(SkillId::kBMage3DarkShock20) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  mob::MobStatFlags flags;
  flags.Set(mob::MobStatFlag::kDarkLightning);
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::MobTemporaryStatEntry* emblem =
        FindOwnEmblem(user, *field, target);
    if (emblem != nullptr && emblem->reason == kDarkShock) {
      std::ignore = field->ResetMobTemporaryStat(target.mob_id, flags, now);
    }
  }
}

}  // namespace lonems::game::skill
