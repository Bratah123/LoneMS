#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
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
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/rogue/assassin.h"
#include "game/skill/explorer/rogue/rogue.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// CUser::UpdateRepeatSkillEffect 0x1460F70 tests BleedingToxin n for nonzero
constexpr int32_t kBleedingToxinActive = 1;
// Showdown's text: half the bonus on a boss
constexpr int32_t kShowdownBossDivisor = 2;
// FindParty 0x1531470 mirrors its rect while move action bit 0 is clear
constexpr uint8_t kFacingLeftBit = 1;

[[nodiscard]] bool IsFacingLeft(const user::User& user) {
  return (user.position().move_action & kFacingLeftBit) != 0;
}

[[nodiscard]] int32_t HyperValue(const user::User& user, const SkillId hyper,
                                 int32_t (wz::SkillLevelData::*value)() const) {
  const stat::LearnedSkill learned = user.GetLearnedSkill(SkillIdValue(hyper));
  return learned.learned() ? (learned.data().*value)() : 0;
}

[[nodiscard]] SkillBurn MakeTargetBurn(const wz::SkillLevelData& data,
                                       const int32_t skill_id,
                                       const combat::AttackRequest& request) {
  return SkillBurn{.skill_id = skill_id,
                   .lines = std::max<int32_t>(request.hit_count, 1),
                   .dot = data.dot(),
                   .interval_seconds = data.dot_interval(),
                   .time_seconds = data.dot_time(),
                   .max_super_pos = 0,
                   .keep_one_hp = false};
}

}  // namespace

// 4100011's successor, its stars drawn from forceAtom/11/atom/2
LONEMS_SKILL_EVENT(SkillId::kNightLordNightLordMark18,
                   SkillEvent::kAttackResolved) {
  // FORCE_ATOM_INFO nInc picks forceAtom/11/atom/2
  constexpr int32_t kNightLordMarkInc = 2;
  ApplyAssassinMark(user, skill, level, SkillId::kNightLordNightLordMark19,
                    kNightLordMarkInc, event.attack_resolved);
}

LONEMS_SKILL_EVENT(SkillId::kNightLordToxicVenom, SkillEvent::kAttackResolved) {
  ApplyToxicVenom(user, skill, level, event.attack_resolved);
}

LONEMS_SKILL_HANDLER(SkillId::kNightLordDarkHarmony) {
  const stat::TemporaryStatEntry harmony = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kIndiePAD, skill.GetLevelData(level).indie_pad(),
      skill, level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&harmony, 1));
}

LONEMS_SKILL_HANDLER(SkillId::kNightLordBleedDart) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kBleedingToxin,
                             kBleedingToxinActive, skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndiePAD,
                             skill.GetLevelData(level).indie_pad(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

// Its text: while it lasts, attacks bleed the target on prop
LONEMS_SKILL_EVENT(SkillId::kNightLordBleedDart, SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  const stat::TemporaryStatEntry* toxin =
      user.temporary_stats().Get(CharacterTemporaryStat::kBleedingToxin);
  if (level <= 0 || toxin == nullptr || toxin->reason != skill.skill_id() ||
      attack.result == nullptr || attack.request == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  BurnHitMobsOnProp(user, *attack.result,
                    MakeTargetBurn(data, skill.skill_id(), *attack.request), {},
                    data.prop(), true);
}

LONEMS_ATTACK_HANDLER(SkillId::kNightLordSuddenRaid) {
  BurnHitMobsOnProp(user, result,
                    MakeTargetBurn(skill, request.skill_id, request), {},
                    skill.prop(), true);
}

// MobStat Showdown n is also the kill's EXP and drop bonus
LONEMS_ATTACK_HANDLER(SkillId::kNightLordShowdown) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const int32_t bonus =
      skill.x() + HyperValue(user, SkillId::kNightLordShowdownEnhance,
                             &wz::SkillLevelData::x);
  const field::FieldClock::time_point now = field::FieldClock::now();
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || mob == nullptr || mob->dead()) {
      continue;
    }
    const mob::MobTemporaryStatEntry showdown{
        .stat = mob::MobStatFlag::kShowdown,
        .value = mob->IsBossMob() ? bonus / kShowdownBossDivisor : bonus,
        .reason = request.skill_id,
        .expire = now + std::chrono::seconds(skill.time())};
    std::ignore =
        field->SetMobTemporaryStat(target.mob_id, std::span(&showdown, 1), now);
  }
}

LONEMS_SKILL_USE_GATE(SkillId::kNightLordFrailtyCurse) {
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

// Each cast replaces the caster's earlier curse
LONEMS_SKILL_HANDLER(SkillId::kNightLordFrailtyCurse) {
  field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillRect(data, *request.point, IsFacingLeft(user));
  if (!rect) {
    util::LogWarn("[Skill] {} Frailty Curse level {} has no rect",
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

// Mobs inside lose PAD and DEF percent and speed, bosses only with 4120048
LONEMS_AFFECTED_AREA_TICK(SkillId::kNightLordFrailtyCurse) {
  const user::User* owner = field.user_pool().Find(area.owner_id);
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(area.skill_id);
  if (owner == nullptr || entry == nullptr) {
    return;
  }
  const wz::SkillLevelData data = entry->GetLevelData(area.level);
  const bool bosses = owner
                          ->GetLearnedSkill(SkillIdValue(
                              SkillId::kNightLordFrailtyCurseBossRush))
                          .learned();
  const field::FieldClock::time_point expire =
      now + constants::kFrailtyCurseStatTime;
  const std::array stats = {
      mob::MobTemporaryStatEntry{
          .stat = mob::MobStatFlag::kPAD,
          .value = data.x() + HyperValue(*owner,
                                         SkillId::kNightLordFrailtyCurseEnhance,
                                         &wz::SkillLevelData::x),
          .reason = area.skill_id,
          .expire = expire},
      mob::MobTemporaryStatEntry{
          .stat = mob::MobStatFlag::kPDR,
          .value = data.z() + HyperValue(*owner,
                                         SkillId::kNightLordFrailtyCurseEnhance,
                                         &wz::SkillLevelData::z),
          .reason = area.skill_id,
          .expire = expire},
      mob::MobTemporaryStatEntry{
          .stat = mob::MobStatFlag::kSpeed,
          .value =
              data.y() + HyperValue(*owner, SkillId::kNightLordFrailtyCurseSlow,
                                    &wz::SkillLevelData::y),
          .reason = area.skill_id,
          .expire = expire},
  };
  std::array<field::ObjectId, combat::kMaxAttackTargets> inside{};
  size_t count = 0;
  const auto limit = std::min(
      static_cast<size_t>(std::max(data.mob_count(), 0)), inside.size());
  for (size_t index = 0; index < field.mob_pool().size() && count < limit;
       ++index) {
    const mob::Mob& mob = field.mob_pool().mobs()[index];
    if (mob.dead() || (!bosses && mob.IsBossMob()) ||
        !area.rect.Contains(field::FieldPoint{.x = mob.x(), .y = mob.y()})) {
      continue;
    }
    inside[count++] = mob.object_id();
  }
  for (const field::ObjectId mob_id : std::span(inside).first(count)) {
    std::ignore = field.SetMobTemporaryStat(mob_id, stats, now);
  }
}

LONEMS_SKILL_HANDLER(SkillId::kNightLordMapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kNightLordEpicAdventure) {
  ApplyEpicAdventure(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kNightLordHeroWill) { CureMobDiseases(user); }

}  // namespace lonems::game::skill
