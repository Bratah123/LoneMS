#include "net/packets/familiar/familiar_packet.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/character_records.h"
#include "game/familiar/familiar.h"
#include "net/opcodes.h"
#include "net/packet.h"
#include "util/time.h"

namespace lonems::net::packets::familiar {

namespace {

// 0x14A5260 first byte: a nonzero byte sets the slot, 0 clears it
constexpr uint8_t kFamiliarOn = 1;
constexpr uint8_t kFamiliarOff = 0;
// 0x14A5260 second byte: nonzero skips the FamiliarSummon effect
constexpr uint8_t kPlayEffect = 0;
constexpr uint8_t kNoEffect = 1;
// 0x14CE6D0 u8 admin: nonzero names the familiar adminmob, skipping the dialog
constexpr uint8_t kFamiliarNamedByUser = 0;
// 0x14CE6D0 first FILETIME, matched against the +3055 list nothing fills
constexpr int64_t kUnknownFamiliarRegisterResultTime = 94354848000000000;

OutPacket FamiliarInit(const opcode::Server type, const uint32_t character_id,
                       const uint8_t no_effect,
                       const game::familiar::Familiar& familiar,
                       const game::character::FamiliarRecord& record) {
  OutPacket packet(type);
  packet.Encode4(character_id);
  packet.Encode1(kFamiliarOn);
  packet.Encode1(no_effect);
  packet.Encode1(game::familiar::kFamiliarSlot);
  EncodeFamiliarInit(packet, familiar, record);
  return packet;
}

}  // namespace

void EncodeFamiliarInit(OutPacket& packet,
                        const game::familiar::Familiar& familiar,
                        const game::character::FamiliarRecord& record) {
  packet.Encode4(familiar.familiar_id);
  packet.Encode4(record.fatigue);
  packet.Encode4(game::familiar::GetFamiliarTotalVitality(record));
  packet.EncodeStr(record.name.view());
  packet.Encode2(static_cast<uint16_t>(familiar.x));
  packet.Encode2(static_cast<uint16_t>(familiar.y));
  packet.Encode1(familiar.move_action);
  packet.Encode2(familiar.foothold);
}

OutPacket FamiliarEnterField(const uint32_t character_id,
                             const game::familiar::Familiar& familiar,
                             const game::character::FamiliarRecord& record) {
  return FamiliarInit(opcode::Server::kFamiliarEnterField, character_id,
                      kPlayEffect, familiar, record);
}

OutPacket FamiliarLeaveField(const uint32_t character_id) {
  OutPacket packet(opcode::Server::kFamiliarEnterField);
  packet.Encode4(character_id);
  packet.Encode1(kFamiliarOff);
  packet.Encode1(kPlayEffect);
  packet.Encode1(game::familiar::kFamiliarSlot);
  return packet;
}

OutPacket FamiliarTransferField(const uint32_t character_id,
                                const game::familiar::Familiar& familiar,
                                const game::character::FamiliarRecord& record) {
  return FamiliarInit(opcode::Server::kFamiliarTransferField, character_id,
                      kNoEffect, familiar, record);
}

OutPacket FamiliarMove(const uint32_t character_id,
                       const std::span<const uint8_t> raw_path) {
  OutPacket packet(opcode::Server::kFamiliarMove);
  packet.Encode4(character_id);
  packet.Encode1(game::familiar::kFamiliarSlot);
  packet.EncodeBuffer(raw_path);
  return packet;
}

OutPacket FamiliarHit(
    const uint32_t character_id,
    const game::familiar::FamiliarSingleTargetAttackRequest& request) {
  OutPacket packet(opcode::Server::kFamiliarHit);
  packet.Encode4(character_id);
  packet.Encode1(game::familiar::kFamiliarSlot);
  packet.Encode1(request.left);
  packet.Encode4(request.mob_id);
  packet.Encode4(request.hit_action);
  packet.Encode4(request.delay);
  packet.Encode4(request.damage);
  return packet;
}

OutPacket FamiliarAttack(const uint32_t character_id,
                         const game::familiar::FamiliarAttackRequest& request) {
  OutPacket packet(opcode::Server::kFamiliarAttack);
  packet.Encode4(character_id);
  packet.Encode1(game::familiar::kFamiliarSlot);
  packet.Encode1(request.left);
  packet.Encode1(static_cast<uint8_t>(request.target_count));
  for (const game::familiar::FamiliarAttackTarget& target :
       request.target_list()) {
    packet.Encode4(target.mob_id);
    packet.Encode1(static_cast<uint8_t>(target.hit_action));
    packet.Encode1(static_cast<uint8_t>(request.line_count));
    for (const uint32_t damage :
         std::span(target.damage).first(request.line_count)) {
      packet.Encode4(damage);
    }
  }
  return packet;
}

OutPacket FamiliarRename(const uint32_t character_id,
                         const uint32_t familiar_id,
                         const std::string_view name) {
  OutPacket packet(opcode::Server::kFamiliarRename);
  packet.Encode4(character_id);
  packet.Encode1(game::familiar::kFamiliarSlot);
  packet.Encode4(familiar_id);
  packet.EncodeStr(name);
  return packet;
}

OutPacket FamiliarFatigueUpdate(const uint32_t character_id,
                                const game::character::FamiliarRecord& record) {
  OutPacket packet(opcode::Server::kFamiliarFatigueUpdate);
  packet.Encode4(character_id);
  packet.Encode4(record.familiar_id);
  packet.Encode4(record.fatigue);
  packet.Encode8(static_cast<uint64_t>(util::ToFileTime(record.last_inc_date)));
  return packet;
}

OutPacket FamiliarRegisterResult(const game::character::FamiliarRecord& record,
                                 const bool updated) {
  OutPacket packet(opcode::Server::kFamiliarRegisterResult);
  packet.Encode8(static_cast<uint64_t>(kUnknownFamiliarRegisterResultTime));
  record.Encode(packet);
  packet.Encode1(updated ? 1 : 0);
  packet.Encode1(kFamiliarNamedByUser);
  return packet;
}

OutPacket FamiliarInvalidName() {
  return OutPacket(opcode::Server::kFamiliarInvalidName);
}

OutPacket FamiliarBoosterPackResult(const BoosterPackResult result) {
  OutPacket packet(opcode::Server::kFamiliarBoosterPackResult);
  packet.Encode1(std::to_underlying(result));
  return packet;
}

OutPacket FamiliarBoosterPackCards(
    const game::familiar::BoosterPackCards& cards) {
  auto packet = FamiliarBoosterPackResult(BoosterPackResult::kCards);
  for (const int32_t card : cards) {
    packet.Encode4(static_cast<uint32_t>(card));
  }
  return packet;
}

OutPacket FamiliarBoosterPackRefused(const BoosterPackRefusal reason) {
  auto packet = FamiliarBoosterPackResult(BoosterPackResult::kRefused);
  packet.Encode1(std::to_underlying(reason));
  return packet;
}

}  // namespace lonems::net::packets::familiar
