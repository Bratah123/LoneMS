#ifndef LONEMS_NET_PACKETS_SCRIPT_SCRIPT_MAN_PACKET_H_
#define LONEMS_NET_PACKETS_SCRIPT_SCRIPT_MAN_PACKET_H_

#include "net/packet.h"
#include "script/script_message.h"

namespace lonems::net::packets::script_man {

[[nodiscard]] OutPacket ScriptMessage(const script::ScriptSpeaker& speaker,
                                      const script::ScriptMessage& message);

}  // namespace lonems::net::packets::script_man

#endif  // LONEMS_NET_PACKETS_SCRIPT_SCRIPT_MAN_PACKET_H_
