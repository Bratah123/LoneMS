#include "game/field/pool/npc_pool.h"

#include <cstdint>

#include "game/field/pool/user_pool.h"
#include "game/npc/npc.h"
#include "net/packets/npc_pool_packet.h"
#include "user/user.h"
#include "wz/field_info.h"
#include "wz/npc_info.h"

namespace lonems::game::field {

namespace {

bool TemplateMoves(const int32_t template_id) {
  const wz::NpcTemplate* npc_template =
      wz::NpcInfo::Get().GetNpcTemplate(template_id);
  return npc_template != nullptr && npc_template->info()["move"].GetInt(0) != 0;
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

void NpcPool::SpawnFromTemplate(const wz::FieldTemplate& field_template) {
  npcs_.Reserve(field_template.lives().size());
  for (const wz::FieldLife& life : field_template.lives()) {
    if (life.type != wz::LifeType::kNpc || life.hide) {
      continue;
    }
    const ObjectId id = npcs_.Insert(npc::Npc(life, TemplateMoves(life.id)));
    npcs_.Find(id)->set_object_id(id);
  }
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
