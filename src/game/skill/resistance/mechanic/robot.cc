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
#include <utility>

#include "game/character/character_data.h"
#include "game/combat/attack_handler.h"
#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/constants/skill/summoned_constants.h"
#include "game/field/field.h"
#include "game/field/field_state.h"
#include "game/field/object_slots.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/mob/mob.h"
#include "game/skill/skill_event.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::game::skill {

namespace {

using summoned::AssistType;
using summoned::MoveAbility;
using summoned::Summoned;
using summoned::SummonedClock;
using summoned::TeslaCoil;
using summoned::TeslaCoilState;

constexpr int32_t kRockNShockSkill =
    SkillIdValue(SkillId::kMechanic3RockNShock);
// CUser::OnTeslaTriangle 0x143DAC1 puts each corner 30 px above its coil
constexpr int16_t kTeslaTriangleYOffset = 30;
// GetTeslaCoilRect 0xD64C40 widens the triangle's box by 10 px on every side
constexpr int16_t kTeslaCoilRectMargin = 10;

// TryDoingHealingRobot 0xD5D410 aims with the summon/heal attack info
constexpr uint8_t kHealingRobotAction = 14;
// How far the requester may stand past the heal rect, for its own movement
constexpr int32_t kHealingRobotRangeSlack = constants::kSummonedPositionSlackY;

// CSummoned::TryDoingSummon 0xD5D730: the CP 505 action of an assist 5
constexpr uint8_t kBotsNTotsSummonAction = 15;

// DoActiveSkill_Summon gate +53572 of the SG-88: one cast per 3 s
constexpr std::chrono::milliseconds kGiantRobotCastGate{3000};
// TryDoingRepeatSkill 0x15565A0 fires 2790 ms in, removes it 2520 ms later
constexpr std::chrono::milliseconds kGiantRobotShotDelay{2790};
constexpr std::chrono::milliseconds kGiantRobotRemoveDelay{2520};
// Room for the client's CP 506 to arrive before the server removes the SG-88
constexpr std::chrono::milliseconds kGiantRobotLifetimeSlack{2000};
constexpr std::chrono::milliseconds kGiantRobotLifetime =
    kGiantRobotShotDelay + kGiantRobotRemoveDelay + kGiantRobotLifetimeSlack;
// The SG-88 SkillValues slot: the steady ms of the last cast
constexpr size_t kGiantRobotLastCastValue = 0;

struct TeslaCoilView {
  field::ObjectId id = 0;
  SummonedClock::time_point created;
  int16_t x = 0;
  int16_t y = 0;
};

// Room for every summon one owner may have out
using TeslaCoilViews =
    std::array<TeslaCoilView, constants::kMaxSummonedPerUser>;

size_t CollectTeslaCoils(const field::SummonedPool& pool,
                         const uint32_t owner_id, TeslaCoilViews& out) {
  size_t count = 0;
  for (const Summoned& coil : pool.summoned()) {
    if (coil.owner_id() != owner_id || coil.skill_id() != kRockNShockSkill ||
        count == out.size()) {
      continue;
    }
    out[count++] = TeslaCoilView{.id = coil.id(),
                                 .created = coil.created(),
                                 .x = coil.x(),
                                 .y = coil.y()};
  }
  return count;
}

bool IsWithinTeslaCastRange(const user::User& user, const TeslaCoilView& coil,
                            const int32_t range) {
  const int64_t dx = int64_t{coil.x} - user.position().x;
  const int64_t dy = int64_t{coil.y} - user.position().y;
  const int64_t reach = int64_t{range} + constants::kCastPointSlack;
  return dx * dx + dy * dy <= reach * reach;
}

// CUserLocal::ChangeTeslaCoilEndTime 0x1492BB0 of the third coil's cast
std::chrono::milliseconds GetTeslaTriangleTerm(const user::User& user,
                                               const wz::SkillLevelData& data) {
  const std::chrono::milliseconds base =
      std::chrono::seconds(std::max(data.y(), 0));
  const int32_t mastery =
      std::max(GetLearnedData(user, SkillId::kMechanic4RobotMastery).y(), 0);
  const int32_t persist = std::max(
      GetLearnedData(user, SkillId::kMechanic4RockNShockPersist).y(), 0);
  return base + base * mastery / util::kPercent + std::chrono::seconds(persist);
}

summoned::SummonedBounds GetTeslaCoilRect(
    const std::span<const summoned::SummonedPoint> triangle) {
  summoned::SummonedBounds rect{.left = std::numeric_limits<int16_t>::max(),
                                .top = std::numeric_limits<int16_t>::max(),
                                .right = std::numeric_limits<int16_t>::min(),
                                .bottom = std::numeric_limits<int16_t>::min()};
  for (const summoned::SummonedPoint& point : triangle) {
    rect.left = std::min(rect.left, point.x);
    rect.top = std::min(rect.top, point.y);
    rect.right = std::max(rect.right, point.x);
    rect.bottom = std::max(rect.bottom, point.y);
  }
  rect.left = static_cast<int16_t>(rect.left - kTeslaCoilRectMargin);
  rect.top = static_cast<int16_t>(rect.top - kTeslaCoilRectMargin);
  rect.right = static_cast<int16_t>(rect.right + kTeslaCoilRectMargin);
  rect.bottom = static_cast<int16_t>(rect.bottom + kTeslaCoilRectMargin);
  return rect;
}

// OnSummonedCreated 0x14991D0 and CUser::OnTeslaTriangle 0x143DA00
void FormTeslaTriangle(user::User& user, const wz::SkillLevelData& data) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  field::SummonedPool& pool = field->summoned_pool();
  TeslaCoilViews coils{};
  const size_t count = CollectTeslaCoils(pool, user.character_id(), coils);
  if (count != summoned::kTeslaTriangleCoils) {
    return;
  }
  const std::span<TeslaCoilView> trio =
      std::span(coils).first(summoned::kTeslaTriangleCoils);
  std::ranges::sort(trio, {}, &TeslaCoilView::created);
  std::array<uint32_t, summoned::kTeslaTriangleCoils> ids{};
  TeslaCoil holder{.state = TeslaCoilState::kHolder};
  for (size_t index = 0; index < trio.size(); ++index) {
    ids[index] = trio[index].id;
    holder.triangle[index] = summoned::SummonedPoint{
        .x = trio[index].x,
        .y = static_cast<int16_t>(trio[index].y - kTeslaTriangleYOffset)};
  }
  const SummonedClock::time_point expire =
      SummonedClock::now() + GetTeslaTriangleTerm(user, data);
  const summoned::SummonedBounds rect = GetTeslaCoilRect(holder.triangle);
  for (size_t index = 0; index < trio.size(); ++index) {
    Summoned* coil = pool.Find(trio[index].id);
    if (coil == nullptr) {
      continue;
    }
    coil->SetExpire(expire);
    if (index == 0) {
      coil->set_tesla_coil(holder);
      coil->set_bounds(rect);
    } else {
      coil->set_tesla_coil(TeslaCoil{.state = TeslaCoilState::kMember});
      coil->ClearBounds();
    }
  }
  field->user_pool().Broadcast(
      net::packets::user::UserTeslaTriangle(user.character_id(), ids));
}

