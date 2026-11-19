#ifndef LONEMS_GAME_FIELD_DOJANG_DOJANG_SKILL_H_
#define LONEMS_GAME_FIELD_DOJANG_DOJANG_SKILL_H_

#include <cstdint>

#include "net/packet.h"

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

[[nodiscard]] bool IsDojangBambooRain(int32_t skill_id);
void SendDojangEnergy(const user::User& user, int32_t energy);
[[nodiscard]] net::OutPacket DojangBambooUsed(bool used);
void ResetDojangSkills(user::User& user);

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_DOJANG_DOJANG_SKILL_H_
