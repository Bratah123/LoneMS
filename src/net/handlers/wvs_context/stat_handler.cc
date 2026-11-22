#include <array>
#include <chrono>
#include <cstdint>
#include <span>
#include <utility>

#include "game/character/character_stat.h"
#include "game/field/field.h"
#include "game/field/pool/user_pool.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "server/channel/channel_server.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

// CWvsContext::SendAbilityUpRequest 0x16DA3F0 lists one pair per stat
constexpr size_t kMaxAbilityUps = 6;
// CWvsContext::SendStatChangeRequest 0x16D9AF0 always sends this mask
constexpr uint64_t kStatChangeRequestFlags =
    game::character::cs::kHp | game::character::cs::kMp;

}  // namespace

// CWvsContext::SendAbilityUpRequest 0x16DA1F0: update time, one stat flag
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserAbilityUpRequest) {
  static_cast<void>(packet.Decode4());
  const uint64_t flag = packet.Decode8();
  client.stat().OnAbilityUpRequest(packet.failed() ? 0 : flag);
}

// CWvsContext::SendAbilityUpRequest 0x16DA3F0: count x (flag, amount)
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserAbilityMassUpRequest) {
  static_cast<void>(packet.Decode4());
  const uint32_t count = packet.Decode4();
  std::array<std::pair<uint64_t, int32_t>, kMaxAbilityUps> ups{};
  if (count > ups.size()) {
    util::LogWarn("[{}] {} sent {} AP pairs", server.name(),
                  client.character_id(), count);
    client.stat().OnAbilityMassUpRequest({});
    return;
  }
  for (uint32_t i = 0; i < count; ++i) {
    ups[i].first = packet.Decode8();
    ups[i].second = static_cast<int32_t>(packet.Decode4());
  }
  client.stat().OnAbilityMassUpRequest(
      packet.failed()
          ? std::span<const std::pair<uint64_t, int32_t>>{}
          : std::span<const std::pair<uint64_t, int32_t>>(ups.data(), count));
}

// CWvsContext::SendStatChangeRequest 0x16D9AF0: u16 HP, u16 MP, u8 option
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserChangeStatRequest) {
  static_cast<void>(packet.Decode4());
  const uint64_t flags = packet.Decode8();
  const uint16_t hp = packet.Decode2();
  const uint16_t mp = packet.Decode2();
  const uint8_t option = packet.Decode1();
  if (packet.failed() || flags != kStatChangeRequestFlags) {
    return;
  }
  client.stat().OnStatChangeRequest(hp, mp, option,
                                    std::chrono::steady_clock::now());
}

// CWvsContext::CheckDotHeal 0x16D9BC0: u32 stat flag, u32 units
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserDotHeal) {
  const uint32_t flag = packet.Decode4();
  const uint32_t units = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] {} dot heal malformed", server.name(),
                  client.character_id());
    return;
  }
  client.buffs().OnDotHealRequest(flag, units,
                                  std::chrono::steady_clock::now());
}

// CWvsContext::SendGivePopularityRequest 0x16F6F00: u32 target, u8 raise
LONEMS_PACKET_HANDLER(ChannelServer,
                      opcode::Client::kUserGivePopularityRequest) {
  const uint32_t target_id = packet.Decode4();
  const bool raise = packet.Decode1() != 0;
  game::field::Field* field = client.field();
  if (packet.failed() || field == nullptr) {
    return;
  }
  client.stat().OnGivePopularityRequest(field->user_pool().Find(target_id),
                                        raise,
                                        std::chrono::steady_clock::now());
}

}  // namespace lonems::server
