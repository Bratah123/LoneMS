#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/beast_tamer_constants.h"
#include "game/constants/job/evan_constants.h"
#include "game/field/field.h"
#include "game/field/move_path.h"
#include "game/job/job.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/town_portal.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packets/user/user_remote_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;

// UpdateBoosterLayer 0x144D6D0 and the attack refusals test n for nonzero
constexpr int32_t kHawkFlyFlyingValue = 1;
// StartFriends 0x57EB90: an extra 0 other than 112110005 keeps the hawk home
constexpr int32_t kHawkFlyNoFormation = 0;
// DoActiveSkill_Fly 0x153F3B0: CField+860 bit 0x2 -> StringPool 11924
constexpr uint32_t kHawkFlySkillFieldLimit = 0x2;
// DoActiveSkill_Fly 0x153F3B0: CField+856 75 -> StringPool 11924
constexpr int32_t kHawkFlyRefusedFieldType = 75;
// 112110005's SkillValues: the steady ms its next attack is due
constexpr size_t kDefensiveFormationDueValue = 0;
// OnStatChanged 0x170D6F0 tail 0x1710A55 -> sub_1489270 drops hawk friends
constexpr uint64_t kHawkFriendsStatChanged = 0;

// 112111001's SkillValues: the steady ms its LP 537 is due
constexpr size_t kGlideCancelDueSlot = 0;
constexpr int64_t kNoGlideCancel = 0;
// 112111001's SkillValues: open from the cast until a path ends off attr 18
constexpr size_t kGlideStateSlot = 1;
constexpr int64_t kGliding = 1;
constexpr int64_t kLanded = 0;
// CMovePath::CalcPassivePos 0xB378E0 plays queued paths in real time
constexpr size_t kGlidePlaybackEndSlot = 2;
// Past a path's playback, so LP 537 reaches a copy after its last attr 18
constexpr std::chrono::milliseconds kGlideCancelSlack{300};

// CUserRemote::Update 0x1572DD0 keeps demonFly over plain moves. LP 537 ends it
void OpenGlide(user::User& user, const int32_t skill_id) {
  static_cast<void>(
      user.skills().SetSkillValue(skill_id, kGlideStateSlot, kGliding));
  static_cast<void>(user.skills().SetSkillValue(skill_id, kGlideCancelDueSlot,
                                                kNoGlideCancel));
}

struct HawkBuffStat {
  CharacterTemporaryStat stat;
  int32_t value;
};

// Sets the stats of one cast, leaving out the ones its level holds at 0
template <size_t N>
void SetHawkBuff(user::User& user, const wz::SkillEntry& skill,
                 const int32_t level,
                 const std::array<HawkBuffStat, N>& stats) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  std::array<stat::TemporaryStatEntry, N> entries{};
  size_t count = 0;
  for (const HawkBuffStat& held : stats) {
    if (held.value != 0) {
      entries[count++] =
          MakeSkillTemporaryStat(held.stat, held.value, skill, level, now);
    }
  }
  if (count != 0) {
    user.buffs().SetTemporaryStat(std::span(entries).first(count));
  }
}

}  // namespace

LONEMS_SKILL_USE_GATE(SkillId::kBeastTamer3Fly) {
  const field::Field* field = user.field();
  if (field == nullptr) {
    return std::string_view("no field");
  }
  const wz::FieldTemplate& map = field->field_template();
  const auto limit = static_cast<uint32_t>(map.field_limit());
  if ((limit & (constants::kFieldOptRocketBoosterLimit |
                kHawkFlySkillFieldLimit)) != 0 ||
      map.field_type() == kHawkFlyRefusedFieldType) {
    return std::string_view("the field forbids flying");
  }
  // DoActiveSkill_Fly 0x153F3B0 refuses while is_vehicle holds the riding
  if (user.buffs().temporary_stats().IsSet(
          CharacterTemporaryStat::kRideVehicle)) {
    return std::string_view("riding");
  }
  return std::nullopt;
}

