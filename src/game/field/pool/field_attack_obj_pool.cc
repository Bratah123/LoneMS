#include "game/field/pool/field_attack_obj_pool.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "game/combat/combat.h"
#include "game/constants/field/field_attack_obj_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/field/field.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/field/side_scroll_fly_shooting/side_scroll_fly_shooting.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/temporary_stat.h"
#include "game/summoned/summoned.h"
#include "net/packet.h"
#include "net/packets/field/field_attack_obj_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_summoned.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rate_limit.h"
#include "util/time.h"
#include "wz/field_attack_obj_info.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

// The keydown skill CUserLocal+48128 holds while CP 549 may be sent
constexpr int32_t kArrowPlatterSkill =
    skill::SkillIdValue(skill::SkillId::kRangerArrowPlatter);
// The attackInfo skill that finds the Arrow Blaster's template
constexpr int32_t kArrowBlasterAttackSkill =
    skill::SkillIdValue(skill::SkillId::kUnknownEventSkill1000);
constexpr int32_t kBroadsideSkill =
    skill::SkillIdValue(skill::SkillId::kCaptainBroadside);
constexpr int32_t kBroadsideFifthShellSkill =
    skill::SkillIdValue(skill::SkillId::kUnknownCaptainSkill23);
// MakePhysicalShape 0x1533D9E: CUserLocal+54704 makes every 5th shell 5220023
constexpr int32_t kBroadsideShellsBeforeFifth = 4;

// OnB2BodyResult 0x14DBF55: the summons whose box LP makes the orb request
constexpr auto kHypogramBodySkills = std::to_array<skill::SkillId>({
    skill::SkillId::kResHybrid4HypogramFieldPenetrate,
    skill::SkillId::kResHybrid4HypogramFieldForceField,
});
// OnB2BodyResult 0x14DC159 adds this hyper's x to the orb speed z
constexpr int32_t kHypogramSpeedSkill =
    skill::SkillIdValue(skill::SkillId::kResHybrid4HypogramFieldSpeed);
// SendReservedB2Packet 0xD48E2D-0xD48E43: the box's fixture
constexpr uint16_t kHypogramBoxDensity = 30000;
constexpr uint16_t kHypogramBoxFriction = 0;
constexpr uint16_t kHypogramBoxRestitution = 10;
// OnB2BodyResult 0x14DC041-0x14DC057: the orb's fixture
constexpr uint16_t kHypogramOrbDensity = 100;
constexpr uint16_t kHypogramOrbFriction = 0;
constexpr uint16_t kHypogramOrbRestitution = 10;
// OnB2BodyResult 0x14DC1C2 sends each velocity part times ten
constexpr int64_t kHypogramVelocityScale = 10;
// OnB2BodyResult 0x14DB938 -> BX flag: 0 the owner's bodies, 1 a copy
constexpr uint8_t kOwnerBodiesFlag = 0;
constexpr uint8_t kCopyBodiesFlag = 1;

constexpr int32_t kAimBox2DSkill =
    skill::SkillIdValue(skill::SkillId::kEventCannon1002);
constexpr int32_t kSealHarpoonSkill =
    skill::SkillIdValue(skill::SkillId::kEventSealHarpoon);
// CFieldAttackObj::CreateAct 0x877E60: act 4 + n plays act/attack/n
constexpr uint32_t kFirstAttackAct = 4;
// CUserLocal::FireAimBox2D 0x15376E0 sends friction and restitution 0
constexpr uint16_t kAimBox2DBodyFriction = 0;
constexpr uint16_t kAimBox2DBodyRestitution = 0;

using Cts = stat::CharacterTemporaryStat;

// The buff a boarding gives, by the object's attackInfo skill
struct BoardBuff {
  int32_t skill_id = 0;
  Cts stat = Cts{};
};
// OnTemporaryStatSet 0x16F228C starts the aim, 0x16F2352 the sniping mode
constexpr auto kBoardBuffs = std::to_array<BoardBuff>({
    {.skill_id = kAimBox2DSkill, .stat = Cts::kAimBox2D},
    {.skill_id = kSealHarpoonSkill, .stat = Cts::kCursorSniping},
});

[[nodiscard]] const BoardBuff* FindBoardBuff(const int32_t skill_id) {
  const auto* found =
      std::ranges::find(kBoardBuffs, skill_id, &BoardBuff::skill_id);
  return found != kBoardBuffs.end() ? found : nullptr;
}

void GiveBoardBuff(user::User& user, const int32_t attack_skill_id,
                   const FieldAttackObjClock::time_point now) {
  const BoardBuff* buff = FindBoardBuff(attack_skill_id);
  if (buff == nullptr) {
    return;
  }
  const skill::SkillLevel level =
      skill::GetSkillLevel(user.character_data(), buff->skill_id);
  if (level.level <= 0 || level.entry == nullptr) {
    util::LogWarn("[FieldAttackObj] {} has no level of boarding skill {}",
                  user.character_id(), buff->skill_id);
    return;
  }
  stat::TemporaryStatEntry entry = skill::MakeSkillTemporaryStat(
      buff->stat, level.level, *level.entry, level.level, now);
  if (buff->stat == Cts::kAimBox2D) {
    const std::chrono::milliseconds aim =
        constants::kAimBox2DTimerTotalTime + constants::kAimBox2DBuffSlack;
    entry.duration_ms = static_cast<int32_t>(aim.count());
    entry.expire = now + aim;
  }
  user.buffs().SetTemporaryStat(std::span(&entry, 1));
}

void StripBoardBuff(user::User& user, const int32_t attack_skill_id) {
  const BoardBuff* buff = FindBoardBuff(attack_skill_id);
  if (buff != nullptr &&
      user.buffs().temporary_stats().GetReason(buff->stat) == buff->skill_id) {
    user.buffs().ResetTemporaryStat(buff->skill_id);
  }
}

// RideVehicle from the airplane's attackInfo vehicle skill (80001331)
[[nodiscard]] bool GiveAirplaneRide(user::User& user,
                                    const int32_t vehicle_skill_id,
                                    const FieldAttackObjClock::time_point now) {
  const skill::SkillLevel level =
      skill::GetSkillLevel(user.character_data(), vehicle_skill_id);
  if (level.level <= 0 || level.entry == nullptr) {
    return false;
  }
  std::optional<skill::BuffPlan> plan =
      skill::PlanGenericBuff(*level.entry, level.level, now);
  if (!plan || plan->count == 0) {
    return false;
  }
  // 80001331 time is 60000, the 60 s ride, so it counts milliseconds
  const int32_t ride_ms = level.entry->GetLevelData(level.level).time();
  for (stat::TemporaryStatEntry& entry :
       std::span(plan->stats).first(plan->count)) {
    entry.duration_ms = ride_ms;
    entry.expire = now + std::chrono::milliseconds(ride_ms);
  }
  user.buffs().SetTemporaryStat(plan->entries());
  return true;
}

// A body MakePhysicalShape 0x1533D30 fires while a keydown is held
struct HeldKeydownBody {
  int32_t body_skill_id = 0;
  int32_t held_skill_id = 0;
  int32_t max_offset_x = 0;
};
constexpr auto kHeldKeydownBodies = std::to_array<HeldKeydownBody>({
    {.body_skill_id = kArrowPlatterSkill,
     .held_skill_id = kArrowPlatterSkill,
     .max_offset_x = constants::kMaxB2BodyOffsetX},
    {.body_skill_id = kBroadsideSkill,
     .held_skill_id = kBroadsideSkill,
     .max_offset_x = constants::kMaxBroadsideBodyOffsetX},
    {.body_skill_id = kBroadsideFifthShellSkill,
     .held_skill_id = kBroadsideSkill,
     .max_offset_x = constants::kMaxBroadsideBodyOffsetX},
});

