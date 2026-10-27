#ifndef LONEMS_GAME_GUILD_GUILD_MARK_H_
#define LONEMS_GAME_GUILD_GUILD_MARK_H_

#include <cstdint>
#include <string>

#include "net/packet.h"

namespace lonems::game::guild {

// CUser m_sGuildName and the mark (KMST CUser+0x8430). Built from the guild.
struct GuildMark {
  std::string guild_name;
  uint16_t mark_bg = 0;
  uint8_t mark_bg_color = 0;
  uint16_t mark = 0;
  uint8_t mark_color = 0;

  // CUserRemote::Init 0x1571810 read order.
  void Encode(net::OutPacket& packet) const {
    packet.EncodeStr(guild_name);
    packet.Encode2(mark_bg);
    packet.Encode1(mark_bg_color);
    packet.Encode2(mark);
    packet.Encode1(mark_color);
  }
};

}  // namespace lonems::game::guild

#endif  // LONEMS_GAME_GUILD_GUILD_MARK_H_
