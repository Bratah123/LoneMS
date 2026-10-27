#ifndef LONEMS_NET_PACKETS_KEY_MAPPED_KEY_MAPPED_PACKET_H_
#define LONEMS_NET_PACKETS_KEY_MAPPED_KEY_MAPPED_PACKET_H_

#include <cstdint>

#include "net/packet.h"
#include "user/key_mapped/func_key_mapped_man.h"
#include "user/key_mapped/macro_sys_man.h"
#include "user/key_mapped/quickslot_key_mapped_man.h"

namespace lonems::net::packets::key_mapped {

[[nodiscard]] OutPacket FuncKeyMappedInit(const user::FuncKeyMappedMan& man,
                                          bool beast_tamer);

[[nodiscard]] OutPacket PetConsumeItemInit(int32_t item_id);

[[nodiscard]] OutPacket PetConsumeMpItemInit(int32_t item_id);

[[nodiscard]] OutPacket PetConsumeAllCureItemInit(int32_t item_id);

[[nodiscard]] OutPacket QuickslotMappedInit(
    const user::QuickslotKeyMappedMan& man);

[[nodiscard]] OutPacket MacroSysDataInit(const user::MacroSysData& data);

}  // namespace lonems::net::packets::key_mapped

#endif  // LONEMS_NET_PACKETS_KEY_MAPPED_KEY_MAPPED_PACKET_H_
