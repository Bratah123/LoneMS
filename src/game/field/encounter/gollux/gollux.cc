#include "game/field/encounter/gollux/gollux.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <limits>
#include <span>
#include <utility>

#include "game/constants/boss/boss_constants.h"
#include "game/constants/boss/giant_boss_constants.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob_geometry.h"
#include "game/mob/mob_skill.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {
namespace {

using namespace std::chrono_literals;
constexpr auto kGiantBossUpdate = 250ms;
constexpr auto kJewelLimit = 90s;
// Long enough for the CLEAR screen effect to play before the reward room
constexpr auto kClearScene = 2500ms;
constexpr auto kLootLimit = 120s;
constexpr int32_t kGiantBossJaw = 9390600;
constexpr int32_t kGiantBossEyes = 9390601;
constexpr int32_t kGiantBossJewel = 9390602;

struct PartProfile {
  int32_t field_id;
  int32_t mob;
  int32_t x;
  int32_t y;
  uint8_t bit;
};
constexpr std::array kPartProfiles{
    PartProfile{.field_id = constants::kGiantBossRightShoulder,
                .mob = 9390610,
                .x = -85,
                .y = 0,
                .bit = constants::kGiantBossRightShoulderBit},
    PartProfile{.field_id = constants::kGiantBossLeftShoulder,
                .mob = 9390611,
                .x = 85,
                .y = 0,
                .bit = constants::kGiantBossLeftShoulderBit},
    PartProfile{.field_id = constants::kGiantBossAbdomen,
                .mob = 9390612,
                .x = -4,
                .y = -20,
                .bit = constants::kGiantBossAbdomenBit}};

struct HeadProfile {
  int32_t mob;
  std::array<int64_t, 4> hp_multipliers;
  std::span<const uint8_t> slot_parts;
};

constexpr auto kRightHand = constants::kGiantBossRightShoulderBit;
constexpr auto kLeftHand = constants::kGiantBossLeftShoulderBit;
constexpr std::array<uint8_t, 7> kJawParts{
    0,         constants::kGiantBossAbdomenBit,
    0,         kRightHand,
    kLeftHand, kRightHand,
    kLeftHand};
constexpr std::array<uint8_t, 10> kEyesParts{
    0,         0,          0,         0,          kRightHand,
    kLeftHand, kRightHand, kLeftHand, kRightHand, kLeftHand};
constexpr std::array<uint8_t, 1> kJewelParts{};
constexpr std::array kHeadProfiles{
    HeadProfile{.mob = kGiantBossJaw,
                .hp_multipliers = {1, 60, 300, 500},
                .slot_parts = kJawParts},
    HeadProfile{.mob = kGiantBossEyes,
                .hp_multipliers = {1, 10, 150, 3000},
                .slot_parts = kEyesParts},
    HeadProfile{.mob = kGiantBossJewel,
                .hp_multipliers = {1, 10, 60, 6000},
                .slot_parts = kJewelParts}};

[[nodiscard]] size_t PartIndex(const int32_t field_id) {
  const auto* found =
      std::ranges::find(kPartProfiles, field_id, &PartProfile::field_id);
  return static_cast<size_t>(found - kPartProfiles.begin());
}

[[nodiscard]] const HeadProfile* HeadForMob(const int32_t template_id) {
  const auto* found =
      std::ranges::find(kHeadProfiles, template_id, &HeadProfile::mob);
  return found == kHeadProfiles.end() ? nullptr : &*found;
}

[[nodiscard]] uint8_t RankForParts(const uint8_t defeated) {
  return static_cast<uint8_t>(kHeadProfiles.front().hp_multipliers.size() -
                              std::popcount(defeated));
}

[[nodiscard]] bool HasBossFloor(const int32_t field_id, const int32_t x,
                                const int32_t y) {
  const auto* field = wz::FieldInfo::Get().GetField(field_id);
  return field != nullptr && GetFootholdUnderneath(*field, x, y).has_value();
}

[[nodiscard]] uint32_t BlockedAttacks(const HeadProfile& head,
                                      const uint8_t frozen) {
  static_assert(kEyesParts.size() <= mob::kMaxBlockedMobAttacks);
  uint32_t blocked = 0;
  for (size_t slot = 0; slot < head.slot_parts.size(); ++slot) {
    if ((head.slot_parts[slot] & frozen) != 0) {
      blocked |= uint32_t{1} << slot;
    }
  }
  return blocked;
}

constexpr mob::MobSpawnTraits kAnchoredLimb{.move_control =
                                                mob::MobMoveControl::kAnchored};

}  // namespace

