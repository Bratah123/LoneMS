#include "net/packets/user/item_upgrade_packet.h"

#include <cstdint>
#include <utility>

#include "game/item/item_slot.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::user {

namespace {

// 0x145F680 reads a u32 and a u8 after the equip id and drops both
constexpr uint32_t kUnusedItemUpgradeValue = 0;
constexpr uint8_t kUnusedItemUpgradeFlag = 0;

// CUserLocal::OnMixerResult 0x1488A80 selects the window callback
enum class MixerResultKind : uint32_t { kSuccess = 100, kFailure = 101 };

}  // namespace

OutPacket UserShowItemUpgradeEffect(const uint32_t character_id,
                                    const ItemUpgradeEffect& effect) {
  OutPacket packet(opcode::Server::kUserShowItemUpgradeEffect);
  packet.Encode4(character_id);
  packet.Encode1(std::to_underlying(effect.result));
  packet.Encode1(effect.enchant_dlg ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(effect.scroll_id));
  packet.Encode4(static_cast<uint32_t>(effect.equip_id));
  packet.Encode4(kUnusedItemUpgradeValue);
  packet.Encode1(kUnusedItemUpgradeFlag);
  packet.Encode1(effect.offer_pams_song ? 1 : 0);
  return packet;
}

OutPacket PamsSongDialog() {
  return OutPacket(opcode::Server::kPamsSongDialog);
}

OutPacket UserShowPamsSongEffect(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kUserShowPamsSongEffect);
  packet.Encode4(character_id);
  return packet;
}

OutPacket UserMixerResult(const uint32_t character_id,
                          const game::item::MixerResult result,
                          const int32_t item_id) {
  const auto kind = result == game::item::MixerResult::kReady ||
                            result == game::item::MixerResult::kComplete
                        ? MixerResultKind::kSuccess
                        : MixerResultKind::kFailure;
  OutPacket packet(opcode::Server::kUserMixerResult);
  packet.Encode4(character_id);
  packet.Encode4(std::to_underlying(kind));
  packet.Encode4(std::to_underlying(result));
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

OutPacket UserShowItemReleaseEffect(const uint32_t character_id,
                                    const int16_t equip_position,
                                    const bool additional) {
  OutPacket packet(opcode::Server::kUserShowItemReleaseEffect);
  packet.Encode4(character_id);
  packet.Encode2(static_cast<uint16_t>(equip_position));
  packet.Encode1(additional ? 1 : 0);
  return packet;
}

OutPacket UserShowItemUnreleaseEffect(const uint32_t character_id,
                                      const bool success,
                                      const int32_t item_id) {
  OutPacket packet(opcode::Server::kUserShowItemUnreleaseEffect);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(item_id));
  return packet;
}

OutPacket UserShowItemLuckyItemEffect(const uint32_t character_id,
                                      const bool success,
                                      const int32_t set_item_id) {
  OutPacket packet(opcode::Server::kUserShowItemLuckyItemEffect);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(set_item_id));
  return packet;
}

OutPacket UserShowItemMemorialCubeEffect(const uint32_t character_id,
                                         const bool success,
                                         const int32_t cube_id) {
  OutPacket packet(opcode::Server::kUserShowItemMemorialCubeEffect);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(cube_id));
  return packet;
}

OutPacket UserShowItemAdditionalUnReleaseEffect(const uint32_t character_id,
                                                const bool success,
                                                const int32_t cube_id) {
  OutPacket packet(opcode::Server::kUserShowItemAdditionalUnReleaseEffect);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(cube_id));
  return packet;
}

OutPacket UserShowItemAdditionalSlotExtendEffect(const uint32_t character_id,
                                                 const bool success,
                                                 const int32_t item_id,
                                                 const bool destroyed) {
  OutPacket packet(opcode::Server::kUserShowItemAdditionalSlotExtendEffect);
  packet.Encode4(character_id);
  packet.Encode1(success ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(item_id));
  packet.Encode1(destroyed ? 1 : 0);
  return packet;
}

OutPacket UserRedCubeResult(const uint32_t character_id, const bool grade_up,
                            const int32_t cube_id, const int16_t equip_position,
                            const game::item::ItemSlotEquip& item) {
  OutPacket packet(opcode::Server::kUserRedCubeResult);
  packet.Encode4(character_id);
  packet.Encode1(grade_up ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(cube_id));
  packet.Encode4(static_cast<uint32_t>(int32_t{equip_position}));
  game::item::Encode(packet, game::item::ItemSlot(item));
  return packet;
}

}  // namespace lonems::net::packets::user
