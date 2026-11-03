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
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/archer/archer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/magician/cleric.h"
#include "game/skill/explorer/warrior/page.h"
#include "game/skill/explorer/warrior/warrior.h"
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
#include "util/time.h"
#include "world/party/party.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

constexpr int64_t kPercent = 100;
constexpr int64_t kMillisPerSecond = 1000;
// FindParty 0x1531470 mirrors its rect while move action bit 0 is clear
constexpr uint8_t kFacingLeftBit = 1;
// DoActiveSkill_TownPortal 0x153B4B0: CField+860 bit 0x8 -> StringPool 1180
constexpr int32_t kTownPortalFieldLimit = 0x8;
// 0x1544020: CField+860 bit 0x2 refuses Holy Fountain
constexpr int32_t kRecoveryAreaFieldLimit = 0x2;
// DoActiveSkill_TownPortal 0x153B4B0 via 0x7810C0: (field / 1000000) % 100 == 9
constexpr int32_t kEventFieldDivisor = 1'000'000;
constexpr int32_t kEventFieldModulus = 100;
constexpr int32_t kEventFieldGroup = 9;
// Map.wz start points and town door points, which no one walks into
constexpr int32_t kStartPointPortalType = 0;
constexpr int32_t kTownPortalPointType = 6;
// CPortalList::FindPortal 0xBD6310 reaches 50 above and below the portal
constexpr int32_t kFindPortalHalfHeight = 50;
// The 2311009 SkillValues slots of each holder: blocked hits, lockout end
constexpr size_t kHolyMagicShellBlockedValue = 0;
constexpr size_t kHolyMagicShellLockoutValue = 1;
// The 2311011 SkillValues slot of each user: its last fountain use
constexpr size_t kHolyFountainLastUseValue = 0;

[[nodiscard]] bool IsFacingLeft(const user::User& user) {
  return (user.position().move_action & kFacingLeftBit) != 0;
}

[[nodiscard]] bool IsNearUser(const user::User& user,
                              const field::FieldPoint point,
                              const int32_t slack) {
  return std::abs(point.x - user.position().x) <= slack &&
         std::abs(point.y - user.position().y) <= slack;
}

[[nodiscard]] bool IsNearPortal(const wz::FieldTemplate& field,
                                const field::FieldPoint point,
                                const int32_t range) {
  return std::ranges::any_of(field.portals(), [&](const wz::Portal& portal) {
    return portal.type != kStartPointPortalType &&
           portal.type != kTownPortalPointType &&
           std::abs(point.x - portal.x) <= range &&
           std::abs(point.y - portal.y) <= kFindPortalHalfHeight;
  });
}

[[nodiscard]] bool HasMobDisease(const user::User& user) {
  return std::ranges::any_of(user.temporary_stats().entries(),
                             mob::IsMobDiseaseEntry);
}

void HealPercentOfMax(user::User& user, const int64_t percent) {
  const int64_t amount = int64_t{user.basic_stat().mhp} * percent / kPercent;
  if (amount > 0 && !user.dead()) {
    user.IncHp(util::ClampToInt32(amount));
  }
}

// Dispel's text: each listed mob in the rect loses its buffs on a prop roll
void DispelMobs(const user::User& user, field::Field& field,
                const wz::SkillLevelData& data,
                const SkillUseRequest& request) {
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, {.x = user.position().x, .y = user.position().y},
      IsFacingLeft(user));
  if (!rect) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  int32_t count = 0;
  for (const uint32_t mob_id : request.target_mobs.list()) {
    if (count >= data.mob_count()) {
      break;
    }
    const mob::Mob* mob = field.mob_pool().Find(mob_id);
    if (mob == nullptr || mob->dead() ||
        !rect->Contains({.x = mob->x(), .y = mob->y()}, kSkillTargetMobSlack)) {
      continue;
    }
    ++count;
    if (RollSkillProp(field, data.prop())) {
      std::ignore =
          field.ResetMobTemporaryStat(mob_id, GetMobBuffStats(*mob), now);
    }
  }
}

[[nodiscard]] bool IsHolyMagicShellFree(const user::User& target) {
  return target.skill_values().Get(SkillIdValue(SkillId::kPriestHolyMagicShell),
                                   kHolyMagicShellLockoutValue) <=
         util::NowSteadyMillis();
}