GiantBossEncounter* GiantBossEncounter::Find(const Field& field) {
  const auto* instance = field.instance();
  if (instance == nullptr ||
      instance->entry_field_id() != constants::kGiantBossRoad) {
    return nullptr;
  }
  return dynamic_cast<GiantBossEncounter*>(instance->running_encounter());
}

GiantBossEncounter* GiantBossEncounter::From(const user::User& user) {
  const auto* field = user.field();
  return field != nullptr && field->instance() != nullptr &&
                 field->instance()->IsMember(user.character_id())
             ? Find(*field)
             : nullptr;
}

bool GiantBossEncounter::fighting() const { return stage_ <= Stage::kJewel; }

ObjectId GiantBossEncounter::ActiveBoss(const int32_t field_id) const {
  if (!fighting()) {
    return 0;
  }
  if (field_id == constants::kGiantBossHead) {
    return head_oid_;
  }
  const size_t index = PartIndex(field_id);
  return index < limbs_.size() ? limbs_[index].oid : 0;
}

void GiantBossEncounter::OnFieldCreated(Field& field) {
  field.mob_pool().set_single_spawn(&IsGiantBossWaveTarget);
  rooms_.ApplyFootholds(field);
}

bool GiantBossEncounter::AllowPortalTeleport(EncounterContext&, uint32_t,
                                             const int32_t field_id,
                                             const wz::Portal& portal) {
  return (fighting() || (stage_ == Stage::kClearing &&
                         field_id == constants::kGiantBossHead)) &&
         rooms_.AllowsTeleport(field_id, portal);
}

std::optional<EncounterPortalRoute> GiantBossEncounter::RoutePortal(
    EncounterContext& context, const uint32_t character_id, int32_t,
    const wz::Portal& portal) {
  const auto* user = context.instance().FindUser(character_id);
  return fighting() && user != nullptr && From(*user) == this
             ? rooms_.Route(*user, portal)
             : std::nullopt;
}

bool GiantBossEncounter::AllowReactorClick(
    EncounterContext& context, const uint32_t character_id,
    const int32_t field_id, const EncounterReactorView& reactor) {
  if (!IsGiantBossHeart(field_id, reactor.template_id)) {
    return true;
  }
  const auto* user = context.instance().FindUser(character_id);
  return stage_ == Stage::kLoot && user != nullptr && From(*user) == this &&
         reward_.CanClick(context.instance(), *user, reactor.object_id,
                          context.now());
}

void GiantBossEncounter::BeginViewer(user::User& user) {
  rooms_.BeginViewer(user);
}

void GiantBossEncounter::SyncViewer(user::User& user,
                                    const FieldClock::time_point now) {
  if (!rooms_.SyncViewer(user, now)) {
    return;
  }
  SendClock(user, now);
  if (user.field()->field_id() == constants::kGiantBossHead && head_oid_ != 0) {
    if (const auto* mob = user.field()->mob_pool().Find(head_oid_);
        mob != nullptr && mob->blocked_attacks() != 0) {
      user.socket().SendPacket(net::packets::mob_pool::MobAttackBlock(
          mob->object_id(), mob->blocked_attacks()));
    }
  }
}

void GiantBossEncounter::TimerExpired(const user::User& user,
                                      const FieldClock::time_point now) {
  if (From(user) == this && stage_ == Stage::kJewel && now >= deadline_) {
    user.field()->instance()->Finish(FieldInstanceEndReason::kTimeLimit);
  }
}

void GiantBossEncounter::OnCatchDebuffCollision(EncounterContext& context,
                                                const uint32_t character_id,
                                                int32_t, const uint32_t key) {
  if (auto* user = context.instance().FindUser(character_id);
      user != nullptr && fighting()) {
    hazards_.Catch(*user, key);
  }
}

void GiantBossEncounter::OnUserDazzleHit(EncounterContext& context,
                                         const uint32_t character_id, int32_t,
                                         const int32_t template_id) {
  if (auto* user = context.instance().FindUser(character_id);
      user != nullptr && fighting()) {
    hazards_.DazzleHit(*user, template_id, context.now());
  }
}

