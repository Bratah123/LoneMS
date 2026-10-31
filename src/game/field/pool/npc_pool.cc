#include "game/field/pool/npc_pool.h"

#include <algorithm>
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
  size_t count = 0;
  for (const wz::FieldLife& life : field_template.lives()) {
    if (life.type == wz::LifeType::kNpc && !life.hide &&
        (data == nullptr || !data->IsNpcHidden(life.id))) {
      ++count;
    }
  }
  if (data != nullptr) {
    count += data->npcs.size();
  }
  npcs_.Reserve(count);
  for (const wz::FieldLife& life : field_template.lives()) {
    if (life.type == wz::LifeType::kNpc && !life.hide &&
        (data == nullptr || !data->IsNpcHidden(life.id))) {
      const ObjectId id = npcs_.Insert(npc::Npc(life, TemplateMoves(life.id)));
      npcs_.Find(id)->set_object_id(id);
    }
  }
  if (data != nullptr) {
    for (const FieldNpcPlacement& placement : data->npcs) {
      const wz::FieldLife life = placement.MakeLife();
      const ObjectId id = npcs_.Insert(npc::Npc(life, TemplateMoves(life.id)));
      npcs_.Find(id)->set_object_id(id);
    }
  }
}

NpcReloadCount NpcPool::Reload(const wz::FieldTemplate& field_template,
                               const FieldData* data, const UserPool& users) {
  const std::vector<wz::FieldLife> lives = PlacedNpcs(field_template, data);
  std::vector<bool> kept(lives.size(), false);
  std::vector<ObjectId> removed;
  const std::span<const npc::Npc> npcs = npcs_.objects();
  for (size_t index = 0; index < npcs.size(); ++index) {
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

bool NpcPool::HasNpc(const int32_t template_id) const {
  return std::ranges::contains(npcs_.objects(), template_id,
                               &npc::Npc::template_id);
}

void NpcPool::SendEnterField(const user::User& user) const {
  for (const npc::Npc& npc : npcs_.objects()) {
    user.socket().SendPacket(net::packets::npc_pool::NpcEnterField(npc));
  }
}

void NpcPool::OnUserEnter(const user::User& user) {
  for (npc::Npc& npc : npcs_.objects()) {
    if (npc.controller() != 0) {
      continue;
    }
    npc.set_controller(user.character_id());
    user.socket().SendPacket(
        net::packets::npc_pool::NpcChangeController(npc, true));
  }
}

void NpcPool::OnUserLeave(const user::User& user, const UserPool& users) {
  user::User* next = FirstOther(users, user);
  for (npc::Npc& npc : npcs_.objects()) {
    if (npc.controller() != user.character_id()) {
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
