#include "net/packets/wvs_context/tower_rank_packet.h"

#include <cstddef>

#include "net/opcodes.h"

namespace lonems::net::packets::wvs_context {

namespace {

// GW_TowerScoreEntry::Decode 0x6B5800 -> DecodeBuffer 13 at entry+20
constexpr size_t kTowerScoreNameSize = 13;

void EncodeTowerScoreList(OutPacket& packet,
                          const std::span<const TowerScoreEntry> entries) {
  packet.Encode4(static_cast<uint32_t>(entries.size()));
  for (const TowerScoreEntry& entry : entries) {
    entry.Encode(packet);
  }
}

}  // namespace

// CWvsContext::OnTowerResultUIOpen 0x16639B0
OutPacket TowerResultUIOpen(const TowerResult& result) {
  OutPacket packet(opcode::Server::kTowerResultUIOpen);
  packet.Encode4(result.floor);
  packet.Encode4(result.time_sec);
  packet.Encode4(result.seed_point);
  packet.Encode4(result.exp);
  packet.Encode4(static_cast<uint32_t>(result.box_item_id));
  packet.Encode4(result.best ? 1U : 0U);
  return packet;
}

// GW_TowerScoreEntry::Decode 0x6B5800
void TowerScoreEntry::Encode(OutPacket& packet) const {
  packet.Encode4(character_id);
  packet.Encode4(account_id);
  packet.EncodeFixedStr(character_name.substr(0, kTowerScoreNameSize - 1),
                        kTowerScoreNameSize);
  packet.Encode4(floor);
  packet.Encode8(score_time);
  packet.Encode8(static_cast<uint64_t>(record_time));
}

// CWvsContext::OnTopTowerRankResult 0x167BAE0
OutPacket TopTowerRankResult(const std::span<const TowerScoreEntry> entries) {
  OutPacket packet(opcode::Server::kTopTowerRankResult);
  EncodeTowerScoreList(packet, entries);
  return packet;
}

// CWvsContext::OnFriendTowerRankResult 0x167BC60
OutPacket FriendTowerRankResult(
    const std::span<const TowerScoreEntry> entries) {
  OutPacket packet(opcode::Server::kFriendTowerRankResult);
  EncodeTowerScoreList(packet, entries);
  return packet;
}

}  // namespace lonems::net::packets::wvs_context