bool GiantBossEncounter::ApplyUserDisease(EncounterContext& context,
                                          const EncounterDisease& disease) {
  auto* user = context.instance().FindUser(disease.character_id);
  return user != nullptr &&
         hazards_.Disease(*user, disease.caster, disease.skill, disease.level,
                          context.now());
}

void GiantBossEncounter::OnReactorRectInMob(
    EncounterContext& context, const EncounterReactorContact& contact) {
  if (auto* field = context.instance().FindField(contact.field_id)) {
    hazards_.CoreContact(*field, contact.reactor_id, contact.mob_id,
                         context.now());
  }
}

void GiantBossEncounter::OnMobAttack(EncounterContext& context,
                                     const mob::Mob& mob,
                                     const int32_t field_id,
                                     const int32_t slot) {
  const auto* geometry = mob.geometry();
  auto* field = context.instance().FindField(field_id);
  if (geometry == nullptr || field == nullptr || slot < 0 ||
      std::cmp_greater_equal(slot, geometry->attacks.size())) {
    return;
  }
  const int32_t attack_after =
      geometry->attacks[static_cast<size_t>(slot)].attack_after;
  // A catcher that already struck for this animation paid its damage
  if (hazards_.NativeAttack(field_id, mob, slot, attack_after, context.now())) {
    field->VoidMobAttack(mob.object_id(), slot);
  }
}

void GiantBossEncounter::OnUserLeaving(EncounterContext&, user::User& user,
                                       int32_t) {
  hazards_.Leave(user);
}

void GiantBossEncounter::OnMemberLeaving(user::User& user) {
  if (stage_ == Stage::kJewel && head_oid_ != 0) {
    user.socket().SendPacket(net::packets::field::DestroyGiantBossClock());
  }
  user.socket().SendPacket(net::packets::field::DestroyClock());
  InstanceLives::CloseDisplay(user);
  hazards_.Leave(user);
}

bool LoadGiantBoss(const wz::GameData& data) {
  const auto has_geometry = [](const auto& profile) {
    return mob::LoadMobGeometry(profile.mob);
  };
  if (!LoadGiantBossRooms() ||
      !std::ranges::all_of(kPartProfiles, has_geometry) ||
      !std::ranges::all_of(kHeadProfiles, has_geometry) ||
      !ValidateGiantBossHazards() || !ValidateGiantBossReward(data)) {
    return false;
  }
  const auto& mobs = wz::MobInfo::Get();
  for (const auto& part : kPartProfiles) {
    const auto* mob = mobs.GetMobTemplate(part.mob);
    if (mob == nullptr || mob->max_hp() <= 0 || mob->attacks().empty() ||
        !HasBossFloor(part.field_id, part.x, part.y)) {
      util::LogError(
          "[Gollux] part {} lacks its mob, attacks or spawn foothold in {}",
          part.mob, part.field_id);
      return false;
    }
  }
  return std::ranges::all_of(kHeadProfiles, [&mobs](const HeadProfile& head) {
    const auto* mob = mobs.GetMobTemplate(head.mob);
    if (mob == nullptr || mob->max_hp() <= 0 ||
        mob->attacks().size() != head.slot_parts.size() ||
        mob->max_hp() >
            std::numeric_limits<int64_t>::max() / head.hp_multipliers.back() ||
        !HasBossFloor(constants::kGiantBossHead, 0, 0)) {
      util::LogError(
          "[Gollux] head {} has invalid slots, health or spawn foothold",
          head.mob);
      return false;
    }
    return true;
  });
}

void GiantBossEncounter::OnStart(EncounterContext& context) {
  if (!context.instance().deadline() ||
      !std::ranges::equal(context.field_ids(), constants::kGiantBossRooms)) {
    FailStart(context, "invalid Gollux event fields or combat deadline");
    context.instance().Finish(FieldInstanceEndReason::kScriptError);
    return;
  }
  deadline_ = *context.instance().deadline();
  for (const auto id : context.instance().members()) {
    if (auto* user = context.instance().FindUser(id)) {
      OnUserEnter(context, id, user->field()->field_id());
    }
  }
  WakeAt(context.now() + kGiantBossUpdate);
}

