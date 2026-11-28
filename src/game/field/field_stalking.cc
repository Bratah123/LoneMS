#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <format>
#include <span>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/mob/mob_constants.h"
#include "game/field/field.h"
#include "game/field/field_pools.h"
#include "game/mob/mob.h"
#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/mob_info.h"
#include "wz/string_info.h"

namespace lonems::game::field {

namespace {

[[nodiscard]] bool ShowsStalkingMarker(const mob::Mob& mob) {
  return mob.mob_template().chase_effect() != 0;
}

}  // namespace

void Field::NoteStalkingMobSpawned(const mob::Mob& mob) {
  if (mob.mob_template().stalking() == 0 ||
      stalking_chases_.Contains(mob.object_id(), &StalkingChase::mob_id)) {
    return;
  }
  const StalkingChase chase{
      .mob_id = mob.object_id(), .target = 0, .pin_until = {}};
  if (stalking_chases_.TryPush(chase) == nullptr) {
    util::LogWarn("[Field {}] stalking mob {} ({}) untracked: {} chases",
                  field_id(), mob.object_id(), mob.template_id(),
                  constants::kMaxStalkingChases);
  }
}

const user::User* Field::PickStalkingTarget() {
  const std::span<user::User* const> users = user_pool_.users();
  const auto living = static_cast<size_t>(std::ranges::count_if(
      users, [](const user::User* user) { return !user->dead(); }));
  const bool only_dead = living == 0;
  const size_t candidates = only_dead ? users.size() : living;
  if (candidates == 0) {
    return nullptr;
  }
  size_t pick = candidates == 1 || rng() == nullptr
                    ? 0
                    : static_cast<size_t>(rng()->NextInt(
                          0, static_cast<int32_t>(candidates) - 1));
  for (const user::User* user : users) {
    if (!only_dead && user->dead()) {
      continue;
    }
    if (pick == 0) {
      return user;
    }
    --pick;
  }
  return nullptr;
}

void Field::PinStalkingTarget(StalkingChase& chase, const user::User& target,
                              const FieldClock::time_point now) {
  const FieldClock::time_point pin_until = now + constants::kStalkingPinMs;
  if (pools_->mob_pool.ForceController(chase.mob_id, target, user_pool_,
                                       pin_until, now)) {
    chase.pin_until = pin_until;
  }
}

void Field::ChaseStalkingTarget(StalkingChase& chase,
                                const FieldClock::time_point now) {
  const user::User* target = PickStalkingTarget();
  chase.target = 0;
  if (target == nullptr) {
    return;
  }
  chase.target = target->character_id();
  PinStalkingTarget(chase, *target, now);
  const mob::Mob* mob = pools_->mob_pool.Find(chase.mob_id);
  if (mob == nullptr || !ShowsStalkingMarker(*mob)) {
    return;
  }
  user_pool_.Broadcast(
      net::packets::field::MobChaseEffectSet(chase.target, true, chase.mob_id));
  SendSmartMobNotice(
      std::format(constants::kStalkingPursuitNoticeFormat,
                  wz::StringInfo::Get().GetMobName(mob->template_id()),
                  target->character_data().character_stat().character_name));
  util::LogDebug("[Field {}] stalking mob {} ({}) chases {}", field_id(),
                 chase.mob_id, mob->template_id(), chase.target);
}

void Field::UpdateStalkingChases(const FieldClock::time_point now) {
  static_cast<void>(stalking_chases_.EraseIf([&](const StalkingChase& chase) {
    return pools_->mob_pool.Find(chase.mob_id) == nullptr;
  }));
  for (StalkingChase& chase : stalking_chases_) {
    const mob::Mob* mob = pools_->mob_pool.Find(chase.mob_id);
    if (mob == nullptr || mob->dead()) {
      continue;
    }
    const user::User* target =
        chase.target == 0 ? nullptr : user_pool_.Find(chase.target);
    if (target == nullptr) {
      if (chase.target != 0 || !user_pool_.empty()) {
        ChaseStalkingTarget(chase, now);
      }
      continue;
    }
    if (mob->controller() != chase.target ||
        chase.pin_until - now < constants::kStalkingPinRenewBefore) {
      PinStalkingTarget(chase, *target, now);
    }
  }
}

void Field::SendStalkingMarkersTo(const user::User& user) const {
  for (const StalkingChase& chase : stalking_chases_) {
    const mob::Mob* mob = pools_->mob_pool.Find(chase.mob_id);
    if (chase.target == 0 || chase.target == user.character_id() ||
        mob == nullptr || mob->dead() || !ShowsStalkingMarker(*mob) ||
        user_pool_.Find(chase.target) == nullptr) {
      continue;
    }
    user.socket().SendPacket(net::packets::field::MobChaseEffectSet(
        chase.target, true, chase.mob_id));
  }
}

void Field::EndStalkingChase(const ObjectId mob_id) {
  StalkingChase* chase =
      std::ranges::find(stalking_chases_, mob_id, &StalkingChase::mob_id);
  if (chase == stalking_chases_.end()) {
    return;
  }
  const mob::Mob* mob = pools_->mob_pool.Find(mob_id);
  if (chase->target != 0 && mob != nullptr && ShowsStalkingMarker(*mob) &&
      user_pool_.Find(chase->target) != nullptr) {
    user_pool_.Broadcast(
        net::packets::field::MobChaseEffectSet(chase->target, false, mob_id));
  }
  stalking_chases_.EraseUnordered(chase);
}

}  // namespace lonems::game::field