// A body TryDoingShootAttack's MakePhysicalShape fires with no keydown
struct ShotBody {
  int32_t body_skill_id = 0;
  int32_t end_skill_id = 0;
};
// CBox2DMan::Step 0x5A5DC3 ends a 5311010 barrel with a 5310011 attack
constexpr auto kShotBodies = std::to_array<ShotBody>({
    {.body_skill_id =
         skill::SkillIdValue(skill::SkillId::kCannonShooter3MonkeyFury),
     .end_skill_id =
         skill::SkillIdValue(skill::SkillId::kUnknownCannonShooter3Skill11)},
});

[[nodiscard]] const ShotBody* FindShotBody(const int32_t skill_id) {
  const auto* found =
      std::ranges::find(kShotBodies, skill_id, &ShotBody::body_skill_id);
  return found != kShotBodies.end() ? found : nullptr;
}

[[nodiscard]] const HeldKeydownBody* FindHeldKeydownBody(
    const int32_t skill_id) {
  const auto* found = std::ranges::find(kHeldKeydownBodies, skill_id,
                                        &HeldKeydownBody::body_skill_id);
  return found != kHeldKeydownBodies.end() ? found : nullptr;
}

[[nodiscard]] bool IsWithin(const int64_t a, const int64_t b,
                            const int64_t slack) {
  return std::abs(a - b) <= slack;
}

[[nodiscard]] bool IsHypogramBodySkill(const int32_t skill_id) {
  return std::ranges::contains(kHypogramBodySkills,
                               static_cast<skill::SkillId>(skill_id));
}

// Why a Hypogram box or orb does not fit the summon it is built for
[[nodiscard]] std::optional<std::string_view> CheckHypogramBody(
    const B2BodyCreateRequest& request, const summoned::Summoned& summoned) {
  if (request.skill_level != summoned.skill_level()) {
    return "not the summon's level";
  }
  const wz::SkillEntry* entry =
      wz::SkillInfo::Get().GetSkill(summoned.skill_id());
  if (entry == nullptr) {
    return "no Skill.wz entry";
  }
  const wz::SkillLevelData data = entry->GetLevelData(summoned.skill_level());
  const int32_t width = std::abs(data.rb_x() - data.lt_x());
  const int32_t height = std::abs(data.rb_y() - data.lt_y());
  const bool box = request.shape == B2BodyShape::kBox;
  if (box && (std::cmp_not_equal(request.width, width) ||
              std::cmp_not_equal(request.height, height))) {
    return "not the summon's rect";
  }
  // OnB2BodyResult 0x14DBA87 centres the box, and the orb starts there
  const int32_t y = box ? summoned.y() : summoned.y() - (height / 2);
  if (!IsWithin(request.x, summoned.x(), constants::kSummonedBodySlack) ||
      !IsWithin(request.y, y, constants::kSummonedBodySlack)) {
    return "too far from its summon";
  }
  if (summoned.expires() &&
      request.life > std::chrono::ceil<std::chrono::seconds>(summoned.expire() -
                                                             summoned.created())
                         .count()) {
    return "outlives its summon";
  }
  const bool fits = box ? request.density == kHypogramBoxDensity &&
                              request.friction == kHypogramBoxFriction &&
                              request.restitution == kHypogramBoxRestitution
                        : request.density == kHypogramOrbDensity &&
                              request.friction == kHypogramOrbFriction &&
                              request.restitution == kHypogramOrbRestitution;
  if (!fits) {
    return "not the Hypogram fixture";
  }
  return std::nullopt;
}

// The orb speed the sender's client draws its push from, times ten
[[nodiscard]] int64_t GetHypogramOrbSpeed(const user::User& sender,
                                          const summoned::Summoned& summoned) {
  const wz::SkillEntry* entry =
      wz::SkillInfo::Get().GetSkill(summoned.skill_id());
  if (entry == nullptr) {
    return 0;
  }
  int64_t speed = entry->GetLevelData(summoned.skill_level()).z();
  const skill::SkillLevel hyper =
      skill::GetSkillLevel(sender.character_data(), kHypogramSpeedSkill);
  if (hyper.level > 0 && hyper.entry != nullptr) {
    speed += hyper.entry->GetLevelData(hyper.level).x();
  }
  return speed * kHypogramVelocityScale;
}

// Why the owner's held keydown may not have fired the body
[[nodiscard]] std::optional<std::string_view> CheckHeldKeydownBody(
    const user::User& owner, const B2BodyRequest& request,
    const FieldAttackObjClock::time_point now) {
  const std::optional<combat::KeydownHold>& hold =
      owner.skills().keydown_hold();
  const HeldKeydownBody* rule = FindHeldKeydownBody(request.skill_id);
  if (rule == nullptr || !hold || hold->skill_id != rule->held_skill_id ||
      (hold->released
           ? now - *hold->released > constants::kKeydownEndAttackWindow
           : now - hold->last_request > constants::kKeydownHoldTimeout)) {
    return "no live object or held keydown casts it";
  }
  return std::nullopt;
}

constexpr util::RequestBudget kShipShotBudget{
    .burst = int64_t{kMaxShooterShotsPerWindow} * kShooterShotStallSeconds,
    .refill_per_second = int64_t{kMaxShooterShotsPerWindow} /
                         kShooterShotWindow.count()};

[[nodiscard]] size_t MaxLiveShipShots(const int32_t life_ms) {
  const auto held_seconds = std::chrono::ceil<std::chrono::seconds>(
      std::chrono::milliseconds(std::max(life_ms, 0)) +
      constants::kB2BodyAttackSlack);
  return static_cast<size_t>(kShipShotBudget.burst +
                             (kShipShotBudget.refill_per_second *
                              held_seconds.count()));
}

[[nodiscard]] bool IsInsideShipView(const user::User& owner,
                                    const B2BodyRequest& request) {
  const wz::FieldTemplate& view = owner.field()->field_template();
  if (view.vr_left() >= view.vr_right() || view.vr_top() >= view.vr_bottom()) {
    return IsWithin(request.x, owner.position().x,
                    constants::kMaxB2BodyOffsetX) &&
           IsWithin(request.y, owner.position().y,
                    constants::kMaxB2BodyOffsetY);
  }
  return request.x >= view.vr_left() - constants::kMaxB2BodyOffsetX &&
         request.x <= view.vr_right() + constants::kMaxB2BodyOffsetX &&
         request.y >= view.vr_top() - constants::kMaxB2BodyOffsetY &&
         request.y <= view.vr_bottom() + constants::kMaxB2BodyOffsetY;
}

[[nodiscard]] std::optional<std::string_view> CheckSsfShootingBody(
    const user::User& owner, const B2BodyRequest& request) {
  if (!IsLiveShooter(owner)) {
    return "not a live shooter on the airship";
  }
  if (!IsInsideShipView(owner, request)) {
    return "outside the shooter's view";
  }
  if (request.density != constants::kArrowBlasterBodyDensity ||
      request.friction > constants::kMaxHeldArrowBodyFixture ||
      request.restitution > constants::kMaxHeldArrowBodyFixture) {
    return "not the ship's shot fixture";
  }
  return std::nullopt;
}

