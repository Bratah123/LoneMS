#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>

#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/job/xenon_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "game/skill/explorer/explorer.h"
#include "game/skill/explorer/warrior/warrior.h"
#include "game/skill/resistance/xenon/xenon.h"
#include "game/skill/skill.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/user.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using stat::CharacterTemporaryStat;
using summoned::AssistType;
using summoned::MoveAbility;

constexpr int32_t kTemporalPod = SkillIdValue(SkillId::kResHybrid4TemporalPod);
constexpr int32_t kHypogramSupport =
    SkillIdValue(SkillId::kResHybrid4HypogramFieldSupport);
constexpr int32_t kEntanglingLash =
    SkillIdValue(SkillId::kResHybrid4EntanglingLash);
// is_smite_skill 0xC6B530 groups Smite Shield with the Lash for the field rule
constexpr int32_t kLashSharedResistSkill =
    SkillIdValue(SkillId::kPaladinSmiteShield);

// The three Hypogram Fields, of which an owner keeps one at a time
constexpr auto kHypogramFieldSkills = std::to_array<SkillId>({
    SkillId::kResHybrid4HypogramFieldPenetrate,
    SkillId::kResHybrid4HypogramFieldForceField,
    SkillId::kResHybrid4HypogramFieldSupport,
});
// CSummoned::Init 0xD61198 sets Support's first buff 200 ms after creation
constexpr std::chrono::milliseconds kHypogramSupportFirstBuffDelay{200};
// TryDoingGiveBuff 0xD5D317: the u8 member bitmap is the whole tail
constexpr size_t kHypogramSupportTailBytes = 1;
// The SkillValues of 36121014: the Support owner, its last evade charge
constexpr size_t kHypogramSupportOwnerValue = 0;
constexpr size_t kHypogramSupportChargedValue = 1;
// Its text: power units recharged when allies evade, +1
constexpr int32_t kHypogramSupportEvadeCharge = 1;

// CheckConsumeForActiveSkill 0x14C1557 only tests AmaranthGenerator n
constexpr int32_t kAmaranthGeneratorOn = 1;

// DoActiveSkill_TimeCapsule 0x153DCA4: no pod in field group 9 outside 5xx-8xx
constexpr uint32_t kTemporalPodFieldRangeDivisor = 100'000'000;
constexpr uint32_t kTemporalPodFirstOpenRange = 5;
constexpr uint32_t kTemporalPodOpenRanges = 3;
constexpr uint32_t kTemporalPodFieldGroupDivisor = 1'000'000;
constexpr uint32_t kTemporalPodFieldGroupModulus = 100;
constexpr uint32_t kTemporalPodClosedGroup = 9;

[[nodiscard]] bool IsTemporalPodClosedField(const int32_t field_id) {
  const auto id = static_cast<uint32_t>(field_id);
  return (id / kTemporalPodFieldRangeDivisor) - kTemporalPodFirstOpenRange >
             kTemporalPodOpenRanges &&
         (id / kTemporalPodFieldGroupDivisor) % kTemporalPodFieldGroupModulus ==
             kTemporalPodClosedGroup;
}

// The area's owner and the owner's party members in this field
[[nodiscard]] bool IsXenonPartyTarget(const user::User& target,
                                      const uint32_t owner_id) {
  return target.character_id() == owner_id ||
         (target.party_members().party_id != 0 &&
          target.party_members().FindSlot(owner_id).has_value());
}

void RemoveTemporalPods(const user::User& owner, field::Field& field) {
  field::AffectedAreaPool& pool = field.affected_area_pool();
  while (const std::optional<field::ObjectId> pod =
             pool.FindOldestOwned(owner.character_id(), kTemporalPod)) {
    pool.Remove(*pod, false, field.user_pool());
  }
}

[[nodiscard]] bool HoldsHypogramSupport(const user::User& user) {
  return std::ranges::any_of(user.temporary_stats().entries(),
                             [](const stat::TemporaryStatEntry& entry) {
                               return entry.reason == kHypogramSupport;
                             });
}

// The resist seconds ShowTimeResist 0xAD46C0 prints, rounded up
[[nodiscard]] uint16_t LashResistSeconds(
    const field::FieldClock::duration remaining) {
  const auto seconds =
      std::chrono::ceil<std::chrono::seconds>(remaining).count();
  return static_cast<uint16_t>(
      std::clamp<int64_t>(seconds, 0, std::numeric_limits<uint16_t>::max()));
}

