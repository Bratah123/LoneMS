#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/rogue/rogue.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// The SkillValues slot of 4221014 holding its last accepted steady millis
constexpr size_t kAssassinateTimeValue = 0;
// The SkillValues slot of 4221054 mirroring CUserLocal+55236
constexpr size_t kFlipTheCoinEnabledValue = 0;
// FindParty 0x1531470 mirrors its rect while move action bit 0 is clear
constexpr uint8_t kFacingLeftBit = 1;
// KillingPoint sends no r. 4221014 is no buff, so no CP 230 can end it
constexpr SkillId kBodyCountReason = SkillId::kShadowerAssassinate1014;

[[nodiscard]] bool IsFacingLeft(const user::User& user) {
  return (user.position().move_action & kFacingLeftBit) != 0;
}

[[nodiscard]] bool DamagedLiveTarget(const combat::AttackResult& result) {
  return std::ranges::any_of(result.target_list(),
                             [](const combat::AttackTargetResult& target) {
                               return target.damage > 0 && !target.killed;
                             });
}

[[nodiscard]] int32_t GetBodyCount(const user::User& user) {
  return user.temporary_stats().GetValue(CharacterTemporaryStat::kKillingPoint);
}

// KillingPoint (227) is one u8 the server alone sets, LP 46 at 0
void SetBodyCount(user::User& user, const int32_t count) {
  if (count == GetBodyCount(user)) {
    return;
  }
  if (count <= 0) {
    user.ResetTemporaryStat(SkillIdValue(kBodyCountReason));
    return;
  }
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry body_count{
      .stat = CharacterTemporaryStat::kKillingPoint,
      .value = count,
      .reason = SkillIdValue(kBodyCountReason),
      .duration_ms = 0,
      .expire = now,
      .start = now,
      .extra = stat::GetResetTemporaryStatExtra(
          CharacterTemporaryStat::kKillingPoint)};
  HoldUntilToggledOff(body_count, now);
  user.SetTemporaryStat(std::span(&body_count, 1));
}

[[nodiscard]] bool IsFlipTheCoinEnabled(const user::User& user) {
  return user.skill_values().Get(SkillIdValue(SkillId::kShadowerFlipOfTheCoin),
                                 kFlipTheCoinEnabledValue) != 0;
}

void SetFlipTheCoinEnabled(user::User& user, const bool enabled) {
  std::ignore =
      user.SetSkillValue(SkillIdValue(SkillId::kShadowerFlipOfTheCoin),
                         kFlipTheCoinEnabledValue, enabled ? 1 : 0);
  user.socket().SendPacket(net::packets::user::SetFlipTheCoinEnabled(enabled));
}

}  // namespace

// Its text: skill attacks other than Assassinate add one, up to the cap
LONEMS_SKILL_EVENT(SkillId::kShadowerShadowerInstinct,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (level <= 0 || user.dead() || attack.skill_id == 0 ||
      attack.result == nullptr ||
      attack.skill_id == SkillIdValue(SkillId::kShadowerAssassinate1014) ||
      attack.skill_id == SkillIdValue(SkillId::kShadowerAssassinate1016) ||
      !DamagedLiveTarget(*attack.result)) {
    return;
  }
  SetBodyCount(user,
               std::min(GetBodyCount(user) + 1, constants::kMaxBodyCount));
}

// Its text: Weapon ATT x plus kp per Body Count point, which it uses up
LONEMS_SKILL_HANDLER(SkillId::kShadowerShadowerInstinct) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t count = GetBodyCount(user);
  const stat::TemporaryStatEntry instinct = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndiePAD, data.x() + (data.kp() * count), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&instinct, 1));
  SetBodyCount(user, 0);
}

LONEMS_ATTACK_HANDLER(SkillId::kShadowerAssassinate1014) {
  std::ignore = user.SetSkillValue(request.skill_id, kAssassinateTimeValue,
                                   util::NowSteadyMillis());
}

// 4221014 exceedInfo: the finisher only within its window
LONEMS_ATTACK_GATE(SkillId::kShadowerAssassinate1016) {
  using combat::AttackGate;
  using combat::AttackGateResult;
  const int64_t first = user.skill_values().Get(
      SkillIdValue(SkillId::kShadowerAssassinate1014), kAssassinateTimeValue);
  if (first == 0 ||
      util::NowSteadyMillis() - first > constants::kAssassinateWindow.count()) {
    return AttackGate{.result = AttackGateResult::kRefuse,
                      .reason = "no 4221014 within its window"};
  }
  return {};
}

// Its text: the finisher uses the Body Count and ends Dark Sight
LONEMS_ATTACK_HANDLER(SkillId::kShadowerAssassinate1016) {
  std::ignore =
      user.SetSkillValue(SkillIdValue(SkillId::kShadowerAssassinate1014),
                         kAssassinateTimeValue, 0);
  if (std::ranges::any_of(result.target_list(),
                          [](const combat::AttackTargetResult& target) {
                            return target.damage > 0;
                          })) {
    SetBodyCount(user, 0);
  }
  if (user.temporary_stats().IsSet(CharacterTemporaryStat::kDarkSight)) {
    user.ResetTemporaryStat(
        user.temporary_stats().GetReason(CharacterTemporaryStat::kDarkSight));
  }
}

