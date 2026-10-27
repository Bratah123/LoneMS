#include "game/field/pool/npc_pool.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "game/field/field_data.h"
#include "game/field/object_slots.h"
#include "game/field/pool/user_pool.h"
#include "game/npc/npc.h"
#include "net/packets/field/npc_pool_packet.h"
#include "user/user.h"
#include "wz/field_info.h"
#include "wz/npc_info.h"

namespace lonems::game::field {

namespace {

bool TemplateMoves(const int32_t template_id) {
  const wz::NpcTemplate* npc_template =
      wz::NpcInfo::Get().GetNpcTemplate(template_id);
  return npc_template != nullptr && npc_template->move();
}

user::User* FirstOther(const UserPool& users, const user::User& leaving) {
  for (user::User* user : users.users()) {
    if (user != &leaving) {
      return user;
    }
  }
  return nullptr;
}

}  // namespace

void NpcPool::Spawn(const wz::FieldTemplate& field_template,
                    const FieldData* data) {
  const std::vector<wz::FieldLife> lives = PlacedNpcs(field_template, data);
  npcs_.Reserve(lives.size());
  for (const wz::FieldLife& life : lives) {
    const ObjectId id = npcs_.Insert(npc::Npc(life, TemplateMoves(life.id)));
    npcs_.Find(id)->set_object_id(id);
  }
}

NpcReloadCount NpcPool::Reload(const wz::FieldTemplate& field_template,
                               const FieldData* data, const UserPool& users) {
  const std::vector<wz::FieldLife> lives = PlacedNpcs(field_template, data);
  std::vector<bool> kept(lives.size(), false);
  std::vector<ObjectId> removed;
  const std::span<const npc::Npc> npcs = npcs_.objects();
  for (size_t index = 0; index < npcs.size(); ++index) {
    if (npcs[index].owner() != 0) {
      continue;
    }
    bool found = false;
    for (size_t life = 0; life < lives.size() && !found; ++life) {
      if (!kept[life] &&
          npc::NpcSpawn::FromLife(lives[life]) == npcs[index].spawn()) {
        kept[life] = true;
        found = true;
      }
    }
    if (!found) {
      removed.push_back(npcs_.ids()[index]);
    }
  }
  for (const ObjectId id : removed) {
    npcs_.Erase(id);
    users.Broadcast(net::packets::npc_pool::NpcLeaveField(id));
  }
  const std::span<user::User* const> viewers = users.users();
  NpcReloadCount count{.added = 0, .removed = removed.size()};
  for (size_t life = 0; life < lives.size(); ++life) {
    if (kept[life]) {
      continue;
    }
    const ObjectId id =
        npcs_.Insert(npc::Npc(lives[life], TemplateMoves(lives[life].id)));
    npc::Npc& npc = *npcs_.Find(id);
    npc.set_object_id(id);
    users.Broadcast(net::packets::npc_pool::NpcEnterField(npc));
    if (!viewers.empty()) {
      npc.set_controller(viewers.front()->character_id());
      viewers.front()->socket().SendPacket(
          net::packets::npc_pool::NpcChangeController(npc, true));
    }
    ++count.added;
  }
  return count;
}

npc::Npc& NpcPool::SpawnForOwner(const int32_t template_id,
                                 const user::FieldPosition& position,
                                 const uint32_t owner) {
  wz::FieldLife life;
  life.type = wz::LifeType::kNpc;
  life.id = template_id;
  life.x = position.x;
  life.y = position.y;
  life.cy = position.y;
  life.fh = position.foothold;
  life.rx0 = position.x;
  life.rx1 = position.x;
  const ObjectId id = npcs_.Insert(npc::Npc(life, false));
  npc::Npc& npc = *npcs_.Find(id);
  npc.set_object_id(id);
  npc.set_owner(owner);
  npc.set_controller(owner);
  return npc;
}

const npc::Npc* NpcPool::FindOwned(const int32_t template_id,
                                   const uint32_t owner) const {
  for (const npc::Npc& npc : npcs_.objects()) {
    if (npc.owner() == owner && npc.template_id() == template_id) {
      return &npc;
    }
  }
  return nullptr;
}

void NpcPool::SendEnterField(const user::User& user) const {
  for (const npc::Npc& npc : npcs_.objects()) {
    if (npc.IsVisibleTo(user.character_id())) {
      user.socket().SendPacket(net::packets::npc_pool::NpcEnterField(npc));
    }
  }
}

void NpcPool::OnUserEnter(const user::User& user) {
  for (npc::Npc& npc : npcs_.objects()) {
    if (npc.controller() != 0 || npc.owner() != 0) {
      continue;
    }
    npc.set_controller(user.character_id());
    user.socket().SendPacket(
        net::packets::npc_pool::NpcChangeController(npc, true));
  }
}

void NpcPool::OnUserLeave(const user::User& user, const UserPool& users) {
  const std::span<const npc::Npc> npcs = npcs_.objects();
  for (size_t index = npcs.size(); index-- > 0;) {
    if (npcs[index].owner() == user.character_id()) {
      npcs_.Erase(npcs_.ids()[index]);
    }
  }
  user::User* next = FirstOther(users, user);
  for (npc::Npc& npc : npcs_.objects()) {
    if (npc.owner() != 0 || npc.controller() != user.character_id()) {
      continue;
    }
    npc.set_controller(next == nullptr ? 0 : next->character_id());
    if (next != nullptr) {
      next->socket().SendPacket(
          net::packets::npc_pool::NpcChangeController(npc, true));
    }
  }
}

}  // namespace lonems::game::field
