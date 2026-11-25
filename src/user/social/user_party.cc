#include "user/social/user_party.h"

#include "game/combat/add_attack.h"
#include "game/field/field.h"
#include "game/field/pool/open_gate_pool.h"
#include "game/skill/beast_tamer/beast_tamer.h"
#include "net/client_socket.h"
#include "net/packets/field/user_pool_packet.h"
#include "user/anti_macro/user_anti_macro.h"
#include "user/combat/user_skills.h"
#include "user/user.h"

namespace lonems::user {

void UserParty::SendPartyHP() const {
  if (user_.field() == nullptr || party_members_.party_id == 0) {
    return;
  }
  const net::OutPacket packet = net::packets::user_pool::UserReceiveHP(user_);
  size_t recipients = 0;
  for (const uint32_t member_id : party_members_.character_ids) {
    if (member_id == 0 || member_id == user_.character_id()) {
      continue;
    }
    const User* member = user_.field()->user_pool().Find(member_id);
    if (member == nullptr ||
        !member->party().party_members().FindSlot(user_.character_id())) {
      continue;
    }
    member->socket().SendBroadcastPacket(packet);
    ++recipients;
  }
  if (recipients != 0) {
    user_.socket().LogBroadcast(packet, recipients);
  }
}

void UserParty::set_party_members(const world::party::PartyMembers& members) {
  const bool was_in_party = party_members_.party_id != 0;
  const bool party_changed = party_members_.party_id != members.party_id;
  party_members_ = members;
  if (party_changed && user_.field() != nullptr) {
    user_.field()->open_gate_pool().OnOwnerPartyChanged(
        user_.character_id(), members.party_id, user_.field()->user_pool());
  }
  const bool in_party = members.party_id != 0;
  if (!user_.skills().town_portal() || was_in_party == in_party) {
    return;
  }
  user_.skills().PublishTownPortal();
}

UserParty::UserParty(User& user) : user_(user) {}

}  // namespace lonems::user