// Its text: stuns on prop for time, not bosses
LONEMS_ATTACK_HANDLER(SkillId::kShadowerBoomerangStab) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

LONEMS_ATTACK_HANDLER(SkillId::kShadowerSuddenRaid) {
  BurnHitMobsOnProp(user, result,
                    SkillBurn{.skill_id = request.skill_id,
                              .lines = std::max<int32_t>(request.hit_count, 1),
                              .dot = skill.dot(),
                              .interval_seconds = skill.dot_interval(),
                              .time_seconds = skill.dot_time(),
                              .max_super_pos = 0,
                              .keep_one_hp = false},
                    {}, skill.prop(), true);
}

LONEMS_SKILL_EVENT(SkillId::kShadowerToxicVenom, SkillEvent::kAttackResolved) {
  ApplyToxicVenom(user, skill, level, event.attack_resolved);
}

LONEMS_SKILL_USE_GATE(SkillId::kShadowerSmokescreen) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return std::string_view("no field or no cast point");
  }
  if (std::abs(request.point->x - user.position().x) >
          constants::kCastPointSlack ||
      std::abs(request.point->y - user.position().y) >
          constants::kCastPointSlack) {
    return std::string_view("the cast point is far from the user");
  }
  if (field->affected_area_pool().CountOwned(user.character_id(),
                                             skill.skill_id()) == 0 &&
      field->affected_area_pool().areas().size() >=
          constants::kMaxAreasPerField) {
    return std::string_view("the field holds its most affected areas");
  }
  return std::nullopt;
}

// IsSmokeAreaByPoint 0x4BB950: the client skips mob hits in its party's smoke
LONEMS_SKILL_HANDLER(SkillId::kShadowerSmokescreen) {
  field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillRect(data, *request.point, IsFacingLeft(user));
  if (!rect) {
    util::LogWarn("[Skill] {} Smokescreen level {} has no rect",
                  user.character_id(), level);
    return;
  }
  field::AffectedAreaPool& pool = field->affected_area_pool();
  while (const std::optional<field::ObjectId> earlier =
             pool.FindOldestOwned(user.character_id(), skill.skill_id())) {
    pool.Remove(*earlier, false, field->user_pool());
  }
  const field::AffectedAreaClock::time_point now =
      field::AffectedAreaClock::now();
  field::AffectedArea area;
  area.type = field::AffectedAreaType::kUserSkill;
  area.owner_id = user.character_id();
  area.skill_id = skill.skill_id();
  area.level = static_cast<uint8_t>(level);
  area.rect = *rect;
  area.x = static_cast<int16_t>(request.point->x);
  area.y = static_cast<int16_t>(request.point->y);
  area.created = now;
  area.expires = now + std::chrono::seconds(data.time());
  std::ignore = pool.Create(area, field->user_pool());
}

// Its text: usable only after a critical. LP 659 1 lets the client cast it
LONEMS_SKILL_EVENT(SkillId::kShadowerFlipOfTheCoin,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (level <= 0 || user.dead() || attack.result == nullptr ||
      IsFlipTheCoinEnabled(user) ||
      user.temporary_stats().GetValue(CharacterTemporaryStat::kFlipTheCoin) >=
          skill.GetLevelData(level).y() ||
      std::ranges::none_of(attack.result->target_list(),
                           [](const combat::AttackTargetResult& target) {
                             return target.critical && target.damage > 0 &&
                                    !target.killed;
                           })) {
    return;
  }
  SetFlipTheCoinEnabled(user, true);
}

// The client rebuilds CUserLocal, and +55236 with it, in every new field
LONEMS_SKILL_EVENT(SkillId::kShadowerFlipOfTheCoin, SkillEvent::kEnterField) {
  if (IsFlipTheCoinEnabled(user)) {
    SetFlipTheCoinEnabled(user, false);
  }
}

// DoActiveSkill 0x154C6A4 refuses 4221054 while CUserLocal+55236 is 0
LONEMS_SKILL_USE_GATE(SkillId::kShadowerFlipOfTheCoin) {
  if (!IsFlipTheCoinEnabled(user)) {
    return std::string_view("no critical since the last flip");
  }
  return std::nullopt;
}

// Each cast adds a stack up to y: crit x, indieDamR and the damage cap each
LONEMS_SKILL_HANDLER(SkillId::kShadowerFlipOfTheCoin) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const int32_t stacks = std::clamp(
      user.temporary_stats().GetValue(CharacterTemporaryStat::kFlipTheCoin) + 1,
      1, std::max(data.y(), 1));
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kFlipTheCoin, stacks,
                             skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kCriticalBuff,
                             stacks * data.x(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             stacks * data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMaxDamageOver,
                             stacks * data.indie_max_damage_over(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
  SetFlipTheCoinEnabled(user, false);
}

LONEMS_SKILL_HANDLER(SkillId::kShadowerMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kShadowerEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kShadowerHeroWill) { CureMobDiseases(user); }

}  // namespace lonems::game::skill
