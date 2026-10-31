#include "user/key_mapped/macro_sys_man.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "net/packet.h"

namespace lonems::user {

// SINGLEMACRO::Encode 0x6CC2B0
void SingleMacro::Encode(net::OutPacket& packet) const {
  packet.EncodeStr(name.view());
  packet.Encode1(mute ? 1 : 0);
  for (const int32_t skill_id : skill) {
    packet.Encode4(static_cast<uint32_t>(skill_id));
  }
}

// SINGLEMACRO::Decode 0x6CC390
void SingleMacro::Decode(net::InPacket& packet) {
  name.assign(packet.DecodeStr());
  mute = packet.Decode1() != 0;
  for (int32_t& skill_id : skill) {
    skill_id = static_cast<int32_t>(packet.Decode4());
  }
}

// MACROSYSDATA::Encode 0x6CC400
void MacroSysData::Encode(net::OutPacket& packet) const {
  packet.Encode1(count);
  for (const SingleMacro& macro : macros()) {
    macro.Encode(packet);
  }
}

// MACROSYSDATA::Decode 0x6CC450
void MacroSysData::Decode(net::InPacket& packet) {
  count = static_cast<uint8_t>(
      std::min<size_t>(packet.Decode1(), kMaxSingleMacroCount));
  if (count == 0) {
    macro_skill.Clear();
    return;
  }
  for (size_t index = 0; index < count; ++index) {
    macro_skill[index].Decode(packet);
  }
}

}  // namespace lonems::user