// Why a held keydown's body may not start where it says
[[nodiscard]] std::optional<std::string_view> CheckHeldKeydownBodyPlace(
    const user::User& owner, const B2BodyRequest& request) {
  const HeldKeydownBody* rule = FindHeldKeydownBody(request.skill_id);
  if (rule == nullptr ||
      !IsWithin(request.x, owner.position().x, rule->max_offset_x) ||
      !IsWithin(request.y, owner.position().y, constants::kMaxB2BodyOffsetY)) {
    return "too far from its owner";
  }
  if (request.density != constants::kArrowBlasterBodyDensity ||
      request.friction > constants::kMaxHeldArrowBodyFixture ||
      request.restitution > constants::kMaxHeldArrowBodyFixture) {
    return "not a held keydown body's fixture";
  }
  return std::nullopt;
}

// Why a shot's body may not start where it says or with its fixture
[[nodiscard]] std::optional<std::string_view> CheckShotBodyPlace(
    const user::User& owner, const B2BodyRequest& request) {
  if (!IsWithin(request.x, owner.position().x,
                constants::kMaxMonkeyFuryBodyOffsetX) ||
      !IsWithin(request.y, owner.position().y,
                constants::kMaxMonkeyFuryBodyOffsetY)) {
    return "too far from its owner";
  }
  if (request.density != constants::kArrowBlasterBodyDensity ||
      request.friction > constants::kMaxHeldArrowBodyFixture ||
      request.restitution > constants::kMaxHeldArrowBodyFixture) {
    return "not a shot body's fixture";
  }
  return std::nullopt;
}

// Why a cannon ball may not leave the boarded cannon
[[nodiscard]] std::optional<std::string_view> CheckAimBox2DBody(
    const user::User& owner, const FieldAttackObj& obj,
    const B2BodyRequest& request, const wz::SkillLevelData& data,
    const FieldAttackObjClock::time_point now) {
  if (request.skill_id != kAimBox2DSkill ||
      owner.buffs().temporary_stats().GetReason(Cts::kAimBox2D) !=
          kAimBox2DSkill) {
    return "no aim buff from this cannon";
  }
  if (obj.shots >= data.bullet_count()) {
    return "past bulletCount";
  }
  if (obj.shots > 0 &&
      now - obj.last_shot < std::chrono::milliseconds(data.sub_time()) -
                                constants::kAimBox2DShotIntervalSlack) {
    return "sooner than subTime";
  }
  // FireAimBox2D starts at the object plus (u, v) plus s along the shot
  const int32_t reach = data.s() + constants::kAimBox2DBodyStartSlack;
  if (!IsWithin(request.x, obj.x, std::abs(data.u()) + reach) ||
      !IsWithin(request.y, obj.y + data.v(), reach)) {
    return "too far from its cannon";
  }
  if (request.density != data.q() ||
      request.friction != kAimBox2DBodyFriction ||
      request.restitution != kAimBox2DBodyRestitution) {
    return "not the cannon's fixture";
  }
  // AIMPOWERBAR scales the aimed force by 0..100 percent
  const int64_t speed_squared =
      (int64_t{request.vx} * request.vx) + (int64_t{request.vy} * request.vy);
  const int64_t aimed_squared =
      (int64_t{data.x()} * data.x()) + (int64_t{data.y()} * data.y());
  if (speed_squared * util::kPercent >
      aimed_squared *
          (util::kPercent + constants::kB2BodySpeedSquaredSlackPercent)) {
    return "faster than the aimed force";
  }
  return std::nullopt;
}

}  // namespace

bool IsShotBodySkill(const int32_t skill_id) {
  return FindShotBody(skill_id) != nullptr;
}

bool IsShotBodyEndSkill(const int32_t skill_id) {
  return std::ranges::contains(kShotBodies, skill_id, &ShotBody::end_skill_id);
}

bool IsPlacedFieldAttackObjSkill(const int32_t skill_id) {
  return skill_id == kArrowBlasterAttackSkill || skill_id == kSealHarpoonSkill;
}

bool IsTrackedB2BodySkill(const int32_t skill_id) {
  return skill_id == kArrowBlasterAttackSkill || skill_id == kAimBox2DSkill ||
         IsSsfShootingBodySkill(skill_id) ||
         FindHeldKeydownBody(skill_id) != nullptr ||
         FindShotBody(skill_id) != nullptr || IsShotBodyEndSkill(skill_id);
}

bool ArrowPlaterObjRequest::Decode(net::InPacket& packet) {
  flip = packet.Decode1() != 0;
  x = static_cast<int32_t>(packet.Decode4());
  y = static_cast<int32_t>(packet.Decode4());
  return !packet.failed();
}

bool FieldAttackObjBoardRequest::Decode(net::InPacket& packet) {
  id = packet.Decode4();
  x = static_cast<int32_t>(packet.Decode4());
  y = static_cast<int32_t>(packet.Decode4());
  return !packet.failed();
}

bool FieldAttackObjGetOffRequest::Decode(net::InPacket& packet) {
  id = packet.Decode4();
  unknown_get_off_flag = packet.Decode1();
  return !packet.failed();
}

bool FieldAttackObjPushActRequest::Decode(net::InPacket& packet) {
  id = packet.Decode4();
  owner_id = packet.Decode4();
  act = packet.Decode4();
  flip = packet.Decode1() != 0;
  return !packet.failed();
}

bool B2BodyCreateRequest::Decode(net::InPacket& packet) {
  owner_id = packet.Decode4();
  owned = packet.Decode1();
  body_serial = packet.Decode4();
  const uint8_t sent_shape = packet.Decode1();
  if (sent_shape != std::to_underlying(B2BodyShape::kCircle) &&
      sent_shape != std::to_underlying(B2BodyShape::kBox)) {
    return false;
  }
  shape = static_cast<B2BodyShape>(sent_shape);
  x = static_cast<int16_t>(packet.Decode2());
  y = static_cast<int16_t>(packet.Decode2());
  if (shape == B2BodyShape::kBox) {
    width = packet.Decode2();
    height = packet.Decode2();
  }
  life = packet.Decode2();
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = packet.Decode2();
  left = packet.Decode1() != 0;
  copy = packet.Decode1();
  density = packet.Decode2();
  friction = packet.Decode2();
  restitution = packet.Decode2();
  return !packet.failed();
}

bool B2BodyVelocityRequest::Decode(net::InPacket& packet) {
  sender_id = packet.Decode4();
  body_id = packet.Decode4();
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = static_cast<int32_t>(packet.Decode4());
  vx = static_cast<int32_t>(packet.Decode4());
  vy = static_cast<int32_t>(packet.Decode4());
  return !packet.failed();
}

bool B2BodyRequest::DecodeType(net::InPacket& packet) {
  type = static_cast<B2BodyType>(packet.Decode2());
  return !packet.failed();
}

bool B2BodyRequest::Decode(net::InPacket& packet) {
  owner_id = packet.Decode4();
  body_serial = packet.Decode4();
  x = static_cast<int16_t>(packet.Decode2());
  y = static_cast<int16_t>(packet.Decode2());
  skill_id = static_cast<int32_t>(packet.Decode4());
  left = packet.Decode1() != 0;
  unknown_flag = packet.Decode1();
  density = packet.Decode2();
  friction = packet.Decode2();
  restitution = packet.Decode2();
  vx = static_cast<int32_t>(packet.Decode4());
  vy = static_cast<int32_t>(packet.Decode4());
  return !packet.failed();
}

