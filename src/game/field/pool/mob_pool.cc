#include "game/field/pool/mob_pool.h"

#include <chrono>
#include <cstdint>

#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "net/packets/field/mob_pool_packet.h"
#include "user/user.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

// Map.wz mobTime 0 respawns quickly. The interval is inferred, not traced
constexpr std::chrono::milliseconds kQuickRegenDelay{5000};

std::chrono::milliseconds RegenDelay(const int32_t mob_time) {
  return mob_time > 0
             ? std::chrono::milliseconds(std::chrono::seconds(mob_time))
             : kQuickRegenDelay;
}

mob::MobSpawn SpawnOf(const wz::FieldLife& life) {
  return mob::MobSpawn{.x = static_cast<int16_t>(life.x),
                       .y = static_cast<int16_t>(life.cy),
                       .foothold = static_cast<int16_t>(life.fh),
                       .flip = life.flip};
}

const user::User* FirstOther(const UserPool& users, const user::User& leaving) {
  for (const user::User* user : users.users()) {
    if (user != &leaving) {
      return user;
    }
  }
  return nullptr;
}

void SetController(mob::Mob& mob, const user::User* controller) {
  mob.SetController(controller == nullptr ? 0 : controller->character_id());
  if (controller != nullptr) {
    controller->socket().SendPacket(net::packets::mob_pool::MobChangeController(
        mob, mob::MobControllerLevel::kControl));
  }
}

}  // namespace

void MobPool::BuildGens(const wz::FieldTemplate& field_template) {
  gens_.clear();
  for (const wz::FieldLife& life : field_template.lives()) {
    if (life.type != wz::LifeType::kMob || life.hide ||
        wz::MobInfo::Get().GetMobTemplate(life.id) == nullptr) {
      continue;
    }
    gens_.push_back(MobGen{.life = &life,
                           .regen_delay = RegenDelay(life.mob_time),
                           .respawns = life.mob_time >= 0,
                           .next_regen = {},
                           .alive = 0});
  }
  mobs_.Reserve(gens_.size());
}

void MobPool::SpawnInitial(const FieldClock::time_point now,
                           const UserPool& users) {
  for (uint32_t index = 0; index < gens_.size(); ++index) {
    MobGen& gen = gens_[index];
    if (gen.alive == 0 && gen.next_regen <= now) {
      Spawn(gen, index, mob::MobAppearType::kRegen, users);
    }
  }
}

void MobPool::Update(const FieldClock::time_point now, const UserPool& users) {
  if (users.empty()) {
    return;
  }
  for (uint32_t index = 0; index < gens_.size(); ++index) {
    MobGen& gen = gens_[index];
    if (gen.alive == 0 && gen.respawns && gen.next_regen <= now) {
      Spawn(gen, index, mob::MobAppearType::kRegen, users);
    }
  }
}

void MobPool::Spawn(MobGen& gen, const uint32_t gen_index,
                    const mob::MobAppearType appear, const UserPool& users) {
  const wz::MobTemplate* mob_template =
      wz::MobInfo::Get().GetMobTemplate(gen.life->id);
  const ObjectId id =
      mobs_.Insert(mob::Mob(*mob_template, SpawnOf(*gen.life), gen_index));
  mob::Mob& mob = *mobs_.Find(id);
  mob.set_object_id(id);
  gen.alive = id;
  users.Broadcast(net::packets::mob_pool::MobEnterField(mob, appear));
  if (!users.empty()) {
    SetController(mob, users.users().front());
  }
}

void MobPool::Remove(const ObjectId object_id,
                     const mob::MobLeaveType leave_type,
                     const FieldClock::time_point now, const UserPool& users) {
  const mob::Mob* mob = mobs_.Find(object_id);
  if (mob == nullptr) {
    return;
  }
  if (mob->gen_index() < gens_.size()) {
    MobGen& gen = gens_[mob->gen_index()];
    gen.alive = 0;
    gen.next_regen = now + gen.regen_delay;
  }
  users.Broadcast(net::packets::mob_pool::MobLeaveField(object_id, leave_type));
  mobs_.Erase(object_id);
}

void MobPool::SendEnterField(const user::User& user) const {
  for (const mob::Mob& mob : mobs_.objects()) {
    user.socket().SendPacket(net::packets::mob_pool::MobEnterField(
        mob, mob::MobAppearType::kNormal));
  }
}

void MobPool::OnUserEnter(const user::User& user) {
  for (mob::Mob& mob : mobs_.objects()) {
    if (mob.controller() == 0) {
      SetController(mob, &user);
    }
  }
}

void MobPool::OnUserLeave(const user::User& user, const UserPool& users) {
  const user::User* next = FirstOther(users, user);
  for (mob::Mob& mob : mobs_.objects()) {
    if (mob.controller() == user.character_id()) {
      SetController(mob, next);
    }
  }
}

}  // namespace lonems::game::field
