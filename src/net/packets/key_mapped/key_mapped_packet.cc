#include "net/packets/key_mapped/key_mapped_packet.h"

#include <cstdint>

#include "net/opcodes.h"
#include "net/packet.h"
#include "user/key_mapped/func_key_mapped_man.h"
#include "user/key_mapped/macro_sys_man.h"
#include "user/key_mapped/quickslot_key_mapped_man.h"

namespace lonems::net::packets::key_mapped {

namespace {

OutPacket ItemIdPacket(const opcode::Server opcode, const int32_t item_id) {
  OutPacket packet(opcode);
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

}  // namespace

// CFuncKeyMappedMan::OnInit 0x8BB230
OutPacket FuncKeyMappedInit(const lonems::user::FuncKeyMappedMan& man,
                            const bool beast_tamer) {
  OutPacket packet(opcode::Server::kFuncKeyMappedInit);
  packet.Encode1(
      static_cast<uint8_t>(lonems::user::FuncKeyMappedInitType::kMapped));
  man.EncodeFuncKeyMapped(packet, beast_tamer);
  return packet;
}

// CFuncKeyMappedMan::OnPetConsumeItemInit 0x8BAA20. Zero keeps CConfig's id
OutPacket PetConsumeItemInit(const int32_t item_id) {
  return ItemIdPacket(opcode::Server::kPetConsumeItemInit, item_id);
}

// CFuncKeyMappedMan::OnPetConsumeMPItemInit 0x8BAA50
OutPacket PetConsumeMpItemInit(const int32_t item_id) {
  return ItemIdPacket(opcode::Server::kPetConsumeMPItemInit, item_id);
}

// CFuncKeyMappedMan::OnPetConsumeAllCureItemInit 0x8BAA80
OutPacket PetConsumeAllCureItemInit(const int32_t item_id) {
  return ItemIdPacket(opcode::Server::kPetConsumeAllCureItemInit, item_id);
}

// CQuickslotKeyMappedMan::OnInit 0xC13FB0
OutPacket QuickslotMappedInit(const lonems::user::QuickslotKeyMappedMan& man) {
  OutPacket packet(opcode::Server::kQuickslotMappedInit);
  packet.Encode1(
      static_cast<uint8_t>(lonems::user::QuickslotKeyMappedInitType::kMapped));
  man.Encode(packet);
  return packet;
}

// CWvsContext::OnMacroSysDataInit 0x16CD0A0
OutPacket MacroSysDataInit(const lonems::user::MacroSysData& data) {
  OutPacket packet(opcode::Server::kMacroSysDataInit);
  data.Encode(packet);
  return packet;
}

}  // namespace lonems::net::packets::key_mapped