// Removes the owner's live Hypograms before the new one is created
summoned::SummonedCast CastHypogramField(user::User& user,
                                         const wz::SkillEntry& skill) {
  for (const SkillId hypogram : kHypogramFieldSkills) {
    std::ignore = user.RemoveSummoned(SkillIdValue(hypogram),
                                      summoned::SummonedLeaveType::kDefault);
  }
  summoned::SummonedCast cast;
  cast.skill_ids[cast.count++] = skill.skill_id();
  return cast;
}

void RemoveHypogramBodies(const user::User& user, const SkillEventData& event) {
  if (field::Field* field = user.field();
      field != nullptr && event.summoned_removed.summoned != nullptr) {
    field->field_attack_obj_pool().RemoveSummonedBodies(
        event.summoned_removed.summoned->id());
  }
}

}  // namespace

// Its text: total damage and boss damage. powerCon is the gauge's payment
LONEMS_SKILL_HANDLER(SkillId::kResHybrid4OOPArtsCode) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieDamR,
                             data.indie_dam_r(), skill, level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kBdR, data.x(), skill,
                             level, now),
  };
  user.SetTemporaryStat(entries);
}

// is_stance_skill 0xC6E8AD: the stance x, and y of the mob defense ignored
LONEMS_SKILL_HANDLER(SkillId::kResHybrid4OffensiveMatrix) {
  const wz::SkillLevelData data = skill.GetLevelData(level);
  const stat::TemporaryStatClock::time_point now =
      stat::TemporaryStatClock::now();
  const std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kStance, data.x(), skill,
                             level, now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIgnoreMobpdpR, data.y(),
                             skill, level, now),
  };
  user.SetTemporaryStat(entries);
}

// Its text: the gauge charged to the cap, then no power spent for time s
LONEMS_SKILL_HANDLER(SkillId::kResHybrid4AmaranthGenerator) {
  const stat::TemporaryStatEntry generator = MakeSkillTemporaryStat(
      CharacterTemporaryStat::kAmaranthGenerator, kAmaranthGeneratorOn, skill,
      level, stat::TemporaryStatClock::now());
  user.SetTemporaryStat(std::span(&generator, 1));
  SetSurplusSupply(user, GetSurplusSupplyMax(JobOf(user)));
}

LONEMS_SKILL_HANDLER(SkillId::kResHybrid4MapleWarrior) {
  ApplyMapleWarrior(user, skill, level);
}

LONEMS_SKILL_HANDLER(SkillId::kResHybrid4HeroWill) { CureMobDiseases(user); }

// Its text: lowers the defense of every enemy it hits, bosses excepted
LONEMS_ATTACK_HANDLER(SkillId::kResHybrid4OrbitalCataclysm) {
  const mob::MobTemporaryStatEntry pdr{
      .stat = mob::MobStatFlag::kPDR,
      .value = -skill.x(),
      .reason = request.skill_id,
      .expire = field::FieldClock::now() + std::chrono::seconds(skill.time())};
  SetHitMobStatus(user, result, std::span(&pdr, 1), skill.prop(), false);
}

// CMob::ShowAffectedSkill 0xAD3561 draws its bind on bosses too
LONEMS_ATTACK_HANDLER(SkillId::kResHybrid4EntanglingLash) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const field::FieldClock::time_point now = field::FieldClock::now();
  const mob::MobTemporaryStatEntry bind{
      .stat = mob::MobStatFlag::kFreeze,
      .value = kSkillMobStatusActive,
      .reason = request.skill_id,
      .expire = now + std::chrono::seconds(skill.time())};
  // x 30 has no client reader, taken as the boss resist seconds
  const std::chrono::seconds resist(skill.x());
  for (const combat::AttackTargetResult& target : result.target_list()) {
    const mob::Mob* mob = field->mob_pool().Find(target.mob_id);
    if (target.killed || target.damage <= 0 || mob == nullptr || mob->dead()) {
      continue;
    }
    const bool boss = mob->IsBossMob();
    if (boss) {
      const field::FieldClock::time_point end =
          std::max(mob->GetTimeResistEnd(kLashSharedResistSkill),
                   mob->GetTimeResistEnd(kEntanglingLash));
      if (end > now) {
        field->user_pool().Broadcast(net::packets::mob_pool::MobTimeResist(
            target.mob_id, request.skill_id, LashResistSeconds(end - now),
            user.character_id()));
        continue;
      }
    }
    if (!RollSkillProp(*field, skill.prop())) {
      continue;
    }
    std::ignore =
        field->ResetMobTemporaryStat(target.mob_id, GetMobBuffStats(*mob), now);
    if (!field->SetMobTemporaryStat(target.mob_id, std::span(&bind, 1), now)) {
      continue;
    }
    if (mob::Mob* bound = field->mob_pool().Find(target.mob_id);
        boss && bound != nullptr && resist.count() > 0) {
      bound->SetTimeResist(kEntanglingLash, now + resist);
      field->user_pool().Broadcast(net::packets::mob_pool::MobTimeResist(
          target.mob_id, request.skill_id, LashResistSeconds(resist),
          user.character_id()));
    }
  }
}