void FieldAttackObjPool::OnArrowPlaterObjRequest(
    const user::User& owner, const ArrowPlaterObjRequest& request,
    const FieldAttackObjClock::time_point now, const UserPool& users) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[FieldAttackObj] {} Arrow Blaster refused: {}",
                  owner.character_id(), reason);
  };
  if (owner.dead()) {
    refuse("the character is dead");
    return;
  }
  const std::optional<combat::KeydownHold>& hold =
      owner.skills().keydown_hold();
  if (!hold || hold->skill_id != kArrowPlatterSkill || hold->released ||
      now - hold->last_request > constants::kKeydownHoldTimeout) {
    refuse("no Arrow Platter keydown");
    return;
  }
  const skill::SkillLevel platter =
      skill::GetSkillLevel(owner.character_data(), kArrowPlatterSkill);
  if (platter.level <= 0 || platter.entry == nullptr) {
    refuse("Arrow Platter is not learned");
    return;
  }
  const int32_t lifetime = platter.entry->GetLevelData(platter.level).u();
  if (lifetime <= 0) {
    refuse("no lifetime at this level");
    return;
  }
  if (!IsWithin(request.x, owner.position().x,
                constants::kArrowPlaterObjPlaceSlackX) ||
      !IsWithin(request.y, owner.position().y,
                constants::kArrowPlaterObjPlaceSlackY)) {
    util::LogWarn(
        "[FieldAttackObj] {} Arrow Blaster refused: placed at ({}, {}), user "
        "at ({}, {})",
        owner.character_id(), request.x, request.y, owner.position().x,
        owner.position().y);
    return;
  }
  const wz::FieldAttackObjAttackInfo* attack =
      wz::FieldAttackObjInfo::Get().FindAttackInfo(kArrowBlasterAttackSkill);
  if (attack == nullptr) {
    refuse("no FieldAttackObjInfo template attacks with it");
    return;
  }
  if (const FieldAttackObj* placed =
          FindOwned(owner.character_id(), attack->skill_id)) {
    if (now - placed->created < constants::kMinArrowPlaterObjRequestInterval) {
      refuse("placed again too soon");
      return;
    }
    Remove(placed->id, users);
  }
  if (SkillObjectRoom() == 0) {
    refuse("the field holds the most objects");
    return;
  }
  const ObjectId id = objects_.Insert(
      FieldAttackObj{.template_id = attack->template_id,
                     .owner_id = owner.character_id(),
                     .placed_row = std::nullopt,
                     .shots = 0,
                     .push_acts = 0,
                     .last_shot = now,
                     .attack_skill_id = attack->skill_id,
                     .attack_index = attack->index,
                     .x = request.x,
                     .y = request.y,
                     .flip = request.flip,
                     .created = now,
                     .expires = now + std::chrono::seconds(lifetime),
                     .body_window_start = now,
                     .body_window_count = 0});
  FieldAttackObj* created = objects_.Find(id);
  created->id = id;
  users.Broadcast(net::packets::field_attack_obj::ObjCreatePacket(*created));
  owner.socket().SendPacket(
      net::packets::field_attack_obj::SetAttack(id, created->attack_index));
  util::LogDebug("[FieldAttackObj] {} placed object {} (template {}) for {} s",
                 owner.character_id(), id, created->template_id, lifetime);
}

bool FieldAttackObjPool::OnB2BodyRequest(
    const user::User& owner, const B2BodyRequest& request,
    const int32_t field_id, const FieldAttackObjClock::time_point now,
    const UserPool& users) {
  const auto drop = [&](const std::string_view reason) {
    util::LogDebug("[FieldAttackObj] {} body of skill {} dropped: {}",
                   owner.character_id(), request.skill_id, reason);
  };
  if (request.owner_id != owner.character_id()) {
    drop("sent for another owner");
    return false;
  }
  const ShotBody* shot = FindShotBody(request.skill_id);
  const bool ship_shot = IsSsfShootingBodySkill(request.skill_id);
  FieldAttackObj* obj =
      FindOwnedMutable(owner.character_id(), request.skill_id);
  const bool aim_body = obj != nullptr && obj->placed_row.has_value();
  if (obj != nullptr) {
    if (!aim_body &&
        (!IsWithin(request.x, obj->x, constants::kMaxB2BodyOffsetX) ||
         !IsWithin(request.y, obj->y, constants::kMaxB2BodyOffsetY))) {
      drop("too far from its object");
      return false;
    }
    if (!aim_body &&
        (request.density != constants::kArrowBlasterBodyDensity ||
         request.friction != constants::kArrowBlasterBodyFriction ||
         request.restitution != constants::kArrowBlasterBodyRestitution)) {
      drop("not the Arrow Blaster's fixture");
      return false;
    }
    if (now - obj->body_window_start >= constants::kB2BodyWindow) {
      obj->body_window_start = now;
      obj->body_window_count = 0;
    }
    if (obj->body_window_count >= constants::kMaxB2BodiesPerWindow) {
      util::LogDebug("[FieldAttackObj] {} body of object {} over the rate",
                     owner.character_id(), obj->id);
      return false;
    }
    ++obj->body_window_count;
  } else if (shot != nullptr) {
    if (const auto misplaced = CheckShotBodyPlace(owner, request)) {
      drop(*misplaced);
      return false;
    }
    EraseBodies(now, 0);
    if (std::ranges::any_of(bodies_, [&](const B2Body& body) {
          return body.owner_id == owner.character_id() &&
                 body.skill_id == request.skill_id;
        })) {
      drop("its last body is still live");
      return false;
    }
  } else if (ship_shot) {
    if (const auto refused = CheckSsfShootingBody(owner, request)) {
      drop(*refused);
      return false;
    }
    if (!TakeShipShotBudget(owner.character_id(), now)) {
      drop("over the ship's fire rate");
      return false;
    }
  } else if (const auto refused = CheckHeldKeydownBody(owner, request, now)) {
    drop(*refused);
    return false;
  } else if (!CountBroadsideShell(owner.character_id(), request.skill_id)) {
    drop("the fifth shell out of turn");
    return false;
  } else if (const auto misplaced = CheckHeldKeydownBodyPlace(owner, request)) {
    drop(*misplaced);
    return false;
  }
  const skill::SkillLevel level =
      skill::GetSkillLevel(owner.character_data(), request.skill_id);
  if (level.level <= 0 || level.entry == nullptr) {
    drop("the skill is not learned");
    return false;
  }
  const wz::SkillLevelData data = level.entry->GetLevelData(level.level);
  const int64_t speed_squared =
      (int64_t{request.vx} * request.vx) + (int64_t{request.vy} * request.vy);
  const int64_t aimed_squared =
      (int64_t{data.x()} * data.x()) + (int64_t{data.y()} * data.y());
  const bool aimed_speed =
      ship_shot ? request.vx == data.x()
                : std::abs(speed_squared - aimed_squared) * util::kPercent <=
                      aimed_squared * constants::kB2BodySpeedSquaredSlackPercent;
  if (aim_body) {
    if (const auto refused =
            CheckAimBox2DBody(owner, *obj, request, data, now)) {
      drop(*refused);
      return false;
    }
  } else if (!IsWithin(request.vx, 0, constants::kMaxB2BodyVelocity) ||
             !IsWithin(request.vy, 0, constants::kMaxB2BodyVelocity) ||
             !aimed_speed) {
    drop("not the skill's speed");
    return false;
  }
  EraseBodies(now, 0);
  const auto owned = static_cast<size_t>(
      std::ranges::count(bodies_, owner.character_id(), &B2Body::owner_id));
  const size_t owner_cap = ship_shot ? MaxLiveShipShots(data.time())
                                     : constants::kMaxLiveB2BodiesPerOwner;
  if (owned >= owner_cap ||
      bodies_.size() >= constants::kMaxLiveB2Bodies) {
    drop("too many bodies in flight");
    return false;
  }
  // Box2DObjThough 0x878470 and MakePhysicalShape add tTime to the clock as ms
  const int32_t life_ms =
      aim_body ? std::min<int32_t>(
                     data.time(),
                     std::chrono::duration_cast<std::chrono::milliseconds>(
                         constants::kAimBox2DBodyLife)
                         .count())
               : data.time();
  if (aim_body) {
    ++obj->shots;
    obj->last_shot = now;
  }
  const FieldAttackObjClock::time_point life_end =
      now + std::chrono::milliseconds(life_ms);
  bodies_.push_back(
      B2Body{.owner_id = owner.character_id(),
             .serial = request.body_serial,
             .skill_id = request.skill_id,
             .x = request.x,
             .y = request.y,
             .created = now,
             .attack_deadline = life_end + constants::kB2BodyAttackSlack,
             .hits_left = shot != nullptr ? std::max(data.mob_count(), 1) : 1,
             .end_skill_id = shot != nullptr ? shot->end_skill_id : 0,
             .end_from = life_end - constants::kB2BodyAttackSlack});
  users.BroadcastCoalesced(
      net::packets::user::UserB2BodyResult(owner.character_id(), field_id,
                                           request, life_ms),
      &owner);
  return true;
}