void GiantBossEncounter::TrySpawn(EncounterContext& context,
                                  const int32_t field_id) {
  const size_t index = PartIndex(field_id);
  if (index < limbs_.size()) {
    const auto& part = kPartProfiles[index];
    auto& limb = limbs_[index];
    if ((defeated_ & part.bit) == 0 && limb.oid == 0 && !limb.queued) {
      const int64_t hp = wz::MobInfo::Get().GetMobTemplate(part.mob)->max_hp();
      limb.queued =
          context.SpawnMob(field_id, part.mob, part.x, part.y,
                           mob::MobAppearType::kNormal, hp, kAnchoredLimb);
    }
    return;
  }
  if (field_id != constants::kGiantBossHead || !fighting() || head_oid_ != 0 ||
      head_queued_) {
    return;
  }
  if (stage_ == Stage::kExplore) {
    stage_ = Stage::kJaw;
  }
  const auto& head = kHeadProfiles[std::to_underlying(stage_) -
                                   std::to_underlying(Stage::kJaw)];
  const uint8_t rank = RankForParts(defeated_);
  const int64_t hp = wz::MobInfo::Get().GetMobTemplate(head.mob)->max_hp() *
                     head.hp_multipliers[rank - 1];
  frozen_ = defeated_;
  head_queued_ = context.SpawnMob(
      field_id, head.mob, 0, 0, mob::MobAppearType::kNormal, hp,
      {.blocked_attacks = BlockedAttacks(head, frozen_),
       .move_control = mob::MobMoveControl::kAnchored});
}

void GiantBossEncounter::OnUserEnter(EncounterContext& context,
                                     const uint32_t character_id,
                                     const int32_t field_id) {
  if (auto* user = context.instance().FindUser(character_id)) {
    rooms_.Enter(*user);
    if (fighting()) {
      TrySpawn(context, field_id);
    } else {
      InstanceLives::CloseDisplay(*user);
    }
  }
}

void GiantBossEncounter::OnUserLeave(EncounterContext&,
                                     const uint32_t character_id, int32_t) {
  rooms_.Leave(character_id);
}

void GiantBossEncounter::OnUserDie(EncounterContext& context,
                                   const uint32_t character_id, int32_t) {
  if (auto* user = context.instance().FindUser(character_id)) {
    hazards_.Leave(*user);
  }
}

void GiantBossEncounter::OnMobSpawn(EncounterContext& context,
                                    const mob::Mob& mob,
                                    const int32_t field_id) {
  const size_t index = PartIndex(field_id);
  if (index < limbs_.size() && limbs_[index].queued &&
      mob.template_id() == kPartProfiles[index].mob) {
    limbs_[index].oid = mob.object_id();
    limbs_[index].queued = false;
  }
  if (field_id != constants::kGiantBossHead || !head_queued_ || !fighting() ||
      stage_ == Stage::kExplore ||
      mob.template_id() != kHeadProfiles[std::to_underlying(stage_) -
                                         std::to_underlying(Stage::kJaw)]
                               .mob) {
    return;
  }
  head_queued_ = false;
  head_oid_ = mob.object_id();
  const uint8_t rank = RankForParts(frozen_);
  util::LogInfo(
      "[Gollux] instance {} field {} phase {} oid {} mask {} rank {} HP {}",
      context.instance_id(), field_id, mob.template_id(), head_oid_, frozen_,
      rank, mob.max_hp());
  if (stage_ == Stage::kJewel) {
    rank_ = rank;
    deadline_ = std::min(deadline_, context.now() + kJewelLimit);
    jewel_duration_ =
        std::max(deadline_ - context.now(), FieldClock::duration::zero());
    context.instance().SetTimeLimit(
        std::chrono::ceil<std::chrono::seconds>(jewel_duration_),
        context.now());
    SendClockToMembers(context.instance(), context.now());
    WakeAt(deadline_);
  }
}

int64_t GiantBossEncounter::AdjustMobDamage(EncounterContext& context,
                                            const mob::Mob& mob,
                                            const int32_t field_id, uint32_t,
                                            const int64_t amount,
                                            mob::MobDamageSource) {
  if (field_id == constants::kGiantBossHead &&
      HeadForMob(mob.template_id()) != nullptr) {
    return fighting() && head_oid_ == mob.object_id() &&
                   context.now() < deadline_
               ? amount
               : 0;
  }
  const size_t index = PartIndex(field_id);
  if (index < limbs_.size() && mob.template_id() == kPartProfiles[index].mob) {
    return fighting() && limbs_[index].oid == mob.object_id() &&
                   context.now() < deadline_
               ? amount
               : 0;
  }
  return amount;
}