// Its text: z percent HP, then no new shell for y s, from any caster
void OnHolyMagicShellApplied(user::User& target, const wz::SkillEntry& skill,
                             const int32_t level) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  HealPercentOfMax(target, data.z());
  std::ignore =
      target.SetSkillValue(skill.skill_id(), kHolyMagicShellBlockedValue, 0);
  std::ignore = target.SetSkillValue(
      skill.skill_id(), kHolyMagicShellLockoutValue,
      util::NowSteadyMillis() + (int64_t{data.y()} * kMillisPerSecond));
}

}  // namespace

// The cure and the mob buff removal each roll prop per target
LONEMS_SKILL_HANDLER(SkillId::kPriestDispel) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  constexpr size_t kMembers = world::party::kMaxPartyMembers;
  std::array<user::User*, kMembers + 1> targets{};
  targets[0] = &user;
  const size_t members = FindPartySkillTargets(
      user, skill, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits),
      std::span(targets).subspan<1, kMembers>());
  size_t cured = 0;
  for (user::User* target : std::span(targets).first(members + 1)) {
    if (HasMobDisease(*target) && RollSkillProp(*field, data.prop())) {
      CureMobDiseases(*target);
      ++cured;
    }
  }
  ShareTemporaryStats(user, skill, level,
                      std::span(targets).subspan(1, members), {});
  DispelMobs(user, *field, data, request);
  const int32_t protection = SkillIdValue(SkillId::kPriestDivineProtection);
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const int64_t left = std::chrono::ceil<std::chrono::seconds>(
                           user.SkillCooltimeLeft(protection, now))
                           .count();
  if (cured > 0 && left > 0) {
    user.SetSkillCooltime(
        protection,
        util::ClampToInt32(std::max<int64_t>(
            left - (int64_t{data.time()} * static_cast<int64_t>(cured)), 0)),
        now);
  }
  util::LogDebug("[Skill] {} Dispel cured {} of {} users", user.character_id(),
                 cured, members + 1);
}

LONEMS_SKILL_USE_GATE(SkillId::kPriestMysticDoor) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return std::string_view("no field or no cast point");
  }
  const wz::FieldTemplate& map = field->field_template();
  const int32_t town = map.return_map();
  if ((map.field_limit() & kTownPortalFieldLimit) != 0) {
    return std::string_view("the field forbids Mystic Door");
  }
  if ((field->field_id() / kEventFieldDivisor) % kEventFieldModulus ==
      kEventFieldGroup) {
    return std::string_view("an event field");
  }
  if (field->instance() != nullptr) {
    return std::string_view("an instanced field");
  }
  if (!IsNearUser(user, *request.point, constants::kTownPortalCastSlack)) {
    return std::string_view("the cast point is far from the user");
  }
  if (IsNearPortal(map, *request.point, constants::kTownPortalPortalDistance)) {
    return std::string_view("a portal is near the cast point");
  }
  if (town == field->field_id() ||
      std::cmp_equal(town, world::party::kNoFieldId) ||
      wz::FieldInfo::Get().GetField(town) == nullptr) {
    return std::string_view("the field returns to no other field");
  }
  return std::nullopt;
}

// The door leads to the field's returnMap, as a return scroll does
LONEMS_SKILL_HANDLER(SkillId::kPriestMysticDoor) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  user.OpenTownPortal(skill.skill_id(), field->field_template().return_map(),
                      *request.point,
                      std::chrono::seconds(skill.GetLevelData(level).time()));
}

