#include "game/field/encounter/gollux/hazards.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/combat_constants.h"
#include "game/constants/giant_boss_constants.h"
#include "game/field/encounter/gollux/gollux.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/mob/mob_geometry.h"
#include "net/client_socket.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/user/user_packet.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "wz/effect_art_info.h"

namespace lonems::game::field {
namespace {

using namespace std::chrono_literals;
using Cts = stat::CharacterTemporaryStat;
constexpr auto kHazardFields = std::to_array<int32_t>(
    {constants::kGiantBossAbdomen, constants::kGiantBossRightShoulder,
     constants::kGiantBossLeftShoulder, constants::kGiantBossHead});
constexpr size_t kAbdomenRoom = 0;
constexpr size_t kRightShoulderRoom = 1;
constexpr size_t kLeftShoulderRoom = 2;
constexpr size_t kHeadRoom = 3;
constexpr size_t kAbdomenLane = 0;
constexpr size_t kHeadLane = 1;
constexpr int32_t kGolluxCore = 8630005;
constexpr int32_t kGolluxStackSkill = 800;
constexpr int32_t kGolluxStackLevel = 1;
constexpr uint8_t kBothShoulders = constants::kGiantBossRightShoulderBit |
                                   constants::kGiantBossLeftShoulderBit;
constexpr int32_t kGolluxStackReason =
    mob::MobSkillReason(kGolluxStackSkill, kGolluxStackLevel);
constexpr int32_t kDazzleSkill = mob::MobSkillIdValue(mob::MobSkillId::kDazzle);
constexpr int32_t kBombSkill = mob::MobSkillIdValue(mob::MobSkillId::kUserBomb);
constexpr int32_t kDazzleLevel = 3;
constexpr std::array kDazzleTemplates{9390612, 9390600};
constexpr std::array kFirstWalker{9390620, 9390622};
constexpr auto kWalkerInterval = 10s;
constexpr auto kCatcherInterval = 12s;
constexpr auto kCatcherReportTolerance = 350ms;
constexpr auto kCatcherReportLife = 1s;
constexpr auto kWalkerStep = 250ms;
// CMob::MoveAction2RawAction 0x738520 -> walk with facing in the low bit
constexpr uint8_t kWalkerMoveRight = 2;
constexpr int32_t kHeadSpawnX = 650;
constexpr int32_t kFloorEdgeInset = 64;
// Physics.img walkSpeed, the pixels a second a mob at 100 percent walks
constexpr int32_t kWalkBaseSpeed = 125;
// CMob::SetShoeAttr 0xAB2800 -> walk speed percent, never under 10 or past 140
constexpr int32_t kMinWalkSpeedPercent = 10;
constexpr int32_t kMaxWalkSpeedPercent = 140;
constexpr int32_t kKnockbackDistance = 180;
// The 250 ms update explodes a bomb before its stat runs out on its own
constexpr auto kBombStatGrace = 1s;
constexpr mob::MobSpawnTraits kWalkerTraits{.move_control =
                                                mob::MobMoveControl::kServer};

enum class CatcherHit { kStone, kHand, kKnockback };
struct CatcherProfile {
  std::string_view key;
  CatcherHit hit;
  uint8_t limb = 0;
};
constexpr std::array kCatcherProfiles{
    CatcherProfile{.key = "DropStoneGiantBoss1", .hit = CatcherHit::kStone},
    CatcherProfile{.key = "palmAttackGiantBossL",
                   .hit = CatcherHit::kHand,
                   .limb = constants::kGiantBossRightShoulderBit},
    CatcherProfile{.key = "DropPunchGiantBossR",
                   .hit = CatcherHit::kHand,
                   .limb = constants::kGiantBossLeftShoulderBit},
    CatcherProfile{.key = "KnockBackGiantBossL",
                   .hit = CatcherHit::kKnockback,
                   .limb = constants::kGiantBossRightShoulderBit},
    CatcherProfile{.key = "DropStoneGiantBoss2", .hit = CatcherHit::kStone},
    CatcherProfile{.key = "palmAttackGiantBossR",
                   .hit = CatcherHit::kHand,
                   .limb = constants::kGiantBossLeftShoulderBit},
    CatcherProfile{.key = "DropPunchGiantBossL",
                   .hit = CatcherHit::kHand,
                   .limb = constants::kGiantBossRightShoulderBit},
    CatcherProfile{.key = "KnockBackGiantBossR",
                   .hit = CatcherHit::kKnockback,
                   .limb = constants::kGiantBossLeftShoulderBit},
    CatcherProfile{.key = "DropStoneGiantBoss3", .hit = CatcherHit::kStone},
    CatcherProfile{.key = "DropPunchGiantBoss", .hit = CatcherHit::kHand}};

struct CoreLane {
  int16_t floor_sn = 0;
  int16_t y = 0;
  std::array<int16_t, 2> start{};
  std::array<int16_t, 2> speed_percent{};
  mob::MobRect rect;
};
struct GiantBossHazardData {
  bool valid = false;
  std::array<CoreLane, 2> lanes;
  std::array<const wz::FallingCatcherArt*, kCatcherProfiles.size()> art{};
};

size_t HazardRoomIndex(const int32_t field) {
  return static_cast<size_t>(std::ranges::find(kHazardFields, field) -
                             kHazardFields.begin());
}

const GiantBossHazardData& HazardData() {
  static const auto content = [] -> GiantBossHazardData {
    GiantBossHazardData data;
    const auto* core = wz::ReactorInfo::Get().GetReactorTemplate(kGolluxCore);
    if (core == nullptr || core->states().empty()) {
      return {};
    }
    const auto events = core->states().front().events;
    const auto event = std::ranges::find(events, 10, &wz::ReactorEvent::type);
    if (event == events.end()) {
      return {};
    }
    for (size_t i = 0; i < data.lanes.size(); ++i) {
      const auto* field = wz::FieldInfo::Get().GetField(
          i == 0 ? constants::kGiantBossAbdomen : constants::kGiantBossHead);
      if (field == nullptr) {
        return {};
      }
      const auto reactors = field->reactors();
      const auto placed =
          std::ranges::find(reactors, kGolluxCore, &wz::FieldReactor::id);
      if (placed == reactors.end()) {
        return {};
      }
      const auto point = GetFootholdUnderneath(*field, placed->x, placed->y);
      const auto* floor = point ? field->GetFoothold(point->foothold) : nullptr;
      if (floor == nullptr || floor->y1 != floor->y2 ||
          floor->x1 + kFloorEdgeInset >= floor->x2 - kFloorEdgeInset) {
        return {};
      }
      CoreLane& lane = data.lanes[i];
      lane.y = floor->y1;
      lane.floor_sn = floor->sn;
      lane.rect = {.left = placed->x + event->lt.x,
                   .top = placed->y + event->lt.y,
                   .right = placed->x + event->rb.x,
                   .bottom = placed->y + event->rb.y};
      lane.start =
          i == 0 ? std::array<int16_t, 2>{static_cast<int16_t>(floor->x1 +
                                                               kFloorEdgeInset),
                                          static_cast<int16_t>(floor->x2 -
                                                               kFloorEdgeInset)}
                 : std::array<int16_t, 2>{-kHeadSpawnX, kHeadSpawnX};
      for (int side = 0; side < 2; ++side) {
        const auto* walker =
            wz::MobInfo::Get().GetMobTemplate(kFirstWalker[i] + side);
        if (walker == nullptr || lane.start[side] < floor->x1 ||
            lane.start[side] > floor->x2) {
          return {};
        }
        lane.speed_percent[side] = static_cast<int16_t>(
            std::clamp(util::kPercent32 + walker->speed(), kMinWalkSpeedPercent,
                       kMaxWalkSpeedPercent));
      }
    }
    for (size_t i = 0; i < data.art.size(); ++i) {
      data.art[i] =
          wz::EffectArtInfo::Get().GetFallingCatcher(kCatcherProfiles[i].key);
      if (data.art[i] == nullptr) {
        return {};
      }
    }
    const auto* curse = wz::SkillInfo::Get().GetMobSkillLevelData(
        kGolluxStackSkill, kGolluxStackLevel);
    if (curse == nullptr || curse->limit != 5 || curse->add_dam.size() < 5) {
      return {};
    }
    for (int32_t level = 5; level <= 7; ++level) {
      if (mob::GetUsableDiseaseLevel(kBombSkill, level) == nullptr) {
        return {};
      }
    }
    data.valid =
        mob::GetUsableDiseaseLevel(kDazzleSkill, kDazzleLevel) != nullptr;
    return data;
  }();
  return content;
}

bool BodyOverlaps(const user::FieldPosition& at, const mob::MobRect& rect) {
  return at.x + constants::kUserBodyHalfWidth >= rect.left &&
         at.x - constants::kUserBodyHalfWidth <= rect.right &&
         at.y >= rect.top && at.y - constants::kUserBodyHeight <= rect.bottom;
}

bool MatchingNativeStrike(const CatcherProfile& profile,
                          const wz::MobAttackInfo& attack) {
  if (profile.hit == CatcherHit::kStone) {
    return false;
  }
  if (profile.hit == CatcherHit::kKnockback) {
    return attack.knockback != 0 && attack.one_way == 0 &&
           attack.only_fsm == 0 && attack.magic == 0;
  }
  if (profile.limb == 0) {
    return attack.type == 6 || attack.one_way != 0;
  }
  if (attack.one_way == 0) {
    return false;
  }
  const uint8_t side = attack.one_way < 0
                           ? constants::kGiantBossRightShoulderBit
                           : constants::kGiantBossLeftShoulderBit;
  return profile.limb == side;
}

template <typename Func>
void ForLivingMembers(Field& field, const Func& effect) {
  std::array<uint32_t, world::party::kMaxPartyMembers> ids{};
  size_t count = 0;
  for (const auto* user : field.user_pool().users()) {
    if (count < ids.size() &&
        field.instance()->IsMember(user->character_id()) && !user->dead()) {
      ids[count++] = user->character_id();
    }
  }
  for (const uint32_t cid : std::span(ids).first(count)) {
    if (auto* user = field.user_pool().Find(cid);
        user != nullptr && !user->dead()) {
      effect(*user);
    }
  }
}

void SetGolluxStat(user::User& user, const Cts stat, const int32_t value,
                   const int32_t reason, const int32_t seconds,
                   const FieldClock::time_point now,
                   const FieldClock::duration grace = {}) {
  stat::TemporaryStatEntry entry;
  entry.stat = stat;
  entry.value = value;
  entry.reason = reason;
  entry.duration_ms = seconds * util::kMillisPerSecond32;
  entry.expire = seconds > 0 ? now + std::chrono::seconds(seconds) + grace
                             : FieldClock::time_point::max();
  user.SetTemporaryStat(std::span(&entry, 1));
}

void IncrementVeilstone(user::User& user, const FieldClock::time_point now) {
  const auto* data = wz::SkillInfo::Get().GetMobSkillLevelData(
      kGolluxStackSkill, kGolluxStackLevel);
  const int32_t next =
      user.temporary_stats().GetValue(Cts::kMobAddDamStack) + 1;
  if (next >= data->limit) {
    user.ResetTemporaryStat(kGolluxStackReason);
    user.IncHp(-user.character_data().character_stat().hp);
    return;
  }
  SetGolluxStat(user, Cts::kMobAddDamStack, next, kGolluxStackReason, 0, now);
}

int32_t BossPercentDamage(const user::User& user, const int32_t percent) {
  return static_cast<int32_t>(int64_t{user.basic_stat().mhp} *
                              std::clamp(percent, 0, util::kPercent32) /
                              util::kPercent32);
}

}  // namespace

bool ValidateGiantBossHazards() {
  if (!HazardData().valid) {
    util::LogError("[Gollux] Invalid core, hazard art, mob or disease data");
    return false;
  }
  return true;
}

bool GiantBossHazards::Marked(const user::User& user) {
  const auto* mark = user.temporary_stats().Get(Cts::kMobAddDamStack);
  return mark != nullptr && mark->reason == kGolluxStackReason &&
         mark->value > 0;
}

bool GiantBossHazards::IsWalker(const int32_t field_id,
                                const ObjectId oid) const {
  const size_t index = HazardRoomIndex(field_id);
  return oid != 0 && index < rooms_.size() &&
         std::ranges::contains(rooms_[index].walkers, oid, &Walker::oid);
}

void GiantBossHazards::CoreContact(Field& field, const ObjectId reactor,
                                   const ObjectId mob,
                                   const FieldClock::time_point now) {
  const size_t i = HazardRoomIndex(field.field_id());
  if ((i != kAbdomenRoom && i != kHeadRoom) ||
      !IsWalker(field.field_id(), mob)) {
    return;
  }
  Room& room = rooms_[i];
  const auto* encounter = GiantBossEncounter::Find(field);
  const auto* stage = field.mob_pool().Find(room.boss);
  const auto* core = field.reactor_pool().Find(reactor);
  const auto* walker = field.mob_pool().Find(mob);
  if (encounter == nullptr ||
      encounter->ActiveBoss(field.field_id()) != room.boss ||
      stage == nullptr || stage->dead() || reactor != room.core ||
      core == nullptr || core->reactor_template->template_id() != kGolluxCore ||
      walker == nullptr || walker->dead() ||
      !HazardData()
           .lanes[i == kHeadRoom ? kHeadLane : kAbdomenLane]
           .rect.Contains(walker->x(), walker->y())) {
    return;
  }
  *std::ranges::find(room.walkers, mob, &Walker::oid) = {};
  if (field.RemoveMob(mob, mob::MobLeaveType::kRemove, now)) {
    ForLivingMembers(
        field, [now](user::User& user) { IncrementVeilstone(user, now); });
  }
}

void GiantBossHazards::UpdateWalkers(Field& field, Room& room,
                                     const FieldClock::time_point now) {
  const size_t lane_index =
      field.field_id() == constants::kGiantBossHead ? kHeadLane : kAbdomenLane;
  const CoreLane& lane = HazardData().lanes[lane_index];
  const int32_t center = (lane.rect.left + lane.rect.right) / 2;
  for (auto& track : room.walkers) {
    if (track.oid == 0) {
      continue;
    }
    auto* walker = field.mob_pool().Find(track.oid);
    if (walker == nullptr || walker->dead()) {
      track = {};
      continue;
    }
    const bool left = track.start_x > center;
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(now - track.born);
    const auto distance = std::min<int64_t>(
        std::abs(track.start_x - center),
        elapsed.count() * kWalkBaseSpeed * track.speed_percent /
            (util::kMillisPerSecond * util::kPercent32));
    const int16_t x =
        static_cast<int16_t>(track.start_x + (left ? -distance : distance));
    if (x != walker->x()) {
      MovePathElem step;
      step.x = x;
      step.y = lane.y;
      const int32_t speed =
          kWalkBaseSpeed * track.speed_percent / util::kPercent32;
      step.vx = static_cast<int16_t>(left ? -speed : speed);
      step.fh = static_cast<uint16_t>(lane.floor_sn);
      step.move_action = kWalkerMoveRight | static_cast<uint8_t>(left);
      step.elapse = kWalkerStep.count();
      const auto path = MovePath::GroundStep(walker->x(), walker->y(), step);
      const net::packets::mob_pool::MobMoveInfo move{};
      walker->OnMove(x, lane.y, step.move_action, lane.floor_sn);
      field.user_pool().BroadcastCoalesced(
          net::packets::mob_pool::MobMove(track.oid, move, path));
    }
    CoreContact(field, room.core, track.oid, now);
  }
  if (field.user_pool().empty()) {
    room.wave = {};
  } else if (room.wave == FieldClock::time_point{}) {
    room.wave = now + kWalkerInterval;
  } else if (now >= room.wave) {
    room.wave = now + kWalkerInterval;
    for (int side = 0; side < 2; ++side) {
      auto* free = std::ranges::find(room.walkers, 0U, &Walker::oid);
      if (free == room.walkers.end()) {
        break;
      }
      if (const auto oid = field.SpawnMobWithMaxHp(
              kFirstWalker[lane_index] + side, lane.start[side], lane.y,
              mob::MobAppearType::kRegen, 0, kWalkerTraits)) {
        *free = {.oid = *oid,
                 .start_x = lane.start[side],
                 .speed_percent = lane.speed_percent[side],
                 .born = now};
      }
    }
  }
}

void GiantBossHazards::Warn(Field& field, Room& room, const uint8_t mask,
                            const FieldClock::time_point now) {
  if (room.warning == FieldClock::time_point{}) {
    room.warning = now + kCatcherInterval;
    return;
  }
  if (now < room.warning) {
    return;
  }
  room.warning = now + kCatcherInterval;
  const auto index = HazardRoomIndex(field.field_id());
  size_t effect = 0;
  bool selected = false;
  for (size_t i = 0; i < kCatcherProfiles.size(); ++i) {
    effect = room.sequence++ % kCatcherProfiles.size();
    const auto& profile = kCatcherProfiles[effect];
    if (room.native_until[effect] > now || (profile.limb & mask) != 0 ||
        (index == kAbdomenRoom && profile.hit != CatcherHit::kStone) ||
        (index == kRightShoulderRoom &&
         profile.limb == constants::kGiantBossLeftShoulderBit) ||
        (index == kLeftShoulderRoom &&
         profile.limb == constants::kGiantBossRightShoulderBit) ||
        (profile.hit == CatcherHit::kHand && profile.limb == 0 &&
         (mask & kBothShoulders) != 0)) {
      continue;
    }
    selected = true;
    break;
  }
  if (!selected) {
    return;
  }
  Catcher next;
  size_t count = 0;
  ForLivingMembers(field, [&](const user::User& user) {
    if (count < next.exposed.size()) {
      next.exposed[count++] = user.character_id();
    }
  });
  if (count == 0) {
    return;
  }
  const auto* target =
      field.user_pool().Find(next.exposed[(room.sequence - 1) % count]);
  const auto& profile = kCatcherProfiles[effect];
  const auto* caster = field.mob_pool().Find(room.boss);
  if (target == nullptr || caster == nullptr) {
    return;
  }
  int32_t x = target->position().x;
  if (index == kHeadRoom && profile.limb != 0) {
    const bool screen_left =
        profile.limb == constants::kGiantBossRightShoulderBit;
    const int32_t offset = std::abs(x - caster->x());
    x = caster->x() + (screen_left ? -offset : offset);
  }
  const auto floor =
      GetFootholdUnderneath(field.field_template(), x, target->position().y);
  if (!std::in_range<int16_t>(x) || !floor ||
      !std::in_range<int16_t>(floor->y) ||
      !field.IsFootholdActive(floor->foothold)) {
    return;
  }
  if (++next_key_ == 0) {
    ++next_key_;
  }
  const auto* art = HazardData().art[effect];
  next.key = next_key_;
  next.x = static_cast<int16_t>(x);
  next.y = static_cast<int16_t>(floor->y);
  next.effect = effect;
  next.impact = now + std::chrono::milliseconds(art->warning_ms +
                                                kDebuffObjOneShotTailMs);
  room.site = next;
  field.user_pool().Broadcast(net::packets::field::FieldCreateFallingCatcher(
      art->effect, next.key, next.x, next.y));
}

void GiantBossHazards::Catch(user::User& user, const uint32_t argument,
                             const FieldClock::time_point now) {
  Field* field = user.field();
  if (field == nullptr || user.dead() || argument == 0) {
    return;
  }
  const size_t index = HazardRoomIndex(field->field_id());
  if (index == rooms_.size()) {
    return;
  }
  Room& room = rooms_[index];
  Catcher& site = room.site;
  auto* exposed = std::ranges::find(site.exposed, user.character_id());
  const auto* boss = field->mob_pool().Find(room.boss);
  const auto* encounter = GiantBossEncounter::From(user);
  if (encounter == nullptr ||
      encounter->ActiveBoss(field->field_id()) != room.boss ||
      boss == nullptr || boss->dead() || site.key != argument ||
      exposed == site.exposed.end() ||
      now + kCatcherReportTolerance < site.impact ||
      now > site.impact + kCatcherReportLife) {
    return;
  }
  const auto& range = HazardData().art[site.effect]->range;
  const mob::MobRect area{.left = site.x + range.left,
                          .top = site.y + range.top,
                          .right = site.x + range.right,
                          .bottom = site.y + range.bottom};
  if (!BodyOverlaps(user.position(), area)) {
    return;
  }
  *exposed = 0;
  site.applied = true;
  const CatcherProfile& profile = kCatcherProfiles[site.effect];
  if (profile.hit == CatcherHit::kKnockback) {
    const int32_t offset = profile.limb == constants::kGiantBossRightShoulderBit
                               ? -kKnockbackDistance
                               : kKnockbackDistance;
    const int32_t dest = user.position().x + offset;
    if (std::in_range<int16_t>(dest)) {
      auto at = user.position();
      at.x = static_cast<int16_t>(dest);
      const auto ground =
          GetFootholdUnderneath(field->field_template(), dest, at.y);
      at.foothold = ground && ground->y == at.y &&
                            field->IsFootholdActive(ground->foothold)
                        ? static_cast<uint16_t>(ground->foothold)
                        : 0;
      user.OnMove(at);
      user.socket().SendPacket(net::packets::user::UserTeleportByCalling(
          false, net::packets::user::TeleportCallingType::kNoEcho,
          user.character_id(), at.x, at.y));
    }
    return;
  }
  constexpr int32_t kStoneDamagePercent = 25;
  user.OnHit(BossPercentDamage(user, profile.hit == CatcherHit::kStone
                                         ? kStoneDamagePercent
                                         : util::kPercent32));
}

void GiantBossHazards::Update(Field& field, const ObjectId boss,
                              const uint8_t mask,
                              const FieldClock::time_point now) {
  const size_t index = HazardRoomIndex(field.field_id());
  if (index == rooms_.size() || !HazardData().valid) {
    return;
  }
  Room& room = rooms_[index];
  room.boss = boss;
  const auto* live = field.mob_pool().Find(boss);
  if (live == nullptr || live->dead()) {
    return;
  }
  UpdateBombs(field, now);
  if (room.site.key != 0 && !room.site.swept && now >= room.site.impact) {
    room.site.swept = true;
    const uint32_t key = room.site.key;
    ForLivingMembers(field, [&](user::User& user) { Catch(user, key, now); });
  }
  if (index == kAbdomenRoom || index == kHeadRoom) {
    if (room.core == 0) {
      for (const auto& reactor : field.reactor_pool().reactors()) {
        if (reactor.reactor_template->template_id() == kGolluxCore) {
          room.core = reactor.object_id;
          break;
        }
      }
    }
    if (room.core != 0) {
      UpdateWalkers(field, room, now);
    }
  }
  if (field.user_pool().empty()) {
    room.warning = {};
  } else {
    Warn(field, room, mask, now);
  }
}

bool GiantBossHazards::NativeAttack(const int32_t field_id,
                                    const mob::Mob& boss, const int32_t slot,
                                    const int32_t attack_after,
                                    const FieldClock::time_point now) {
  const size_t i = HazardRoomIndex(field_id);
  const auto attacks = boss.mob_template().attacks();
  if (i == rooms_.size() || slot < 0 ||
      std::cmp_greater_equal(slot, attacks.size())) {
    return false;
  }
  Room& room = rooms_[i];
  if (room.boss != boss.object_id()) {
    return false;
  }
  const auto& attack = attacks[static_cast<size_t>(slot)];
  static_assert(std::tuple_size_v<decltype(room.native_until)> ==
                kCatcherProfiles.size());
  bool duplicate = false;
  for (size_t effect = 0; effect < kCatcherProfiles.size(); ++effect) {
    if (!MatchingNativeStrike(kCatcherProfiles[effect], attack)) {
      continue;
    }
    const auto animation =
        std::chrono::milliseconds(std::max(attack.after_delay, attack_after));
    room.native_until[effect] = now + animation + kCatcherReportTolerance;
    auto& site = room.site;
    if (site.key != 0 && site.effect == effect &&
        now <= site.impact + kCatcherReportLife) {
      duplicate = site.applied;
      if (!duplicate) {
        site = {};
      }
    }
  }
  return duplicate;
}

bool GiantBossHazards::Disease(user::User& user, const ObjectId caster,
                               const int32_t skill, const int32_t level,
                               const FieldClock::time_point now) {
  Field* field = user.field();
  if (field == nullptr || user.dead() ||
      !mob::IsEncounterDisease(skill, level)) {
    return false;
  }
  const auto* encounter = GiantBossEncounter::From(user);
  const auto* mob = field->mob_pool().Find(caster);
  const auto* data = mob::GetUsableDiseaseLevel(skill, level);
  if (encounter == nullptr ||
      encounter->ActiveBoss(field->field_id()) != caster || mob == nullptr ||
      mob->dead() || data == nullptr) {
    return false;
  }
  const bool bomb = skill == kBombSkill;
  if (bomb ? data->y != mob->template_id()
           : !std::ranges::contains(kDazzleTemplates, mob->template_id())) {
    return false;
  }
  auto& casts = bomb ? bombs_ : pulls_;
  auto* slot = std::ranges::find(casts, user.character_id(), &Cast::member);
  if (slot == casts.end()) {
    slot = std::ranges::find(casts, 0U, &Cast::member);
  }
  if (slot == casts.end()) {
    return false;
  }
  const int32_t seconds = bomb ? data->time : data->after_effect;
  *slot = {.caster = caster,
           .member = user.character_id(),
           .field_id = field->field_id(),
           .level = level,
           .deadline = now + std::chrono::seconds(seconds)};
  const int32_t direction = mob->x() < user.position().x ? 1 : 2;
  const int32_t value = bomb ? data->x : direction;
  SetGolluxStat(user, bomb ? Cts::kExplosion : Cts::kAttract, value,
                mob::MobSkillReason(skill, level), seconds, now,
                bomb ? FieldClock::duration(kBombStatGrace)
                     : FieldClock::duration::zero());
  return true;
}

void GiantBossHazards::DazzleHit(user::User& user, const int32_t template_id,
                                 const FieldClock::time_point now) {
  Field* field = user.field();
  auto* cast = std::ranges::find(pulls_, user.character_id(), &Cast::member);
  if (field == nullptr || user.dead() || cast == pulls_.end() ||
      cast->field_id != field->field_id() || now >= cast->deadline) {
    return;
  }
  const auto* encounter = GiantBossEncounter::From(user);
  const auto* caster = field->mob_pool().Find(cast->caster);
  const auto* stat = user.temporary_stats().Get(Cts::kAttract);
  if (encounter == nullptr ||
      encounter->ActiveBoss(field->field_id()) != cast->caster ||
      caster == nullptr || caster->dead() ||
      caster->template_id() != template_id || stat == nullptr ||
      stat->reason != mob::MobSkillReason(kDazzleSkill, cast->level)) {
    return;
  }
  const auto body = mob::GetMobBody(*caster);
  if (!body || !BodyOverlaps(user.position(), *body)) {
    return;
  }
  const auto* data = mob::GetUsableDiseaseLevel(kDazzleSkill, cast->level);
  const ObjectId id = cast->caster;
  *cast = {};
  user.ResetTemporaryStat(stat->reason);
  user.IncHp(-user.character_data().character_stat().hp);
  const auto* still = field->mob_pool().Find(id);
  if (still != nullptr && !still->dead() &&
      encounter->ActiveBoss(field->field_id()) == id) {
    const int64_t heal =
        still->max_hp() / util::kPercent32 * data->boss_heal +
        still->max_hp() % util::kPercent32 * data->boss_heal / util::kPercent32;
    field->SetMobHp(id,
                    still->hp() + std::min(heal, still->max_hp() - still->hp()),
                    0, false, now);
  }
}

void GiantBossHazards::ExpireBomb(user::User& carrier,
                                  const FieldClock::time_point now) {
  Field* field = carrier.field();
  auto* it = std::ranges::find(bombs_, carrier.character_id(), &Cast::member);
  if (field == nullptr || it == bombs_.end() ||
      it->field_id != field->field_id() || now < it->deadline) {
    return;
  }
  const auto cast = std::exchange(*it, {});
  const auto* encounter = GiantBossEncounter::From(carrier);
  const auto* boss = field->mob_pool().Find(cast.caster);
  const int32_t reason = mob::MobSkillReason(kBombSkill, cast.level);
  const auto* held = carrier.temporary_stats().Get(Cts::kExplosion);
  if (encounter == nullptr ||
      encounter->ActiveBoss(field->field_id()) != cast.caster ||
      boss == nullptr || boss->dead() || carrier.dead() || held == nullptr ||
      held->reason != reason) {
    return;
  }
  const auto* data = mob::GetUsableDiseaseLevel(kBombSkill, cast.level);
  const auto at = carrier.position();
  const mob::MobRect rect{.left = at.x + data->bomb_lt.x,
                          .top = at.y + data->bomb_lt.y,
                          .right = at.x + data->bomb_rb.x,
                          .bottom = at.y + data->bomb_rb.y};
  std::array<net::packets::user::ExplodeVictim, world::party::kMaxPartyMembers>
      victims{};
  size_t count = 0;
  ForLivingMembers(*field, [&](const user::User& user) {
    if (BodyOverlaps(user.position(), rect)) {
      victims[count++] = {
          .character_id = user.character_id(),
          .damage = BossPercentDamage(user, data->fix_dam_r_bt)};
    }
  });
  const auto targets = std::span(victims).first(count);
  field->user_pool().Broadcast(net::packets::user::UserExplode(
      carrier.character_id(), reason, at.x, at.y, targets));
  carrier.ResetTemporaryStat(reason);
  for (const auto& target : targets) {
    if (auto* user = field->user_pool().Find(target.character_id);
        user != nullptr && !user->dead()) {
      user->OnHit(target.damage);
    }
  }
}

void GiantBossHazards::UpdateBombs(Field& field,
                                   const FieldClock::time_point now) {
  for (const auto& cast : bombs_) {
    if (cast.member != 0 && cast.field_id == field.field_id() &&
        now >= cast.deadline) {
      if (auto* carrier = field.user_pool().Find(cast.member)) {
        ExpireBomb(*carrier, now);
      }
    }
  }
}

void GiantBossHazards::Leave(user::User& user) {
  for (auto* casts : {&bombs_, &pulls_}) {
    if (auto* found =
            std::ranges::find(*casts, user.character_id(), &Cast::member);
        found != casts->end()) {
      *found = {};
    }
  }
  for (auto& room : rooms_) {
    std::ranges::replace(room.site.exposed, user.character_id(), 0U);
  }
  for (const auto stat :
       {Cts::kExplosion, Cts::kAttract, Cts::kMobAddDamStack}) {
    if (const auto* held = user.temporary_stats().Get(stat);
        held != nullptr &&
        (held->reason == kGolluxStackReason ||
         mob::IsEncounterDisease(mob::MobSkillReasonSkill(held->reason),
                                 mob::MobSkillReasonLevel(held->reason)))) {
      user.ResetTemporaryStat(held->reason);
    }
  }
}

void GiantBossHazards::EndStage(Field& field, const bool keep_walkers,
                                const FieldClock::time_point now) {
  const size_t index = HazardRoomIndex(field.field_id());
  if (index == rooms_.size()) {
    return;
  }
  Room& room = rooms_[index];
  room.boss = 0;
  room.site = {};
  room.warning = {};
  room.wave = {};
  room.native_until = {};
  for (auto* user : field.user_pool().users()) {
    Leave(*user);
  }
  if (!keep_walkers) {
    for (auto& walker : room.walkers) {
      if (const ObjectId oid = std::exchange(walker.oid, 0U); oid != 0) {
        field.RemoveMob(oid, mob::MobLeaveType::kRemove, now);
      }
    }
  }
}

LONEMS_ENCOUNTER_DISEASE(mob::MobSkillId::kUserBomb, 5, 6, 7);
LONEMS_ENCOUNTER_DISEASE(mob::MobSkillId::kDazzle, kDazzleLevel);

}  // namespace lonems::game::field