bool FieldAttackObjPool::OnB2BodyCreateRequest(
    const user::User& sender, const B2BodyCreateRequest& request,
    const int32_t field_id, const FieldAttackObjClock::time_point now,
    const UserPool& users) {
  const auto drop = [&](const std::string_view reason) {
    util::LogDebug("[FieldAttackObj] {} body of skill {} dropped: {}",
                   sender.character_id(), request.skill_id, reason);
    return false;
  };
  if (!IsHypogramBodySkill(request.skill_id)) {
    return drop("not a Hypogram body");
  }
  if (!CountSummonedBodyRequest(sender.character_id(), now)) {
    return drop("over the rate");
  }
  EraseGoneSummonedBodies(users);
  const bool box = request.shape == B2BodyShape::kBox;
  SummonedBodies* pending = nullptr;
  if (!box) {
    if (request.owner_id != sender.character_id()) {
      return drop("an orb sent for another owner");
    }
    const auto found =
        std::ranges::find_if(summoned_bodies_, [&](const SummonedBodies& set) {
          return set.receiver_id == sender.character_id() &&
                 set.skill_id == request.skill_id && !set.orb &&
                 set.flag == request.copy;
        });
    if (found == summoned_bodies_.end()) {
      return drop("no box relayed before the orb");
    }
    pending = &*found;
  }
  const uint32_t owner_id = box ? request.owner_id : pending->owner_id;
  const user::User* owner = users.Find(owner_id);
  const summoned::Summoned* summoned =
      owner != nullptr ? owner->summoned().FindSummoned(request.skill_id)
                       : nullptr;
  if (summoned == nullptr ||
      (pending != nullptr && pending->summoned_id != summoned->id())) {
    return drop("no live summon of the owner");
  }
  const bool own = owner_id == sender.character_id();
  const uint8_t flag = own ? kOwnerBodiesFlag : kCopyBodiesFlag;
  if ((request.owned != 0) != own || request.copy != flag) {
    return drop("its flags do not fit the sender");
  }
  if (const auto misfit = CheckHypogramBody(request, *summoned)) {
    return drop(*misfit);
  }
  if (box) {
    if (std::ranges::any_of(summoned_bodies_, [&](const SummonedBodies& set) {
          return set.receiver_id == sender.character_id() &&
                 set.summoned_id == summoned->id();
        })) {
      return drop("the summon's box was relayed already");
    }
    if (summoned_bodies_.size() >= constants::kMaxSummonedBodySets) {
      return drop("too many summon bodies in the field");
    }
    summoned_bodies_.push_back(
        SummonedBodies{.summoned_id = summoned->id(),
                       .owner_id = owner_id,
                       .receiver_id = sender.character_id(),
                       .skill_id = request.skill_id,
                       .flag = flag,
                       .orb = false,
                       .orb_serial = 0,
                       .velocity = false});
  } else {
    pending->orb = true;
    pending->orb_serial = request.body_serial;
  }
  const net::OutPacket packet = net::packets::user::UserB2BodyCreateResult(
      owner_id, field_id, flag, request);
  if (own) {
    users.Broadcast(packet);
  } else {
    sender.socket().SendPacket(packet);
  }
  return true;
}

bool FieldAttackObjPool::OnB2BodyVelocityRequest(
    const user::User& sender, const B2BodyVelocityRequest& request,
    const int32_t field_id, const FieldAttackObjClock::time_point now,
    const UserPool& users) {
  const auto drop = [&](const std::string_view reason) {
    util::LogDebug("[FieldAttackObj] {} push of skill {} dropped: {}",
                   sender.character_id(), request.skill_id, reason);
    return false;
  };
  if (!IsHypogramBodySkill(request.skill_id)) {
    return drop("not a Hypogram body");
  }
  if (request.sender_id != sender.character_id()) {
    return drop("sent for another user");
  }
  if (!CountSummonedBodyRequest(sender.character_id(), now)) {
    return drop("over the rate");
  }
  EraseGoneSummonedBodies(users);
  // A copy's orb takes the receiver's own serial (0x14DB8D4), not the LP id
  const auto found =
      std::ranges::find_if(summoned_bodies_, [&](const SummonedBodies& set) {
        return set.receiver_id == sender.character_id() &&
               set.skill_id == request.skill_id && set.orb && !set.velocity &&
               (set.flag == kCopyBodiesFlag ||
                set.orb_serial == request.body_id);
      });
  if (found == summoned_bodies_.end()) {
    return drop("no relayed orb waits for it");
  }
  const user::User* owner = users.Find(found->owner_id);
  const summoned::Summoned* summoned =
      owner != nullptr ? owner->summoned().FindSummoned(request.skill_id)
                       : nullptr;
  if (summoned == nullptr || summoned->id() != found->summoned_id) {
    return drop("no live summon of the owner");
  }
  if (std::cmp_not_equal(request.skill_level, summoned->skill_level())) {
    return drop("not the summon's level");
  }
  const int64_t speed = GetHypogramOrbSpeed(sender, *summoned);
  if ((int64_t{request.vx} * request.vx) + (int64_t{request.vy} * request.vy) >
      speed * speed) {
    return drop("faster than the orb's speed");
  }
  found->velocity = true;
  const net::OutPacket packet = net::packets::user::UserB2BodySetVelocityResult(
      found->owner_id, field_id, found->owner_id, request.skill_id, request.vx,
      request.vy);
  if (found->flag == kOwnerBodiesFlag) {
    users.BroadcastCoalesced(packet);
  } else {
    sender.socket().SendPacket(packet);
  }
  return true;
}

void FieldAttackObjPool::RemoveSummonedBodies(const ObjectId summoned_id) {
  std::erase_if(summoned_bodies_, [summoned_id](const SummonedBodies& set) {
    return set.summoned_id == summoned_id;
  });
}

