#include "net/packets/mirror_dungeon/mirror_dungeon_packet.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::mirror_dungeon {

namespace {

// 0x14B40E0 decodes the third u32 and never reads it
constexpr uint32_t kUnknownMirrorDungeonRecord8 = 0;

}  // namespace

void MirrorDungeonDisplay::Encode(OutPacket& packet) const {
  packet.EncodeStr(key);
  packet.Encode4(locked ? 1 : 0);
  if (!locked) {
    packet.EncodeStr(text);
  }
}

OutPacket SetMirrorDungeonInfo(
    const std::span<const MirrorDungeonDisplay> displays) {
  OutPacket packet(opcode::Server::kSetMirrorDungeonInfo);
  packet.Encode4(static_cast<uint32_t>(displays.size()));
  for (const MirrorDungeonDisplay& display : displays) {
    display.Encode(packet);
  }
  return packet;
}

OutPacket MirrorDungeonEnterFail(const MirrorDungeonEnterFailCode code) {
  OutPacket packet(opcode::Server::kMirrorDungeonEnterFail);
  packet.Encode1(std::to_underlying(code));
  return packet;
}

OutPacket MirrorDungeonEnterFail(const MirrorDungeonEnterFailCode code,
                                 const std::string_view name) {
  OutPacket packet(opcode::Server::kMirrorDungeonEnterFail);
  packet.Encode1(std::to_underlying(code));
  packet.EncodeStr(name);
  return packet;
}

OutPacket MirrorDungeonEnterFailNoItem(const std::string_view name,
                                       const std::string_view item) {
  OutPacket packet(opcode::Server::kMirrorDungeonEnterFail);
  packet.Encode1(std::to_underlying(MirrorDungeonEnterFailCode::kNoItem));
  packet.EncodeStr(name);
  packet.EncodeStr(item);
  return packet;
}

OutPacket MirrorDungeonUnitCleared(
    const bool reset, const bool silent,
    const std::span<const uint32_t> unit_indexes) {
  OutPacket packet(opcode::Server::kMirrorDungeonUnitCleared);
  packet.Encode1(reset ? 1 : 0);
  packet.Encode1(silent ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(unit_indexes.size()));
  for (const uint32_t unit : unit_indexes) {
    packet.Encode4(unit);
  }
  return packet;
}

OutPacket MirrorDungeonDetail(const std::span<const int32_t> bosses) {
  OutPacket packet(opcode::Server::kMirrorDungeonDetail);
  packet.Encode4(static_cast<uint32_t>(bosses.size()));
  for (const int32_t boss : bosses) {
    packet.Encode4(static_cast<uint32_t>(boss));
  }
  return packet;
}

OutPacket MirrorDungeonRecord(const MirrorDungeonRecordData& record) {
  OutPacket packet(opcode::Server::kMirrorDungeonRecord);
  packet.Encode4(static_cast<uint32_t>(record.clear_seconds));
  packet.Encode4(static_cast<uint32_t>(record.best_seconds));
  packet.Encode4(kUnknownMirrorDungeonRecord8);
  packet.Encode8(static_cast<uint64_t>(record.exp));
  packet.Encode4(static_cast<uint32_t>(record.wp));
  packet.Encode4(static_cast<uint32_t>(record.level_max));
  return packet;
}

}  // namespace lonems::net::packets::mirror_dungeon