// DoActiveSkill_TimeCapsule 0x153DB50 refuses a seated user and closed fields
LONEMS_SKILL_USE_GATE(SkillId::kResHybrid4TemporalPod) {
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
  if (user.remote_state().portable_chair_id != 0 ||
      user.remote_state().field_seat_id != user::kNoFieldSeat) {
    return std::string_view("the user sits");
  }
  if (IsTemporalPodClosedField(field->field_id())) {
    return std::string_view("the field forbids a pod");
  }
  if (field->affected_area_pool().CountOwned(user.character_id(),
                                             kTemporalPod) == 0 &&
      field->affected_area_pool().areas().size() >=
          constants::kMaxAreasPerField) {
    return std::string_view("the field holds its most affected areas");
  }
  return std::nullopt;
}

// One pod per owner: a recast replaces the old one (LP 848, then LP 846)
LONEMS_SKILL_HANDLER(SkillId::kResHybrid4TemporalPod) {
  field::Field* field = user.field();
  if (field == nullptr || !request.point) {
    return;
  }
  RemoveTemporalPods(user, *field);
  std::ignore = field->affected_area_pool().CreateSkillArea(
      user.character_id(), skill, level, *request.point, request.facing_left,
      std::nullopt, field::AffectedAreaClock::now(), field->user_pool());
}

// Its text: the party's cooldowns inside run faster, some hypers excepted
LONEMS_AFFECTED_AREA_TICK(SkillId::kResHybrid4TemporalPod) {
  if (field.user_pool().Find(area.owner_id) == nullptr) {
    field.affected_area_pool().Remove(area.id, false, field.user_pool());
    return;
  }
  for (user::User* target : field.user_pool().users()) {
    if (target == nullptr || target->dead() ||
        !IsXenonPartyTarget(*target, area.owner_id) ||
        !area.rect.Contains(
            {.x = target->position().x, .y = target->position().y})) {
      continue;
    }
    std::ignore = target->ReduceSkillCooltimes(
        constants::kTemporalPodCooltimeReduction,
        constants::kTemporalPodExcludedSkills, now);
  }
}

// Its text: the pod is destroyed when its owner is hit
LONEMS_SKILL_EVENT(SkillId::kResHybrid4TemporalPod, SkillEvent::kHit) {
  if (event.hit.damage <= 0 || event.hit.prevented) {
    return;
  }
  if (field::Field* field = user.field(); field != nullptr) {
    RemoveTemporalPods(user, *field);
  }
}

LONEMS_SUMMONED_TYPE(SkillId::kResHybrid4HypogramFieldPenetrate,
                     MoveAbility::kStop, AssistType::kAttackEx);
LONEMS_SUMMONED_TYPE(SkillId::kResHybrid4HypogramFieldForceField,
                     MoveAbility::kStop, AssistType::kAttack);
LONEMS_SUMMONED_TYPE(SkillId::kResHybrid4HypogramFieldSupport,
                     MoveAbility::kStop, AssistType::kHeal);
LONEMS_SUMMONED_FIRST_SKILL_DELAY(SkillId::kResHybrid4HypogramFieldSupport,
                                  kHypogramSupportFirstBuffDelay);

LONEMS_SUMMONED_CAST(SkillId::kResHybrid4HypogramFieldPenetrate) {
  return CastHypogramField(user, skill);
}