bool FieldAttackObjPool::CountSummonedBodyRequest(
    const uint32_t sender_id, const FieldAttackObjClock::time_point now) {
  auto found = std::ranges::find(summoned_body_windows_, sender_id,
                                 &SummonedBodyWindow::sender_id);
  if (found == summoned_body_windows_.end()) {
    summoned_body_windows_.push_back(
        SummonedBodyWindow{.sender_id = sender_id, .start = now, .count = 0});
    found = std::prev(summoned_body_windows_.end());
  }
  if (now - found->start >= constants::kB2BodyWindow) {
    found->start = now;
    found->count = 0;
  }
  if (found->count >= constants::kMaxSummonedBodiesPerWindow) {
    return false;
  }
  ++found->count;
  return true;
}

void FieldAttackObjPool::EraseGoneSummonedBodies(const UserPool& users) {
  std::erase_if(summoned_bodies_, [&users](const SummonedBodies& set) {
    const user::User* owner = users.Find(set.owner_id);
    const summoned::Summoned* summoned =
        owner != nullptr ? owner->summoned().FindSummoned(set.skill_id)
                         : nullptr;
    return summoned == nullptr || summoned->id() != set.summoned_id ||
           users.Find(set.receiver_id) == nullptr;
  });
}

bool FieldAttackObjPool::TakeB2BodyAttack(
    const uint32_t owner_id, const uint32_t serial, const int32_t skill_id,
    const int32_t x, const int32_t y,
    const FieldAttackObjClock::time_point now) {
  const auto found = std::ranges::find_if(bodies_, [&](const B2Body& body) {
    return body.owner_id == owner_id && body.serial == serial;
  });
  if (found == bodies_.end()) {
    return false;
  }
  const B2Body body = *found;
  const int64_t flown_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(now - body.created)
          .count();
  const int64_t reach = constants::kB2BodyTravelSlack +
                        (flown_ms * constants::kMaxB2BodyTravelPerSecond /
                         util::kMillisPerSecond);
  const bool in_reach = now <= body.attack_deadline &&
                        IsWithin(x, body.x, reach) &&
                        IsWithin(y, body.y, reach);
  const bool end_attack =
      body.end_skill_id != 0 && skill_id == body.end_skill_id;
  if (body.end_skill_id == 0 || end_attack) {
    *found = bodies_.back();
    bodies_.pop_back();
    return in_reach &&
           (end_attack ? now >= body.end_from : body.skill_id == skill_id);
  }
  if (body.skill_id != skill_id || found->hits_left <= 0 || !in_reach) {
    return false;
  }
  --found->hits_left;
  return true;
}

bool FieldAttackObjPool::TakeShipShotBudget(
    const uint32_t owner_id, const FieldAttackObjClock::time_point now) {
  auto found = std::ranges::find(ship_shot_budgets_, owner_id,
                                 &ShipShotBudget::owner_id);
  if (found == ship_shot_budgets_.end()) {
    ship_shot_budgets_.push_back(ShipShotBudget{.owner_id = owner_id,
                                                .budget = kShipShotBudget.burst,
                                                .refilled = now});
    found = std::prev(ship_shot_budgets_.end());
  }
  return util::TakeRequestBudget(kShipShotBudget, found->budget,
                                 found->refilled, now);
}

void FieldAttackObjPool::EraseBodies(const FieldAttackObjClock::time_point now,
                                     const uint32_t owner_id) {
  std::erase_if(bodies_, [&](const B2Body& body) {
    return now > body.attack_deadline ||
           (owner_id != 0 && body.owner_id == owner_id);
  });
}

void FieldAttackObjPool::RemoveOwned(const uint32_t owner_id,
                                     const UserPool& users) {
  const FieldAttackObjClock::time_point now = FieldAttackObjClock::now();
  GetOff(owner_id, now, users);
  if (const auto ride = std::ranges::find(airplane_rides_, owner_id,
                                          &AirplaneRide::character_id);
      ride != airplane_rides_.end()) {
    const int32_t vehicle_skill_id = ride->vehicle_skill_id;
    airplane_rides_.erase(ride);
    if (user::User* rider = users.Find(owner_id)) {
      rider->buffs().ResetTemporaryStat(vehicle_skill_id);
    }
  }
  // Erase moves the last object into the hole, which this loop already checked
  for (size_t i = objects_.size(); i > 0; --i) {
    const FieldAttackObj& obj = objects_.objects()[i - 1];
    if (!obj.placed_row && obj.owner_id == owner_id) {
      Remove(obj.id, users);
    }
  }
  EraseBodies(now, owner_id);
  std::erase_if(broadside_shell_counts_,
                [owner_id](const BroadsideShellCount& count) {
                  return count.owner_id == owner_id;
                });
  std::erase_if(summoned_bodies_, [owner_id](const SummonedBodies& set) {
    return set.owner_id == owner_id || set.receiver_id == owner_id;
  });
  std::erase_if(summoned_body_windows_,
                [owner_id](const SummonedBodyWindow& window) {
                  return window.sender_id == owner_id;
                });
  std::erase_if(ship_shot_budgets_, [owner_id](const ShipShotBudget& budget) {
    return budget.owner_id == owner_id;
  });
}

bool FieldAttackObjPool::CountBroadsideShell(const uint32_t owner_id,
                                             const int32_t skill_id) {
  if (skill_id != kBroadsideSkill && skill_id != kBroadsideFifthShellSkill) {
    return true;
  }
  auto found = std::ranges::find(broadside_shell_counts_, owner_id,
                                 &BroadsideShellCount::owner_id);
  if (found == broadside_shell_counts_.end()) {
    broadside_shell_counts_.push_back(
        BroadsideShellCount{.owner_id = owner_id, .shells = 0});
    found = std::prev(broadside_shell_counts_.end());
  }
  if (skill_id == kBroadsideSkill) {
    found->shells = std::min(found->shells + 1, kBroadsideShellsBeforeFifth);
    return true;
  }
  if (found->shells < kBroadsideShellsBeforeFifth) {
    return false;
  }
  found->shells = 0;
  return true;
}

const FieldAttackObj* FieldAttackObjPool::FindOwned(
    const uint32_t owner_id, const int32_t attack_skill_id) const {
  for (const FieldAttackObj& obj : objects_.objects()) {
    if (obj.owner_id == owner_id && obj.attack_skill_id == attack_skill_id) {
      return &obj;
    }
  }
  return nullptr;
}

FieldAttackObj* FieldAttackObjPool::FindOwnedMutable(
    const uint32_t owner_id, const int32_t attack_skill_id) {
  for (FieldAttackObj& obj : objects_.objects()) {
    if (obj.owner_id == owner_id && obj.attack_skill_id == attack_skill_id) {
      return &obj;
    }
  }
  return nullptr;
}

FieldAttackObj* FieldAttackObjPool::FindBoardedMutable(
    const uint32_t character_id) {
  if (character_id == 0) {
    return nullptr;
  }
  for (FieldAttackObj& obj : objects_.objects()) {
    if (obj.placed_row && obj.owner_id == character_id) {
      return &obj;
    }
  }
  return nullptr;
}

const FieldAttackObj* FieldAttackObjPool::FindBoarded(
    const uint32_t character_id) const {
  if (character_id == 0) {
    return nullptr;
  }
  for (const FieldAttackObj& obj : objects_.objects()) {
    if (obj.placed_row && obj.owner_id == character_id) {
      return &obj;
    }
  }
  return nullptr;
}

size_t FieldAttackObjPool::SkillObjectRoom() const {
  const auto gone = static_cast<size_t>(
      std::ranges::count(placed_rows_, PlacedPhase::kGone, &PlacedRow::phase));
  const size_t taken = objects_.size() + gone;
  return taken >= constants::kMaxFieldAttackObjs
             ? 0
             : constants::kMaxFieldAttackObjs - taken;
}

