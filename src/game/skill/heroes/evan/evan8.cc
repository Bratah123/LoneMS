#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/character/character_stat.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/job/job.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/magician.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
// FindParty 0x1531470 mirrors its rect while move action bit 0 is clear
constexpr uint8_t kFacingLeftBit = 1;

[[nodiscard]] bool IsFacingLeft(const user::User& user) {
  return (user.position().move_action & kFacingLeftBit) != 0;
}

// CWvsContext::CheckDragonFury 0x16D5BB0 with the MP and max MP just set
[[nodiscard]] int32_t ComputeDragonFury(const user::User& user,
                                        const wz::SkillLevelData& data) {
  const int32_t mmp = user.basic_stat().mmp;
  const int32_t mp = user.character_data().character_stat().mp;
  const auto low = static_cast<int32_t>(int64_t{data.x()} * mmp / kPercent);
  const auto high = static_cast<int32_t>(int64_t{data.y()} * mmp / kPercent);
  return mp < low || mp > high ? 0 : data.damage();
}

[[nodiscard]] bool IsAuraTarget(const user::User& target,
                                const uint32_t owner_id) {
  return target.character_id() == owner_id ||
         (target.party_members().party_id != 0 &&
          target.party_members().FindSlot(owner_id).has_value());
}

}  // namespace

// CheckDragonFury 0x16D5BB0 from OnStatChanged on MP and SetField with reset
LONEMS_SKILL_EVENT(SkillId::kEvan8DragonFury, SkillEvent::kStatChanged) {
  const bool set_field = event.stat_changed.set_field;
  if (!set_field && (event.stat_changed.flags & character::cs::kMp) == 0) {
    return;
  }
  if (!job::IsEvanJob(user.character_data().character_stat().job)) {
    return;
  }
  const int32_t value =
      level > 0 ? ComputeDragonFury(user, skill.GetLevelData(level)) : 0;
  if (set_field) {
    user.ClearSkillValues(skill.skill_id());
  } else if (GetDragonFury(user.skill_values()) == value) {
    return;
  }
  std::ignore =
      user.SetClientCalcDamageValue(skill.skill_id(), kDragonFuryValue, value);
}

// 0xD33741 adds AddDamSkill2 n to every attacker's damage, not only r's
LONEMS_ATTACK_HANDLER(SkillId::kEvan8PhantomImprint) {
  const mob::MobTemporaryStatEntry imprint{
      .stat = mob::MobStatFlag::kAddDamSkill2,
      .value = skill.x(),
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&imprint, 1), kSkillPropAlways, true);
}

LONEMS_SKILL_USE_GATE(SkillId::kEvan8RecoveryAura) {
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

// Each cast replaces the caster's earlier aura
LONEMS_SKILL_HANDLER(SkillId::kEvan8RecoveryAura) {
  field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillRect(data, *request.point, IsFacingLeft(user));
  if (!rect) {
    util::LogWarn("[Skill] {} Recovery Aura level {} has no rect",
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

// Its text: x percent HP and MP per time s, spread over the area's ticks
LONEMS_AFFECTED_AREA_TICK(SkillId::kEvan8RecoveryAura) {
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(area.skill_id);
  if (entry == nullptr || field.user_pool().Find(area.owner_id) == nullptr) {
    field.affected_area_pool().Remove(area.id, false, field.user_pool());
    return;
  }
  const wz::SkillLevelData data = entry->GetLevelData(area.level);
  if (data.x() <= 0) {
    return;
  }
  const int64_t ticks = std::max<int64_t>(
      std::chrono::seconds(data.time()) / constants::kAreaTick, 1);
  for (user::User* target : field.user_pool().users()) {
    if (target == nullptr || target->dead() ||
        !IsAuraTarget(*target, area.owner_id) ||
        !area.rect.Contains(
            {.x = target->position().x, .y = target->position().y})) {
      continue;
    }
    const int64_t hp = std::max<int64_t>(
        int64_t{target->basic_stat().mhp} * data.x() / (kPercent * ticks), 1);
    const int64_t mp = std::max<int64_t>(
        int64_t{target->basic_stat().mmp} * data.x() / (kPercent * ticks), 1);
    target->IncHp(util::ClampToInt32(hp));
    target->IncMp(util::ClampToInt32(mp));
  }
}

LONEMS_SKILL_HANDLER(SkillId::kEvan8OnyxShroud) {
  const stat::TemporaryStatEntry shroud = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kUnknown163, skill.GetLevelData(level).x(), skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&shroud, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kEvan8TeleportMastery) {
  ApplyTeleportMastery(user, skill, level);
}

LONEMS_ATTACK_GATE(SkillId::kEvan8TeleportMastery) {
  return GateTeleportMastery(user, request, skill, now,
                             SkillIdValue(SkillId::kEvan2Teleport), 0);
}

LONEMS_ATTACK_HANDLER(SkillId::kEvan8TeleportMastery) {
  StunTeleportMasteryTargets(user, request, skill, result);
}

}  // namespace lonems::game::skill