void GiantBossEncounter::OnMobDie(EncounterContext& context,
                                  const mob::Mob& mob, const int32_t field_id,
                                  const mob::MobDeathEvent&) {
  if (!fighting() || context.now() >= deadline_) {
    return;
  }
  const size_t index = PartIndex(field_id);
  if (index < limbs_.size() && limbs_[index].oid == mob.object_id() &&
      kPartProfiles[index].mob == mob.template_id()) {
    limbs_[index].oid = 0;
    limbs_[index].end_pending = true;
    defeated_ |= kPartProfiles[index].bit;
    if (field_id != constants::kGiantBossAbdomen) {
      rooms_.SetPlatformStage(context.instance(), field_id, 1);
    }
    rooms_.Clear(context.instance(), field_id);
    util::LogInfo("[Gollux] instance {} field {} part {} defeated, mask {}",
                  context.instance_id(), field_id, mob.template_id(),
                  defeated_);
    WakeAt(context.now());
    return;
  }
  if (field_id != constants::kGiantBossHead || head_oid_ != mob.object_id()) {
    return;
  }
  head_oid_ = 0;
  if (auto* field = context.instance().FindField(field_id)) {
    hazards_.EndStage(*field, true, context.now());
  }
  if (stage_ == Stage::kJewel) {
    rooms_.Clear(context.instance(), field_id);
    BeginCleanup(context);
    return;
  }
  stage_ = stage_ == Stage::kJaw ? Stage::kEyes : Stage::kJewel;
  rooms_.SetPlatformStage(context.instance(), field_id,
                          stage_ == Stage::kEyes ? 1 : 2);
  TrySpawn(context, field_id);
}

void GiantBossEncounter::OnMobSkillUsed(EncounterContext&,
                                        const mob::Mob& caster,
                                        const int32_t field_id,
                                        const int32_t skill,
                                        const int32_t level) {
  const size_t index = PartIndex(field_id);
  if (index < limbs_.size() && caster.object_id() == limbs_[index].oid &&
      skill == mob::MobSkillIdValue(mob::MobSkillId::kSummon2) &&
      std::cmp_equal(level, constants::kGiantBossExchangeSummonLevel) &&
      !caster.exchange_summons().empty()) {
    limbs_[index].exchange = Exchange::kSummoned;
  }
}

void GiantBossEncounter::UpdateLimb(EncounterContext& context,
                                    const size_t index) {
  const auto& part = kPartProfiles[index];
  auto* field = context.instance().FindField(part.field_id);
  if (field == nullptr) {
    return;
  }
  auto& limb = limbs_[index];
  if ((defeated_ & part.bit) != 0) {
    if (limb.end_pending) {
      limb.end_pending = false;
      hazards_.EndStage(*field, false, context.now());
    }
    return;
  }
  if (limb.oid == 0 && !field->empty()) {
    limb.queued = false;
    TrySpawn(context, part.field_id);
  }
  if (limb.exchange == Exchange::kSummoned) {
    const auto* caster = field->mob_pool().Find(limb.oid);
    if (caster != nullptr && caster->exchange_summons().empty()) {
      limb.exchange = Exchange::kCleared;
      rooms_.SetPlatformStage(context.instance(), part.field_id, 1);
    }
  }
  hazards_.Update(*field, limb.oid, defeated_, context.now());
}

void GiantBossEncounter::BeginCleanup(EncounterContext& context) {
  stage_ = Stage::kClearing;
  deadline_ = context.now() + kClearScene;
  context.instance().SetTimeLimit(
      std::chrono::ceil<std::chrono::seconds>(kClearScene + kLootLimit),
      context.now());
  for (const auto& field : context.instance().fields()) {
    if (field->field_id() != constants::kGiantBossHead) {
      context.RemoveMobs(field->field_id(), 0, mob::MobLeaveType::kRemove);
    }
  }
  for (const auto id : context.instance().members()) {
    if (auto* user = context.instance().FindUser(id)) {
      user->socket().SendPacket(net::packets::field::DestroyGiantBossClock());
      InstanceLives::CloseDisplay(*user);
      hazards_.Leave(*user);
    }
  }
  WakeAt(context.now());
}

