#include "net/packets/android/android_packet.h"

#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/android/android.h"
#include "game/android/android_info.h"
#include "game/companion/companion.h"
#include "game/constants/companion/android_constants.h"
#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::android {

namespace {

void EncodeUnlock(OutPacket& packet, const std::optional<bool> unlock) {
  if (unlock) {
    packet.Encode1(*unlock ? 1 : 0);
  }
}

}  // namespace

OutPacket AndroidEnterField(const uint32_t character_id,
                            const uint8_t template_id,
                            const game::companion::Companion& place,
                            const game::android::AndroidInfo& look,
                            const game::android::CostumeIds& costume) {
  OutPacket packet(opcode::Server::kAndroidEnterField);
  packet.Encode4(character_id);
  packet.Encode1(template_id);
  packet.Encode2(static_cast<uint16_t>(place.x));
  packet.Encode2(static_cast<uint16_t>(place.y));
  packet.Encode1(place.move_action);
  packet.Encode2(place.foothold);
  look.Encode(packet);
  for (const int32_t item_id : costume) {
    packet.Encode4(static_cast<uint32_t>(item_id));
  }
  return packet;
}

OutPacket AndroidMove(const uint32_t character_id,
                      const std::span<const uint8_t> raw_path) {
  OutPacket packet(opcode::Server::kAndroidMove);
  packet.Encode4(character_id);
  packet.EncodeBuffer(raw_path);
  return packet;
}

OutPacket AndroidActionSet(const uint32_t character_id,
                           const game::constants::AndroidActionSet action,
                           const uint8_t random) {
  OutPacket packet(opcode::Server::kAndroidActionSet);
  packet.Encode4(character_id);
  packet.Encode1(std::to_underlying(action));
  packet.Encode1(random);
  return packet;
}

OutPacket AndroidModifiedItems(const uint32_t character_id,
                               const game::android::CostumeIds& costume,
                               const std::optional<bool> unlock) {
  OutPacket packet(opcode::Server::kAndroidModified);
  packet.Encode4(character_id);
  packet.Encode1(game::constants::kAndroidModifiedAllItems);
  for (const int32_t item_id : costume) {
    packet.Encode4(static_cast<uint32_t>(item_id));
  }
  EncodeUnlock(packet, unlock);
  return packet;
}

OutPacket AndroidModifiedLook(const uint32_t character_id,
                              const game::android::AndroidInfo& look,
                              const std::optional<bool> unlock) {
  OutPacket packet(opcode::Server::kAndroidModified);
  packet.Encode4(character_id);
  packet.Encode1(game::constants::kAndroidModifiedLook);
  look.Encode(packet);
  EncodeUnlock(packet, unlock);
  return packet;
}

OutPacket AndroidLeaveField(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kAndroidLeaveField);
  packet.Encode4(character_id);
  return packet;
}

OutPacket AndroidEmotion(const uint32_t character_id, const int32_t emotion,
                         const int32_t duration) {
  OutPacket packet(opcode::Server::kAndroidEmotion);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(emotion));
  packet.Encode4(static_cast<uint32_t>(duration));
  return packet;
}

}  // namespace lonems::net::packets::android