// A recast arrives as CP 230 (DoActiveSkill 0x154D193), which ends it
LONEMS_SKILL_HANDLER(SkillId::kBeastTamer3Fly) {
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  stat::TemporaryStatEntry flying =
      MakeSkillTemporaryStat(CharacterTemporaryStat::kNewFlying,
                             kHawkFlyFlyingValue, skill, level, now);
  const int32_t formation =
      SkillIdValue(SkillId::kBeastTamer3DefensiveFormation);
  flying.extra[kFlyDefensiveFormationExtra] =
      user.skills().GetLearnedSkill(formation).level > 0 ? formation
                                                         : kHawkFlyNoFormation;
  // Skill.wz 112111000 time is in ms (10000 + 1000x)
  flying.duration_ms = skill.GetLevelData(level).time();
  flying.expire = now + std::chrono::milliseconds(flying.duration_ms);
  user.buffs().SetTemporaryStat(std::span(&flying, 1));
}

// CUser::OnTemporaryStatChanged 0x1484BD5 stops the friends only remotely
LONEMS_SKILL_EVENT(SkillId::kBeastTamer3Fly, SkillEvent::kTemporaryStatEnded) {
  const bool flying_ended = std::ranges::any_of(
      event.temporary_stat_ended.entries,
      [](const stat::TemporaryStatEntry& entry) {
        return entry.stat == CharacterTemporaryStat::kNewFlying;
      });
  if (flying_ended) {
    user.stat().SendStatChanged(kHawkFriendsStatChanged);
  }
}

// is_doublejump_skill 0xC6C4C4: the client moves, CP 229 pays only the cost
LONEMS_SKILL_HANDLER(SkillId::kBeastTamer3SkyWalk) {}

// DoActiveSkill_BoundJump 0x1548951 jumps on its own and sends only the cost
LONEMS_SKILL_HANDLER(SkillId::kBeastTamer3VerticalDraft) {}

// TryDoingWings glides on the client. Its copies keep demonFly until LP 537
LONEMS_SKILL_HANDLER(SkillId::kBeastTamer3EkaGlider) {
  OpenGlide(user, skill.skill_id());
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer3EkaGlider, SkillEvent::kMoved) {
  const int32_t skill_id = skill.skill_id();
  int64_t playback_ms = 0;
  bool wings = false;
  bool ends_in_wings = false;
  for (const field::MovePathElem& elem : event.moved.path->elems()) {
    // CMovePath::CalcPassivePos 0xB378E0 drops attr 12 without playing it
    if (elem.attr == field::MovePathAttribute::kStatChange) {
      continue;
    }
    playback_ms += elem.elapse;
    ends_in_wings = elem.attr == field::MovePathAttribute::kWings;
    wings = wings || ends_in_wings;
  }
  if (!wings &&
      user.skills().skill_values().Get(skill_id, kGlideStateSlot) != kGliding) {
    return;
  }
  const int64_t playback_end = std::max(user.skills().skill_values().Get(
                                            skill_id, kGlidePlaybackEndSlot),
                                        util::NowSteadyMillis()) +
                               playback_ms;
  static_cast<void>(user.skills().SetSkillValue(skill_id, kGlidePlaybackEndSlot,
                                                playback_end));
  if (ends_in_wings) {
    OpenGlide(user, skill_id);
    return;
  }
  static_cast<void>(
      user.skills().SetSkillValue(skill_id, kGlideStateSlot, kLanded));
  static_cast<void>(user.skills().SetSkillValue(
      skill_id, kGlideCancelDueSlot, playback_end + kGlideCancelSlack.count()));
}

LONEMS_SKILL_EVENT(SkillId::kBeastTamer3EkaGlider, SkillEvent::kFieldTick) {
  const int32_t skill_id = skill.skill_id();
  const int64_t due =
      user.skills().skill_values().Get(skill_id, kGlideCancelDueSlot);
  if (due == kNoGlideCancel || util::NowSteadyMillis() < due) {
    return;
  }
  user.skills().ClearSkillValues(skill_id);
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  static_cast<void>(
      user.combat().TakeRemoteRelay(std::chrono::steady_clock::now(), true));
  field->user_pool().BroadcastCoalesced(
      net::packets::user_remote::UserSkillCancel(user.character_id(), skill_id),
      &user);
}

// The new field's copies of the user start without demonFly
LONEMS_SKILL_EVENT(SkillId::kBeastTamer3EkaGlider, SkillEvent::kEnterField) {
  user.skills().ClearSkillValues(skill.skill_id());
}

LONEMS_SKILL_USE_GATE(SkillId::kBeastTamer3EkaExpress) {
  return CheckTownPortal(user, request);
}

