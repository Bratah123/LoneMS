#ifndef LONEMS_GAME_CHARACTER_AVATAR_DATA_H_
#define LONEMS_GAME_CHARACTER_AVATAR_DATA_H_

#include <optional>

#include "game/character/avatar_look.h"
#include "game/character/character_stat.h"
#include "net/packet.h"

namespace lonems::game::character {

struct AvatarData {
  CharacterStat character_stat;
  CharacterCard character_card;
  AvatarLook avatar_look;
  std::optional<AvatarLook> zero_sub_avatar_look;

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_AVATAR_DATA_H_