void GiantBossEncounter::BeginLoot(EncounterContext& context) {
  stage_ = Stage::kLoot;
  deadline_ = context.now() + kLootLimit;
  context.instance().SetTimeLimit(kLootLimit, context.now());
  reward_.Begin(context.instance(), rank_, context.now());
  SendClockToMembers(context.instance(), context.now());
  util::LogInfo("[Gollux] instance {} field {} cleared, mask {} rank {}",
                context.instance_id(), constants::kGiantBossRewardField,
                frozen_, rank_);
}

void GiantBossEncounter::OnUpdate(EncounterContext& context) {
  if (stage_ == Stage::kClosing) {
    return;
  }
  if (stage_ == Stage::kLoot) {
    reward_.Tick(context.instance(), context.now());
    WakeAt(context.now() + 1s);
    return;
  }
  if (stage_ == Stage::kClearing) {
    // Not from the kill itself, which still holds the dying jewel's pointer
    if (auto* field = context.instance().FindField(constants::kGiantBossHead)) {
      hazards_.EndStage(*field, false, context.now());
    }
    if (context.now() >= deadline_) {
      BeginLoot(context);
    }
  } else if (context.now() >= deadline_) {
    context.instance().Finish(FieldInstanceEndReason::kTimeLimit);
    return;
  } else {
    rooms_.Update(context.instance());
    for (size_t i = 0; i < limbs_.size(); ++i) {
      UpdateLimb(context, i);
    }
    if (auto* head = context.instance().FindField(constants::kGiantBossHead)) {
      if (!head->empty() && head_oid_ == 0) {
        head_queued_ = false;
        TrySpawn(context, constants::kGiantBossHead);
      }
      hazards_.Update(*head, head_oid_, frozen_, context.now());
    }
  }
  WakeAt(std::min(deadline_, context.now() + kGiantBossUpdate));
}

void GiantBossEncounter::SendClock(const user::User& user,
                                   const FieldClock::time_point now) const {
  const auto left = std::max(deadline_ - now, FieldClock::duration::zero());
  if (stage_ == Stage::kJewel && head_oid_ != 0) {
    using Millis = std::chrono::milliseconds;
    user.socket().SendPacket(net::packets::field::GiantBossClock(
        static_cast<int32_t>(
            std::chrono::ceil<Millis>(jewel_duration_).count()),
        static_cast<int32_t>(std::chrono::ceil<Millis>(left).count())));
  } else if (fighting() || stage_ == Stage::kLoot) {
    user.socket().SendPacket(net::packets::field::Clock(static_cast<int32_t>(
        std::chrono::ceil<std::chrono::seconds>(left).count())));
  }
}

void GiantBossEncounter::SendClockToMembers(
    const FieldInstance& instance, const FieldClock::time_point now) const {
  for (const auto id : instance.members()) {
    if (auto* user = instance.FindUser(id)) {
      if (stage_ == Stage::kJewel) {
        user->socket().SendPacket(net::packets::field::DestroyClock());
      }
      SendClock(*user, now);
    }
  }
}

void GiantBossEncounter::OnReactorChanged(EncounterContext& context,
                                          const EncounterReactorEvent& event) {
  if (stage_ == Stage::kLoot && context.rng() != nullptr) {
    reward_.OnReactorChanged(context.instance(), event, *context.rng(),
                             context.now());
  }
}

void GiantBossEncounter::OnMobRemoved(EncounterContext&, const mob::Mob& mob,
                                      const int32_t field_id) {
  rooms_.MobRemoved(field_id, mob.template_id());
}

void GiantBossEncounter::OnEnd(EncounterContext& context,
                               FieldInstanceEndReason) {
  const bool cleared = stage_ == Stage::kLoot || stage_ == Stage::kClearing;
  for (const auto id : context.instance().members()) {
    if (auto* user = context.instance().FindUser(id)) {
      OnMemberLeaving(*user);
    }
  }
  stage_ = Stage::kClosing;
  if (cleared) {
    context.End(EncounterResult::kCleared);
  }
}

LONEMS_ENCOUNTER(GiantBossEncounter, constants::kGiantBossRoad);
LONEMS_ENCOUNTER_DATA(LoadGiantBoss);

}  // namespace lonems::game::field