// TryDoingHealingRobot 0xD5D410: the requester in the heal rect, x s apart
bool HealNearHealingRobot(user::User& user, Summoned& robot,
                          const wz::SkillEntry& skill,
                          const SummonedClock::time_point now) {
  const summoned::SummonedAttackInfo* heal =
      summoned::GetSummonedActionAttackInfo(robot.skill_id(),
                                            kHealingRobotAction);
  if (user.dead() || heal == nullptr || !heal->has_range) {
    return false;
  }
  const int32_t reach_x = std::max(std::abs(heal->lt_x), std::abs(heal->rb_x));
  const int32_t dx = user.position().x - robot.x();
  const int32_t dy = user.position().y - robot.y();
  if (std::abs(dx) > reach_x + kHealingRobotRangeSlack ||
      dy < heal->lt_y - kHealingRobotRangeSlack ||
      dy > heal->rb_y + kHealingRobotRangeSlack) {
    return false;
  }
  // TryDoingHealingRobot 0xD5D410 reads the summon's own level, +0x108
  const wz::SkillLevelData data = skill.GetLevelData(robot.skill_level());
  if (!robot.TryHealCharacter(user.character_id(),
                              std::chrono::seconds(std::max(data.x(), 0)),
                              now)) {
    return false;
  }
  const int64_t max_hp = user.stat().basic_stat().mhp;
  const int64_t room = max_hp - user.character_data().character_stat().hp;
  const int64_t amount = max_hp * std::max(data.hp(), 0) / util::kPercent;
  if (const int64_t healed = std::min(amount, room); healed > 0) {
    user.stat().IncHp(static_cast<int32_t>(healed));
  }
  return true;
}

// A robot's cut leaves a mob's guard buff or a stronger cut alone
bool KeepsMobDefenseCut(const mob::Mob& mob, const mob::MobStatFlag stat,
                        const int32_t cut,
                        const SummonedClock::time_point expire) {
  const mob::MobTemporaryStatEntry* held = mob.GetTemporaryStat(stat);
  return held != nullptr && (held->value > 0 || held->value < cut ||
                             (held->value == cut && held->expire >= expire));
}

