#include "game/field/pool/npc_pool.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "game/constants/script/script_constants.h"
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

// Map.wz gives most NPC lives rx0 = x - 50 and rx1 = x + 50
constexpr int32_t kScriptNpcRange = 50;

// What a script changed on the NPC since LP 816, for a user who enters later
void SendScriptState(const npc::Npc& npc, const user::User& user) {
  if (npc.view()) {
    user.socket().SendPacket(
        net::packets::npc_pool::NpcViewOrHide(npc.object_id(), *npc.view()));
  }
  if (npc.forced_flip() != 0) {
    user.socket().SendPacket(net::packets::npc_pool::ForceFlipByScript(
        npc.object_id(), npc.forced_flip()));
  }
}

// OnNpcLeaveField 0xB6C790 keeps a local NPC until SetRemoteNpc 0xB6C480
void ReleaseController(const npc::Npc& npc, const UserPool& users) {
  if (npc.controller() == 0) {
    return;
  }
  users.FlushBroadcasts();
  if (const user::User* controller = users.Find(npc.controller());
      controller != nullptr) {
    controller->socket().SendPacket(
        net::packets::npc_pool::NpcChangeController(npc, false));
  }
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
    if (npcs[index].script_spawned()) {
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
    ReleaseController(*npcs_.Find(id), users);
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

const npc::Npc* NpcPool::FindByTemplate(const int32_t template_id) const {
  const std::span<const npc::Npc> npcs = npcs_.objects();
  const auto found =
      std::ranges::find(npcs, template_id, &npc::Npc::template_id);
  return found != npcs.end() ? &*found : nullptr;
}

npc::Npc* NpcPool::FindByTemplate(const int32_t template_id) {
  const std::span<npc::Npc> npcs = npcs_.objects();
  const auto found =
      std::ranges::find(npcs, template_id, &npc::Npc::template_id);
  return found != npcs.end() ? &*found : nullptr;
}

std::optional<ObjectId> NpcPool::SetEnabledByTemplate(const int32_t template_id,
                                                      const bool enabled) {
  const std::span<npc::Npc> npcs = npcs_.objects();
  const auto found =
      std::ranges::find(npcs, template_id, &npc::Npc::template_id);
  if (found == npcs.end()) {
    return std::nullopt;
  }
  found->set_enabled(enabled);
  return found->object_id();
}

std::expected<ObjectId, NpcAddError> NpcPool::Add(
    const wz::FieldTemplate& field_template, const ScriptNpcSpawn& spawn,
    const UserPool& users) {
  if (wz::NpcInfo::Get().GetNpcTemplate(spawn.template_id) == nullptr) {
    return std::unexpected(NpcAddError::kNoTemplate);
  }
  if (script_npc_count_ >= constants::kMaxScriptNpcsPerField) {
    return std::unexpected(NpcAddError::kFieldFull);
  }
  wz::FieldLife life;
  life.type = wz::LifeType::kNpc;
  life.id = spawn.template_id;
  life.x = spawn.x;
  life.y = spawn.y;
  life.cy = spawn.y;
  life.rx0 = std::max<int32_t>(spawn.x - kScriptNpcRange,
                               std::numeric_limits<int16_t>::min());
  life.rx1 = std::min<int32_t>(spawn.x + kScriptNpcRange,
                               std::numeric_limits<int16_t>::max());
  life.flip = spawn.flip;
  if (const std::optional<FootholdPoint> ground =
          spawn.at_exact_point_without_floor
              ? std::nullopt
              : GetFootholdUnderneath(field_template, spawn.x, spawn.y)) {
    life.fh = ground->foothold;
    life.cy = ground->y;
  }
  const ObjectId id = npcs_.Insert(npc::Npc(life, TemplateMoves(life.id)));
  npc::Npc& npc = *npcs_.Find(id);
  npc.set_object_id(id);
  npc.set_script_spawned(spawn.owner_id);
  if (spawn.hide) {
    npc.set_view({.view = false, .name_tag = false});
  }
  ++script_npc_count_;
  users.Broadcast(net::packets::npc_pool::NpcEnterField(npc));
  for (const user::User* user : users.users()) {
    SendScriptState(npc, *user);
  }
  if (const std::span<user::User* const> viewers = users.users();
      !viewers.empty()) {
    npc.set_controller(viewers.front()->character_id());
    viewers.front()->socket().SendPacket(
        net::packets::npc_pool::NpcChangeController(npc, true));
  }
  return id;
}

bool NpcPool::Remove(const ObjectId object_id, const UserPool& users) {
  const npc::Npc* npc = npcs_.Find(object_id);
  if (npc == nullptr || !npc->script_spawned()) {
    return false;
  }
  ReleaseController(*npc, users);
  npcs_.Erase(object_id);
  --script_npc_count_;
  users.Broadcast(net::packets::npc_pool::NpcLeaveField(object_id));
  return true;
}

void NpcPool::SendEnterField(const user::User& user) const {
  for (const npc::Npc& npc : npcs_.objects()) {
    user.socket().SendPacket(net::packets::npc_pool::NpcEnterField(npc));
    SendScriptState(npc, user);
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
  std::vector<ObjectId> owned;
  for (const npc::Npc& npc : npcs_.objects()) {
    if (npc.script_spawned() && npc.script_owner() == user.character_id()) {
      owned.push_back(npc.object_id());
    }
  }
  for (const ObjectId id : owned) {
    Remove(id, users);
  }
  users.FlushBroadcasts();
  user::User* next = users.FirstOther(user);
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