// No client code reads the three hypers, so the server picks their stats
LONEMS_SKILL_HANDLER(SkillId::kPriestHolySymbol) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, 4> shared{};
  size_t shared_count = 0;
  shared[shared_count++] = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kHolySymbol, data.x(), skill, level, now);
  const stat::LearnedSkill preparation =
      user.GetLearnedSkill(SkillIdValue(SkillId::kBishopHolySymbolPreparation));
  if (preparation.learned()) {
    shared[shared_count++] =
        MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieAsrR,
                               preparation.data().asr_r(), skill, level, now);
    shared[shared_count++] =
        MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieTerR,
                               preparation.data().ter_r(), skill, level, now);
  }
  const stat::LearnedSkill drop =
      user.GetLearnedSkill(SkillIdValue(SkillId::kBishopHolySymbolItemDrop));
  if (drop.learned()) {
    shared[shared_count++] = MakeSkillTemporaryStat(
        CharacterTemporaryStat::kDropRate, drop.data().v(), skill, level, now);
  }
  std::array<stat::TemporaryStatEntry, 1> own{};
  size_t own_count = 0;
  const stat::LearnedSkill experience =
      user.GetLearnedSkill(SkillIdValue(SkillId::kBishopHolySymbolExperience));
  if (experience.learned()) {
    own[own_count++] =
        MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieEXP,
                               experience.data().y(), skill, level, now);
  }
  std::ignore =
      ApplyPartyBuff(user, skill, level,
                     request.affected_member_bits.value_or(kNoPartyMemberBits),
                     PartyBuff{.shared = std::span(shared).first(shared_count),
                               .caster_only = std::span(own).first(own_count)},
                     nullptr, nullptr);
}

// Its text: a non-boss target is stunned for time on a prop roll
LONEMS_ATTACK_HANDLER(SkillId::kPriestShiningRay) {
  const mob::MobTemporaryStatEntry stun{
      .stat = mob::MobStatFlag::kStun,
      .value = kMobStatusActive,
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&stun, 1), skill.prop(), false);
}

// CheckPDamageMiss 0xD11130 misses every hit while n is set, never counting
LONEMS_SKILL_HANDLER(SkillId::kPriestHolyMagicShell) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  int32_t guards = data.x();
  if (const stat::LearnedSkill extra = user.GetLearnedSkill(
          SkillIdValue(SkillId::kBishopHolyMagicShellExtraGuard));
      extra.learned()) {
    guards += extra.data().x();
  }
  stat::TemporaryStatEntry shell =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kHolyMagicShell, guards,
                             skill, level, stat::TemporaryStatClock::now());
  if (const stat::LearnedSkill persist = user.GetLearnedSkill(
          SkillIdValue(SkillId::kBishopHolyMagicShellPersist));
      persist.learned()) {
    const int32_t added =
        util::ClampToInt32(int64_t{persist.data().time()} * kMillisPerSecond);
    shell.duration_ms = util::AddWrapped(shell.duration_ms, added);
    shell.expire += std::chrono::milliseconds(added);
  }
  std::ignore = ApplyPartyBuff(
      user, skill, level,
      request.affected_member_bits.value_or(kNoPartyMemberBits),
      PartyBuff{.shared = std::span(&shell, 1), .caster_only = {}},
      IsHolyMagicShellFree, OnHolyMagicShellApplied);
}

// Each mob hit the shell turned into a miss spends one guard
LONEMS_SKILL_EVENT(SkillId::kPriestHolyMagicShell, SkillEvent::kMobHitMissed) {
  const stat::TemporaryStatEntry* shell =
      user.temporary_stats().Get(CharacterTemporaryStat::kHolyMagicShell);
  if (shell == nullptr || shell->reason != skill.skill_id()) {
    return;
  }
  const int64_t blocked =
      user.skill_values().Get(skill.skill_id(), kHolyMagicShellBlockedValue) +
      1;
  if (blocked >= shell->value) {
    std::ignore =
        user.SetSkillValue(skill.skill_id(), kHolyMagicShellBlockedValue, 0);
    user.ResetTemporaryStat(skill.skill_id());
    return;
  }
  std::ignore = user.SetSkillValue(skill.skill_id(),
                                   kHolyMagicShellBlockedValue, blocked);
}

// The values go once the shell is gone and its lockout has passed
LONEMS_SKILL_EVENT(SkillId::kPriestHolyMagicShell, SkillEvent::kFieldTick) {
  if (!user.skill_values().Has(skill.skill_id()) ||
      user.temporary_stats().GetReason(
          CharacterTemporaryStat::kHolyMagicShell) == skill.skill_id() ||
      !IsHolyMagicShellFree(user)) {
    return;
  }
  user.ClearSkillValues(skill.skill_id());
}