LONEMS_SUMMONED_CAST(SkillId::kResHybrid4HypogramFieldForceField) {
  return CastHypogramField(user, skill);
}

LONEMS_SUMMONED_CAST(SkillId::kResHybrid4HypogramFieldSupport) {
  return CastHypogramField(user, skill);
}

// CSummoned::OnRemoved 0xD6207C destroys the box and the orb on each client
LONEMS_SKILL_EVENT(SkillId::kResHybrid4HypogramFieldPenetrate,
                   SkillEvent::kSummonedRemoved) {
  RemoveHypogramBodies(user, event);
}

LONEMS_SKILL_EVENT(SkillId::kResHybrid4HypogramFieldForceField,
                   SkillEvent::kSummonedRemoved) {
  RemoveHypogramBodies(user, event);
}

// TryDoingGiveBuff 0xD5D080: the server measures the members in the rect
LONEMS_SUMMONED_SKILL_HANDLER(SkillId::kResHybrid4HypogramFieldSupport,
                              SkillId::kResHybrid4HypogramFieldSupport) {
  field::Field* field = user.field();
  const wz::SkillLevelData data = skill.GetLevelData(level);
  if (field == nullptr || summoned.type().assist_type != AssistType::kHeal ||
      request.tail.size() != kHypogramSupportTailBytes ||
      !summoned.TryUseSkill(skill.skill_id(), std::chrono::seconds(data.x()),
                            now)) {
    return false;
  }
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, {.x = summoned.x(), .y = summoned.y()}, summoned.left());
  if (!rect) {
    return false;
  }
  const stat::TemporaryStatClock::time_point buff_now =
      stat::TemporaryStatClock::now();
  const std::chrono::seconds term(data.sub_time());
  std::array entries = {
      MakeSkillTemporaryStat(CharacterTemporaryStat::kIndieMHPR,
                             data.indie_mhp_r(), skill, level, buff_now),
      MakeSkillTemporaryStat(CharacterTemporaryStat::kEVAR, data.eva_r(), skill,
                             level, buff_now),
  };
  for (stat::TemporaryStatEntry& entry : entries) {
    entry.duration_ms = static_cast<int32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(term).count());
    entry.expire = buff_now + term;
  }
  for (user::User* member : field->user_pool().users()) {
    if (member == nullptr || member->dead() ||
        !IsXenonPartyTarget(*member, user.character_id()) ||
        !rect->Contains(
            {.x = member->position().x, .y = member->position().y})) {
      continue;
    }
    member->SetTemporaryStat(entries);
    std::ignore = member->SetSkillValue(
        kHypogramSupport, kHypogramSupportOwnerValue, user.character_id());
  }
  return true;
}

// Its text: power units recharged when allies evade, at most twice a second
LONEMS_SKILL_EVENT(SkillId::kResHybrid4HypogramFieldSupport,
                   SkillEvent::kMobHitMissed) {
  if (event.mob_hit_missed.damage != kEvadedHitDamage ||
      !HoldsHypogramSupport(user)) {
    return;
  }
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  const auto owner_id = static_cast<uint32_t>(
      user.skill_values().Get(kHypogramSupport, kHypogramSupportOwnerValue));
  user::User* owner = field->user_pool().Find(owner_id);
  if (owner == nullptr || owner == &user ||
      owner->FindSummoned(kHypogramSupport) == nullptr) {
    return;
  }
  const int64_t now = util::NowSteadyMillis();
  const int64_t last =
      owner->skill_values().Get(kHypogramSupport, kHypogramSupportChargedValue);
  if (last > 0 &&
      now - last < constants::kSurplusSupplyHitChargeInterval.count()) {
    return;
  }
  std::ignore =
      owner->SetSkillValue(kHypogramSupport, kHypogramSupportChargedValue, now);
  ChargeSurplusSupply(*owner, kHypogramSupportEvadeCharge);
}

LONEMS_SKILL_EVENT(SkillId::kResHybrid4HypogramFieldSupport,
                   SkillEvent::kTemporaryStatEnded) {
  if (user.FindSummoned(kHypogramSupport) == nullptr) {
    user.ClearSkillValues(kHypogramSupport);
  }
}

}  // namespace lonems::game::skill