void CutFieldMobDefense(field::Field& field, const int32_t skill_id,
                        const int32_t cut,
                        const SummonedClock::time_point expire,
                        const SummonedClock::time_point now) {
  if (cut >= 0) {
    return;
  }
  constexpr std::array kDefenseCutStats = {mob::MobStatFlag::kPDR,
                                           mob::MobStatFlag::kMDR};
  for (size_t index = 0; index < field.mob_pool().size(); ++index) {
    const mob::Mob& mob = field.mob_pool().mobs()[index];
    if (mob.dead()) {
      continue;
    }
    std::array<mob::MobTemporaryStatEntry, kDefenseCutStats.size()> entries{};
    size_t count = 0;
    for (const mob::MobStatFlag stat : kDefenseCutStats) {
      if (!KeepsMobDefenseCut(mob, stat, cut, expire)) {
        entries[count++] = mob::MobTemporaryStatEntry{
            .stat = stat, .value = cut, .reason = skill_id, .expire = expire};
      }
    }
    if (count > 0) {
      std::ignore = field.SetMobTemporaryStat(
          mob.object_id(), std::span(entries).first(count), now);
    }
  }
}

void TickRobotDefenseCut(user::User& user, const wz::SkillEntry& skill) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  Summoned* robot =
      field->summoned_pool().FindOwned(user.character_id(), skill.skill_id());
  const SummonedClock::time_point now = SummonedClock::now();
  if (robot == nullptr || !robot->expires() || now < robot->next_tick()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(robot->skill_level());
  robot->set_next_tick(now + std::chrono::seconds(std::max(data.x(), 1)));
  CutFieldMobDefense(*field, skill.skill_id(), data.y(), robot->expire(), now);
}

void PlaceEnhancedSupportUnitArea(user::User& user,
                                  const wz::SkillEntry& skill) {
  field::Field* field = user.field();
  const Summoned* robot = user.summoned().FindSummoned(skill.skill_id());
  if (field == nullptr || robot == nullptr || !robot->expires()) {
    return;
  }
  const wz::SkillLevelData data = skill.GetLevelData(robot->skill_level());
  const std::optional<field::AffectedAreaRect> rect = field::MakeSkillRect(
      data, {.x = robot->x(), .y = robot->y()}, robot->left());
  if (!rect) {
    return;
  }
  field::AffectedArea area;
  area.type = field::AffectedAreaType::kUserSkill;
  area.owner_id = user.character_id();
  area.skill_id = skill.skill_id();
  area.level = robot->skill_level();
  area.rect = *rect;
  area.x = robot->x();
  area.y = robot->y();
  area.flip = !robot->left();
  area.option = static_cast<uint32_t>(
      stat::GetLearnedSkill(
          user.character_data(),
          SkillIdValue(SkillId::kMechanic4SupportUnitHExPartyReinforce))
          .level);
  area.team = static_cast<uint32_t>(user.remote_state().team);
  area.created = SummonedClock::now();
  area.expires = robot->expire();
  std::ignore = field->affected_area_pool().Create(area, field->user_pool());
}

void RemoveOwnedAreas(user::User& user, const int32_t skill_id) {
  field::Field* field = user.field();
  if (field == nullptr) {
    return;
  }
  field::AffectedAreaPool& areas = field->affected_area_pool();
  for (;;) {
    const std::span<const field::AffectedArea> all = areas.areas();
    const auto found =
        std::ranges::find_if(all, [&](const field::AffectedArea& area) {
          return area.owner_id == user.character_id() &&
                 area.skill_id == skill_id;
        });
    if (found == all.end()) {
      return;
    }
    areas.Remove(found->id, false, field->user_pool());
  }
}

}  // namespace