void FieldAttackObjPool::EnablePlaced(
    const wz::FieldTemplate& field_template,
    const FieldAttackObjClock::time_point now) {
  if (!placed_rows_.empty()) {
    util::LogWarn("[FieldAttackObj] placed objects enabled twice");
    return;
  }
  placed_spawns_ = field_template.field_attack_obj_spawns();
  const wz::FieldAttackObjInfo& info = wz::FieldAttackObjInfo::Get();
  for (size_t i = 0; i < placed_spawns_.size(); ++i) {
    const wz::FieldAttackObjSpawn& spawn = placed_spawns_[i];
    if (!spawn.anchored || info.GetTemplate(spawn.template_id) == nullptr) {
      util::LogWarn(
          "[FieldAttackObj] fieldAttackObj row {} (template {}, tag {}) "
          "skipped: no tagged object or template",
          i, spawn.template_id, spawn.tag);
      continue;
    }
    if (placed_rows_.size() >= constants::kMaxPlacedFieldAttackObjs) {
      util::LogWarn("[FieldAttackObj] fieldAttackObj rows past {} skipped",
                    constants::kMaxPlacedFieldAttackObjs);
      break;
    }
    placed_rows_.push_back(
        PlacedRow{.spawn_row = static_cast<uint8_t>(i),
                  .object_id = 0,
                  .phase = PlacedPhase::kFree,
                  .deadline = FieldAttackObjClock::time_point::max()});
    if (CreatePlaced(static_cast<uint8_t>(placed_rows_.size() - 1), now) ==
        nullptr) {
      placed_rows_.pop_back();
      util::LogWarn("[FieldAttackObj] fieldAttackObj row {} skipped: full", i);
    }
  }
  util::LogDebug("[FieldAttackObj] {} placed objects enabled",
                 placed_rows_.size());
}

FieldAttackObj* FieldAttackObjPool::CreatePlaced(
    const uint8_t row, const FieldAttackObjClock::time_point now) {
  PlacedRow& placed = placed_rows_[row];
  const wz::FieldAttackObjSpawn& spawn = placed_spawns_[placed.spawn_row];
  if (objects_.size() >= constants::kMaxFieldAttackObjs) {
    return nullptr;
  }
  // GetConnectAbleAimBox2DSkill 0x8779B0 reads attackInfo 0, the lowest index
  const wz::FieldAttackObjAttackInfo* attack = nullptr;
  for (const wz::FieldAttackObjAttackInfo& info :
       wz::FieldAttackObjInfo::Get().attack_infos()) {
    if (info.template_id == spawn.template_id &&
        (attack == nullptr || info.index < attack->index)) {
      attack = &info;
    }
  }
  const ObjectId id = objects_.Insert(FieldAttackObj{
      .template_id = spawn.template_id,
      .owner_id = 0,
      .placed_row = row,
      .shots = 0,
      .push_acts = 0,
      .last_shot = now,
      .attack_skill_id = attack != nullptr ? attack->skill_id : 0,
      .attack_index = attack != nullptr ? attack->index : uint8_t{0},
      .x = spawn.x,
      .y = spawn.y,
      .flip = spawn.flip,
      .created = now,
      .expires = FieldAttackObjClock::time_point::max(),
      .body_window_start = now,
      .body_window_count = 0});
  FieldAttackObj* created = objects_.Find(id);
  created->id = id;
  placed.object_id = id;
  placed.phase = PlacedPhase::kFree;
  placed.deadline = FieldAttackObjClock::time_point::max();
  return created;
}

void FieldAttackObjPool::DisablePlaced(const UserPool& users) {
  for (const PlacedRow& row : placed_rows_) {
    const FieldAttackObj* obj = objects_.Find(row.object_id);
    if (obj == nullptr) {
      continue;
    }
    const uint32_t rider = obj->owner_id;
    const int32_t attack_skill_id = obj->attack_skill_id;
    Remove(row.object_id, users);
    if (user::User* user = users.Find(rider)) {
      StripBoardBuff(*user, attack_skill_id);
    }
  }
  placed_rows_.clear();
  placed_spawns_ = {};
}

void FieldAttackObjPool::OnBoardRequest(
    user::User& user, const FieldAttackObjBoardRequest& request,
    const FieldAttackObjClock::time_point now, const UserPool& users) {
  FieldAttackObj* obj = objects_.Find(request.id);
  if (obj == nullptr) {
    util::LogDebug("[FieldAttackObj] {} boarding of object {} refused: none",
                   user.character_id(), request.id);
    user.socket().SendPacket(net::packets::wvs_context::StatChanged(
        user.character_data(), 0,
        net::packets::wvs_context::ExclRequestAnswer()));
    return;
  }
  const auto refuse = [&](const std::string_view reason) {
    util::LogDebug("[FieldAttackObj] {} boarding of object {} refused: {}",
                   user.character_id(), obj->id, reason);
    user.socket().SendPacket(net::packets::field_attack_obj::ResultBoard(
        obj->id, false, user.character_id(), obj->owner_id));
  };
  const wz::FieldAttackObjTemplate* fao_template =
      wz::FieldAttackObjInfo::Get().GetTemplate(obj->template_id);
  if (!obj->placed_row || fao_template == nullptr ||
      !fao_template->board_able) {
    refuse("not a boardable placed object");
    return;
  }
  if (obj->owner_id != 0) {
    refuse("someone rides it");
    return;
  }
  if (user.dead()) {
    refuse("the character is dead");
    return;
  }
  if (FindBoarded(user.character_id()) != nullptr) {
    refuse("the character rides another object");
    return;
  }
  if (user.buffs().temporary_stats().GetValue(Cts::kRideVehicle) != 0) {
    refuse("the character rides a vehicle");
    return;
  }
  if (!IsWithin(user.position().x, obj->x, fao_template->range) ||
      !IsWithin(user.position().y, obj->y, fao_template->range)) {
    refuse("out of the template's range");
    return;
  }
  const uint32_t boarder = user.character_id();
  const ObjectId id = obj->id;
  const int32_t template_id = obj->template_id;
  const int32_t attack_skill_id = obj->attack_skill_id;
  obj->owner_id = boarder;
  obj->shots = 0;
  obj->push_acts = 0;
  PlacedRow& row = placed_rows_[*obj->placed_row];
  const bool airplane = IsEventVehicleSkill(attack_skill_id);
  row.phase = airplane ? PlacedPhase::kTakingOff : PlacedPhase::kBoarded;
  row.deadline = airplane ? now + constants::kAirplaneAfterDescTime
                          : FieldAttackObjClock::time_point::max();
  users.Broadcast(
      net::packets::field_attack_obj::ResultBoard(id, true, boarder, boarder));
  GiveBoardBuff(user, attack_skill_id, now);
  util::LogDebug("[FieldAttackObj] {} boarded object {} (template {})", boarder,
                 id, template_id);
}

void FieldAttackObjPool::OnGetOffRequest(
    const user::User& user, const FieldAttackObjGetOffRequest& request,
    const FieldAttackObjClock::time_point now, const UserPool& users) {
  FieldAttackObj* obj = objects_.Find(request.id);
  if (obj == nullptr) {
    util::LogDebug("[FieldAttackObj] {} get off object {} refused: none",
                   user.character_id(), request.id);
    user.socket().SendPacket(net::packets::wvs_context::StatChanged(
        user.character_data(), 0,
        net::packets::wvs_context::ExclRequestAnswer()));
    return;
  }
  if (!obj->placed_row || obj->owner_id != user.character_id()) {
    util::LogDebug(
        "[FieldAttackObj] {} get off object {} refused: not its boarder",
        user.character_id(), obj->id);
    user.socket().SendPacket(
        net::packets::field_attack_obj::ResultGetOff(obj->id, false));
    return;
  }
  util::LogDebug("[FieldAttackObj] {} gets off object {} (flag {})",
                 user.character_id(), obj->id, request.unknown_get_off_flag);
  Unboard(*obj, now, users);
}