// The door leads to the field's returnMap, as a return scroll does
LONEMS_SKILL_HANDLER(SkillId::kBeastTamer3EkaExpress) {
  CastTownPortal(user, skill, level, request);
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamer3HawkFlock) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  SetHawkBuff(
      user, skill, level,
      std::to_array<HawkBuffStat>({
          {.stat = CharacterTemporaryStat::kSpeed, .value = data.speed()},
          {.stat = CharacterTemporaryStat::kJump, .value = data.jump()},
      }));
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamer3RazorBeak) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  SetHawkBuff(user, skill, level,
              std::to_array<HawkBuffStat>({
                  {.stat = CharacterTemporaryStat::kIndiePAD,
                   .value = data.indie_pad()},
                  {.stat = CharacterTemporaryStat::kIndieMAD,
                   .value = data.indie_mad()},
              }));
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamer3BirdEyeView) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  SetHawkBuff(
      user, skill, level,
      std::to_array<HawkBuffStat>({
          {.stat = CharacterTemporaryStat::kIndieCr, .value = data.indie_cr()},
          {.stat = CharacterTemporaryStat::kEPDD, .value = data.epdd()},
          {.stat = CharacterTemporaryStat::kEMDD, .value = data.emdd()},
          {.stat = CharacterTemporaryStat::kACC, .value = data.acc()},
          {.stat = CharacterTemporaryStat::kEVA, .value = data.eva()},
      }));
}

LONEMS_SKILL_HANDLER(SkillId::kBeastTamer3RaptorTalons) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  SetHawkBuff(user, skill, level,
              std::to_array<HawkBuffStat>({
                  {.stat = CharacterTemporaryStat::kIndieMAD,
                   .value = data.indie_mad()},
              }));
}

// Its text: a passive bleed on every attack in hawk mode, buff or not
LONEMS_SKILL_EVENT(SkillId::kBeastTamer3RaptorTalons,
                   SkillEvent::kAttackResolved) {
  const SkillEventData::AttackResolved& attack = event.attack_resolved;
  if (level <= 0 || user.dead() || attack.result == nullptr ||
      attack.request == nullptr ||
      !job::IsBeastTamerJob(user.character_data().character_stat().job) ||
      GetBeastTamerMode(user.buffs().temporary_stats()) !=
          BeastTamerMode::kHawk) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const SkillBurn burn{.skill_id = skill.skill_id(),
                       .lines = std::max<int32_t>(attack.request->hit_count, 1),
                       .dot = data.dot(),
                       .interval_seconds = data.dot_interval(),
                       .time_seconds = data.dot_time(),
                       .max_super_pos = 0,
                       .keep_one_hp = true};
  BurnHitMobsOnProp(user, *attack.result, burn, {}, data.prop(), true);
}

// 0x151F990 sends one line set per mob, once IsAllFriendsIdle 0x57DF90 holds
LONEMS_ATTACK_GATE(SkillId::kBeastTamer3DefensiveFormation) {
  const int32_t id = SkillIdValue(SkillId::kBeastTamer3DefensiveFormation);
  if (user.skills().GetLearnedSkill(id).level <= 0) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "Defensive Formation is not learned"};
  }
  if (GetBeastTamerMode(user.buffs().temporary_stats()) !=
          BeastTamerMode::kHawk ||
      !IsDefensiveFormationFlying(user.buffs().temporary_stats())) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "not flying with Defensive Formation"};
  }
  const int32_t max_lines = std::min(
      skill.attack_count(), static_cast<int32_t>(combat::kMaxAttackHits));
  if (request.target_count != 1 ||
      std::cmp_greater(request.hit_count, max_lines)) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "more mobs or lines than Defensive Formation strikes"};
  }
  const int64_t now_ms = util::SteadyMillis(now);
  const int64_t interval = constants::kMinDefensiveFormationInterval.count();
  const int64_t due =
      user.skills().skill_values().Get(id, kDefensiveFormationDueValue);
  // A one interval burst absorbs the jitter between two hawk cycles
  if (now_ms < due - interval) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "Defensive Formation faster than the hawk attacks"};
  }
  if (!user.skills().SetSkillValue(id, kDefensiveFormationDueValue,
                                   std::max(due, now_ms) + interval)) {
    return {.result = combat::AttackGateResult::kRefuse,
            .reason = "no SkillValues slot to pace Defensive Formation"};
  }
  return {.result = combat::AttackGateResult::kAllowFree, .reason = {}};
}

}  // namespace lonems::game::skill