LONEMS_SKILL_USE_GATE(SkillId::kPriestHolyFountain) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return std::string_view("no field or no cast point");
  }
  const wz::FieldTemplate& map = field->field_template();
  if ((map.field_limit() & kRecoveryAreaFieldLimit) != 0) {
    return std::string_view("the field forbids Holy Fountain");
  }
  if (!IsNearUser(user, *request.point, constants::kTownPortalCastSlack)) {
    return std::string_view("the cast point is far from the user");
  }
  if (IsNearPortal(map, *request.point,
                   constants::kHolyFountainPortalDistance)) {
    return std::string_view("a portal is near the cast point");
  }
  if (field->affected_area_pool().areas().size() >=
      constants::kMaxAreasPerField) {
    return std::string_view("the field holds its most affected areas");
  }
  return std::nullopt;
}

// Its text: y uses in total for time s, each restores x percent HP
LONEMS_SKILL_HANDLER(SkillId::kPriestHolyFountain) {
  field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const std::optional<field::AffectedAreaRect> rect =
      field::MakeSkillRect(data, *request.point, IsFacingLeft(user));
  if (!rect) {
    util::LogWarn("[Skill] {} Holy Fountain level {} has no rect",
                  user.character_id(), level);
    return;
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
  area.uses_left = data.y();
  std::ignore = field->affected_area_pool().Create(area, field->user_pool());
}

// The last use is forgotten once the next one is allowed
LONEMS_SKILL_EVENT(SkillId::kPriestHolyFountain, SkillEvent::kFieldTick) {
  if (!user.skill_values().Has(skill.skill_id()) ||
      util::NowSteadyMillis() -
              user.skill_values().Get(skill.skill_id(),
                                      kHolyFountainLastUseValue) <
          std::chrono::milliseconds(constants::kHolyFountainUseInterval)
              .count()) {
    return;
  }
  user.ClearSkillValues(skill.skill_id());
}

// The owner or the owner's party, even under Undead, while HP is not full
void OnUserCreateHolidom(user::User& user, const HolidomRequest& request,
                         const std::chrono::steady_clock::time_point now) {
  const auto refuse = [&user, &request](const std::string_view reason) {
    util::LogDebug("[Skill] {} Holy Fountain use of area {} refused: {}",
                   user.character_id(), request.area_id, reason);
  };
  field::Field* field = user.field();
  const int32_t fountain_id = SkillIdValue(SkillId::kPriestHolyFountain);
  if (field == nullptr || user.dead()) {
    refuse("not alive in a field");
    return;
  }
  if (request.field_key != user.field_key() ||
      request.skill_id != fountain_id) {
    refuse("another field key or skill");
    return;
  }
  const field::AffectedArea* area =
      field->affected_area_pool().Find(request.area_id);
  if (area == nullptr || area->skill_id != fountain_id ||
      area->uses_left <= 0) {
    refuse("no live fountain");
    return;
  }
  const world::party::PartyMembers& party = user.party_members();
  if (area->owner_id != user.character_id() &&
      (party.party_id == 0 || !party.FindSlot(area->owner_id))) {
    refuse("neither the owner nor in the owner's party");
    return;
  }
  if (!area->rect.Contains(request.point) ||
      !IsNearUser(user, request.point, constants::kHolyFountainUseSlack)) {
    refuse("outside the fountain");
    return;
  }
  if (user.character_data().character_stat().hp >= user.basic_stat().mhp) {
    refuse("HP is full");
    return;
  }
  const int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                             now.time_since_epoch())
                             .count();
  const int64_t last =
      user.skill_values().Get(fountain_id, kHolyFountainLastUseValue);
  if (last > 0 && now_ms - last < std::chrono::milliseconds(
                                      constants::kHolyFountainUseInterval)
                                      .count()) {
    refuse("used again too soon");
    return;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(fountain_id);
  if (skill == nullptr) {
    refuse("no Skill.wz entry");
    return;
  }
  const int32_t percent = skill->GetLevelData(area->level).x();
  if (!field->affected_area_pool().TakeUse(request.area_id,
                                           field->user_pool())) {
    refuse("no use left");
    return;
  }
  std::ignore =
      user.SetSkillValue(fountain_id, kHolyFountainLastUseValue, now_ms);
  HealPercentOfMax(user, percent);
}

}  // namespace lonems::game::skill