void FieldAttackObjPool::OnPushActRequest(
    const user::User& user, const FieldAttackObjPushActRequest& request,
    const UserPool& users) {
  FieldAttackObj* obj = objects_.Find(request.id);
  const auto drop = [&](const std::string_view reason) {
    util::LogDebug("[FieldAttackObj] {} push act {} on object {} dropped: {}",
                   user.character_id(), request.act, request.id, reason);
  };
  if (obj == nullptr || !obj->placed_row ||
      obj->owner_id != user.character_id() ||
      request.owner_id != user.character_id()) {
    drop("not its boarder");
    return;
  }
  // DoActiveFiledAttackObjSkill 0x87A060 pushes only an aim skill's act
  if (obj->attack_skill_id != kAimBox2DSkill ||
      request.act != kFirstAttackAct + obj->attack_index) {
    drop("not the cannon's attack act");
    return;
  }
  const skill::SkillLevel level =
      skill::GetSkillLevel(user.character_data(), kAimBox2DSkill);
  if (level.level <= 0 || level.entry == nullptr ||
      obj->push_acts >= level.entry->GetLevelData(level.level).bullet_count()) {
    drop("past bulletCount");
    return;
  }
  ++obj->push_acts;
  users.Broadcast(net::packets::field_attack_obj::FieldAttackObjPushAct(
                      obj->id, request.act, request.flip),
                  &user);
}

void FieldAttackObjPool::GetOff(const uint32_t character_id,
                                const FieldAttackObjClock::time_point now,
                                const UserPool& users) {
  if (FieldAttackObj* obj = FindBoardedMutable(character_id)) {
    Unboard(*obj, now, users);
  }
}

void FieldAttackObjPool::Unboard(FieldAttackObj& obj,
                                 const FieldAttackObjClock::time_point now,
                                 const UserPool& users) {
  const uint32_t rider = obj.owner_id;
  const int32_t attack_skill_id = obj.attack_skill_id;
  obj.owner_id = 0;
  obj.shots = 0;
  obj.push_acts = 0;
  if (obj.placed_row) {
    PlacedRow& row = placed_rows_[*obj.placed_row];
    row.phase = PlacedPhase::kLeaving;
    row.deadline =
        now + std::chrono::seconds(placed_spawns_[row.spawn_row].destroy_time);
  }
  users.Broadcast(net::packets::field_attack_obj::ResultGetOff(obj.id, true));
  if (user::User* user = users.Find(rider)) {
    StripBoardBuff(*user, attack_skill_id);
  }
}

bool FieldAttackObjPool::HasAirplaneRide(const uint32_t character_id) const {
  return std::ranges::contains(airplane_rides_, character_id,
                               &AirplaneRide::character_id);
}

void FieldAttackObjPool::EndAirplaneRide(const uint32_t character_id) {
  std::erase_if(airplane_rides_, [character_id](const AirplaneRide& ride) {
    return ride.character_id == character_id;
  });
}

bool FieldAttackObjPool::TakeHarpoonSeal(
    const ObjectId mob_id, const std::chrono::seconds sealed_cooltime,
    const FieldAttackObjClock::time_point now) {
  std::erase_if(harpoon_seals_,
                [now](const HarpoonSeal& seal) { return seal.ready <= now; });
  if (std::ranges::contains(harpoon_seals_, mob_id, &HarpoonSeal::mob_id) ||
      harpoon_seals_.size() >= constants::kMaxSealedMobs) {
    return false;
  }
  harpoon_seals_.push_back(
      HarpoonSeal{.mob_id = mob_id, .ready = now + sealed_cooltime});
  return true;
}

void FieldAttackObjPool::TakeOff(PlacedRow& row,
                                 const FieldAttackObjClock::time_point now,
                                 const UserPool& users) {
  const std::chrono::seconds regen(placed_spawns_[row.spawn_row].regen_time);
  FieldAttackObj* obj = objects_.Find(row.object_id);
  if (obj == nullptr) {
    row.phase = PlacedPhase::kGone;
    row.deadline = now + regen;
    return;
  }
  const uint32_t rider = obj->owner_id;
  const int32_t vehicle_skill_id = obj->attack_skill_id;
  const ObjectId id = obj->id;
  obj->owner_id = 0;
  users.Broadcast(net::packets::field_attack_obj::ResultGetOff(id, true));
  Remove(id, users);
  row.object_id = 0;
  row.phase = PlacedPhase::kGone;
  row.deadline = now + regen;
  user::User* user = users.Find(rider);
  if (user == nullptr || user->dead() ||
      !GiveAirplaneRide(*user, vehicle_skill_id, now)) {
    util::LogDebug("[FieldAttackObj] {} airplane {} took off with no rider",
                   rider, id);
    return;
  }
  EndAirplaneRide(rider);
  airplane_rides_.push_back(AirplaneRide{.character_id = rider,
                                         .vehicle_skill_id = vehicle_skill_id});
}

void FieldAttackObjPool::UpdatePlaced(const FieldAttackObjClock::time_point now,
                                      const UserPool& users) {
  for (size_t i = 0; i < placed_rows_.size(); ++i) {
    PlacedRow& row = placed_rows_[i];
    if (row.deadline > now) {
      continue;
    }
    const std::chrono::seconds regen(placed_spawns_[row.spawn_row].regen_time);
    switch (row.phase) {
      case PlacedPhase::kTakingOff:
        TakeOff(row, now, users);
        break;
      case PlacedPhase::kLeaving:
        Remove(row.object_id, users);
        row.object_id = 0;
        row.phase = PlacedPhase::kGone;
        row.deadline = now + regen;
        break;
      case PlacedPhase::kGone:
        if (const FieldAttackObj* created =
                CreatePlaced(static_cast<uint8_t>(i), now)) {
          users.Broadcast(
              net::packets::field_attack_obj::ObjCreatePacket(*created));
        } else {
          row.deadline = now + regen;
        }
        break;
      case PlacedPhase::kFree:
      case PlacedPhase::kBoarded:
        break;
    }
  }
}

void FieldAttackObjPool::SendEnterField(const user::User& user) const {
  for (const FieldAttackObj& obj : objects_.objects()) {
    user.socket().SendPacket(
        net::packets::field_attack_obj::FieldAttackObjSendAll(obj));
  }
}

void FieldAttackObjPool::Update(const FieldAttackObjClock::time_point now,
                                const UserPool& users) {
  // Erase moves the last object into the hole, which this loop already checked
  for (size_t i = objects_.size(); i > 0; --i) {
    const FieldAttackObj& obj = objects_.objects()[i - 1];
    if (now >= obj.expires) {
      Remove(obj.id, users);
    }
  }
  EraseBodies(now, 0);
  if (!placed_rows_.empty()) {
    UpdatePlaced(now, users);
  }
}

void FieldAttackObjPool::Remove(const ObjectId id, const UserPool& users) {
  if (objects_.Find(id) == nullptr) {
    return;
  }
  users.Broadcast(net::packets::field_attack_obj::ObjRemovePacketByKey(id));
  objects_.Erase(id);
}

}  // namespace lonems::game::field