// DoActiveSkill_Summon 0x153DEC0 refuses at three and needs a coil within z
LONEMS_SKILL_USE_GATE(SkillId::kMechanic3RockNShock) {
  const field::Field* field = user.field();
  if (field == nullptr || !request.summon) {
    return std::string_view("Rock 'n Shock with no summon spot");
  }
  TeslaCoilViews coils{};
  const size_t count =
      CollectTeslaCoils(field->summoned_pool(), user.character_id(), coils);
  if (count >= summoned::kTeslaTriangleCoils) {
    return std::string_view("three Tesla coils stand already");
  }
  const summoned::SummonedSkillUse& use = *request.summon;
  if (use.tesla_count != count) {
    return std::string_view("a Tesla coil count the server does not have");
  }
  const std::span<const TeslaCoilView> live = std::span(coils).first(count);
  if (count == summoned::kTeslaCastCoilIds &&
      (use.tesla_ids[0] == use.tesla_ids[1] ||
       std::ranges::any_of(use.tesla_ids, [&](const uint32_t id) {
         return !std::ranges::contains(live, id, &TeslaCoilView::id);
       }))) {
    return std::string_view("Tesla coil ids the server does not have");
  }
  const int32_t range = skill.GetLevelData(level).z();
  if (count > 0 && std::ranges::none_of(live, [&](const TeslaCoilView& coil) {
        return IsWithinTeslaCastRange(user, coil, range);
      })) {
    return std::string_view("no Tesla coil within z of the user");
  }
  return std::nullopt;
}

// Skill.wz lastSummonTrigger: only the third coil starts the cooltime
LONEMS_SKILL_COOLTIME(SkillId::kMechanic3RockNShock) {
  const field::Field* field = user.field();
  TeslaCoilViews coils{};
  const size_t count = field == nullptr
                           ? 0
                           : CollectTeslaCoils(field->summoned_pool(),
                                               user.character_id(), coils);
  return count + 1 == summoned::kTeslaTriangleCoils
             ? skill.GetLevelData(level).cooltime()
             : 0;
}

// A new coil keeps the coils standing
LONEMS_SUMMONED_CAST(SkillId::kMechanic3RockNShock) {
  summoned::SummonedCast cast;
  cast.skill_ids[cast.count++] = skill.skill_id();
  return cast;
}

LONEMS_SKILL_HANDLER(SkillId::kMechanic3RockNShock) {
  FormTeslaTriangle(user, skill.GetLevelData(level));
}

// TryDoingTaslaCoilAttack 0xD5D830: only the holder, once per x s
LONEMS_SUMMONED_ATTACK_GATE(SkillId::kMechanic3RockNShock,
                            SkillId::kMechanic3RockNShock) {
  if (request.action == constants::kDieAttackAction &&
      summoned.IsExpired(now)) {
    return std::nullopt;
  }
  if (summoned.tesla_coil().state != TeslaCoilState::kHolder) {
    return std::string_view("a Tesla coil that holds no triangle");
  }
  const std::array<uint32_t, summoned::kTeslaTriangleCoils>& family =
      request.tesla_family;
  if (!request.has_tesla_family || family[0] == family[1] ||
      family[0] == family[2] || family[1] == family[2] ||
      !std::ranges::contains(family, summoned.id())) {
    return std::string_view("a Tesla attack without its own triangle");
  }
  field::Field* field = user.field();
  Summoned* coil =
      field != nullptr ? field->summoned_pool().Find(summoned.id()) : nullptr;
  if (coil == nullptr || !coil->TryAttack(now)) {
    return std::string_view("sooner than the attack interval");
  }
  return std::nullopt;
}

LONEMS_SUMMONED_PARTY_SKILL(SkillId::kMechanic3SupportUnitHEx);
LONEMS_SUMMONED_PARTY_SKILL(SkillId::kMechanic4EnhancedSupportUnit);

LONEMS_SUMMONED_SKILL_HANDLER(SkillId::kMechanic3SupportUnitHEx,
                              SkillId::kMechanic3SupportUnitHEx) {
  return request.action == kHealingRobotAction &&
         HealNearHealingRobot(user, summoned, skill, now);
}

LONEMS_SUMMONED_SKILL_HANDLER(SkillId::kMechanic4EnhancedSupportUnit,
                              SkillId::kMechanic4EnhancedSupportUnit) {
  return request.action == kHealingRobotAction &&
         HealNearHealingRobot(user, summoned, skill, now);
}

LONEMS_SKILL_HANDLER(SkillId::kMechanic3SupportUnitHEx) {
  TickRobotDefenseCut(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kMechanic3SupportUnitHEx, SkillEvent::kFieldTick) {
  TickRobotDefenseCut(user, skill);
}

LONEMS_SKILL_HANDLER(SkillId::kMechanic4EnhancedSupportUnit) {
  TickRobotDefenseCut(user, skill);
  PlaceEnhancedSupportUnitArea(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kMechanic4EnhancedSupportUnit,
                   SkillEvent::kFieldTick) {
  TickRobotDefenseCut(user, skill);
}

LONEMS_SKILL_EVENT(SkillId::kMechanic4EnhancedSupportUnit,
                   SkillEvent::kSummonedRemoved) {
  RemoveOwnedAreas(user, skill.skill_id());
}

LONEMS_SKILL_USE_GATE(SkillId::kMechanic4GiantRobotSg88) {
  if (!user.skills().skill_values().Has(skill.skill_id())) {
    return std::nullopt;
  }
  const int64_t last = user.skills().skill_values().Get(
      skill.skill_id(), kGiantRobotLastCastValue);
  if (util::NowSteadyMillis() - last < kGiantRobotCastGate.count()) {
    return std::string_view("an SG-88 within 3 s of the last");
  }
  return std::nullopt;
}

// The SG-88 has no Skill.wz time: its CP 506 removes it, else this term
LONEMS_SKILL_HANDLER(SkillId::kMechanic4GiantRobotSg88) {
  std::ignore = user.skills().SetSkillValue(
      skill.skill_id(), kGiantRobotLastCastValue, util::NowSteadyMillis());
  field::Field* field = user.field();
  Summoned* robot = field != nullptr
                        ? field->summoned_pool().FindOwned(user.character_id(),
                                                           skill.skill_id())
                        : nullptr;
  if (robot != nullptr) {
    robot->SetExpire(SummonedClock::now() + kGiantRobotLifetime);
  }
}

// CSummoned::Update 0xD63A60 case 5 asks for a toy every x s
LONEMS_SUMMONED_TYPE(SkillId::kMechanic4BotsNTots, MoveAbility::kStop,
                     AssistType::kSummon);
// Update case 6 shoots and clears +316, else TryDoingRepeatSkill never ends
LONEMS_SUMMONED_TYPE(SkillId::kMechanic4GiantRobotSg88, MoveAbility::kStop,
                     AssistType::kAttackManual);
LONEMS_SUMMONED_TYPE(SkillId::kUnknownMechanic4Skill1011,
                     MoveAbility::kWalkRandom, AssistType::kAttack);
// CUserPool::DoHealNearHealingRobot 0x155BC70 heals, not the assist switch
LONEMS_SUMMONED_TYPE(SkillId::kMechanic3SupportUnitHEx, MoveAbility::kStop,
                     AssistType::kNone);
LONEMS_SUMMONED_TYPE(SkillId::kMechanic4EnhancedSupportUnit, MoveAbility::kStop,
                     AssistType::kNone);

// TryDoingSummon 0xD5D730 sends it, get_summoned_attack_delay 0xCD6B50 is x s
LONEMS_SUMMONED_SKILL_HANDLER(SkillId::kMechanic4BotsNTots,
                              SkillId::kMechanic4BotsNTots) {
  const wz::SkillLevelData data = skill.GetLevelData(summoned.skill_level());
  const field::Field* field = user.field();
  const wz::SkillEntry* toy = wz::SkillInfo::Get().GetSkill(
      SkillIdValue(SkillId::kUnknownMechanic4Skill1011));
  if (request.action != kBotsNTotsSummonAction || field == nullptr ||
      toy == nullptr ||
      std::cmp_greater_equal(field->summoned_pool().CountOwned(
                                 user.character_id(), toy->skill_id()),
                             std::max(data.y(), 0)) ||
      !summoned.TryUseSkill(skill.skill_id(),
                            std::chrono::seconds(std::max(data.x(), 1)), now)) {
    return false;
  }
  const summoned::SummonedPosition at{.x = summoned.x(),
                                      .y = summoned.y(),
                                      .foothold = summoned.foothold(),
                                      .left = summoned.left()};
  const int32_t toy_level = summoned.skill_level();
  return user.summoned().AddSummoned(*toy, toy_level, at) != nullptr;
}

LONEMS_SKILL_EVENT(SkillId::kMechanic4BotsNTots, SkillEvent::kSummonedRemoved) {
  std::ignore = user.summoned().RemoveSummoned(
      SkillIdValue(SkillId::kUnknownMechanic4Skill1011),
      summoned::SummonedLeaveType::kDefault);
}

// One live bomb area per owner, after its CP 105
LONEMS_ATTACK_HANDLER(SkillId::kMechanic4DistortionBomb) {
  field::Field* field = user.field();
  const int32_t skill_id = SkillIdValue(SkillId::kMechanic4DistortionBomb);
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id);
  const int32_t level =
      stat::GetLearnedSkill(user.character_data(), skill_id).level;
  if (field == nullptr || entry == nullptr || level <= 0 ||
      field->affected_area_pool().CountOwned(user.character_id(), skill_id) >
          0) {
    return;
  }
  std::ignore = field->affected_area_pool().CreateSkillArea(
      user.character_id(), *entry, level,
      {.x = user.position().x, .y = user.position().y}, request.left,
      std::nullopt, field::AffectedAreaClock::now(), field->user_pool());
}

}  // namespace lonems::game::skill
