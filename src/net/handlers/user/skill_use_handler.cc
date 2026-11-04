#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "game/combat/combat.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/job/job.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/summoned/summoned.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "user/user.h"
#include "util/log.h"

namespace lonems::server {

namespace {

using game::skill::SkillId;

// The longest CP 229 tail: a few skill fields and 255 mob ids
constexpr size_t kMaxSkillUseTailBytes = 1100;
// SendSkillUseRequest ends every packet with a u16 delay and a u8 0
constexpr size_t kSkillUseTrailerBytes = 3;

// SendSkillUseRequest 0x153FCF0 also writes the point for these
constexpr auto kAntiRepeatPointSkills = std::to_array<SkillId>({
    SkillId::kFlameWizard4BurningConduit,
    SkillId::kHidden3SpiritTrap,
    SkillId::kWildHunter3HuntingAssistantUnit,
    SkillId::kWildHunter4DrillSalvo,
    SkillId::kUnknownCommonSkill1408,
    SkillId::kZeroJrTimeDistortion,
});
static_assert(std::ranges::is_sorted(kAntiRepeatPointSkills));

// SendSkillUseRequest writes GetNoBulletConsumeItemID for these
constexpr auto kNoBulletConsumeSkills = std::to_array<SkillId>({
    SkillId::kHermitShadowStars,
    SkillId::kGunslingerInfinityBlast,
    SkillId::kNightWalker3ShadowStars,
    SkillId::kNightWalker3SpiritProjection,
});
static_assert(std::ranges::is_sorted(kNoBulletConsumeSkills));

bool HasAntiRepeatPoint(const int32_t skill_id) {
  return game::skill::IsAntiRepeatBuffSkill(skill_id) ||
         std::ranges::binary_search(kAntiRepeatPointSkills,
                                    static_cast<SkillId>(skill_id));
}

bool HasNoBulletConsumeItem(const int32_t skill_id) {
  return std::ranges::binary_search(kNoBulletConsumeSkills,
                                    static_cast<SkillId>(skill_id));
}

// The fields SendSkillUseRequest writes before FindParty's bitmap, which
// it writes only when the bitmap is not 0
std::optional<uint8_t> DecodeAffectedMemberBits(net::InPacket& packet,
                                                const int32_t skill_id,
                                                int32_t& bullet_item_id) {
  if (game::skill::IsSetPoseSkill(skill_id)) {
    [[maybe_unused]] const uint32_t pose_skill_id = packet.Decode4();
  }
  if (HasAntiRepeatPoint(skill_id)) {
    [[maybe_unused]] const uint16_t anti_repeat_x = packet.Decode2();
    [[maybe_unused]] const uint16_t anti_repeat_y = packet.Decode2();
  }
  if (HasNoBulletConsumeItem(skill_id)) {
    bullet_item_id = static_cast<int32_t>(packet.Decode4());
  }
  if (!game::skill::IsPartyStatChangeSkill(skill_id)) {
    return std::nullopt;
  }
  if (game::skill::HasSkillUseInnerTrailer(skill_id)) {
    // Without the bits the tail is 7 + 4n bytes, so its size tells
    if (packet.remaining() % sizeof(uint32_t) != 0) {
      return std::nullopt;
    }
  } else if (packet.remaining() <= kSkillUseTrailerBytes) {
    return std::nullopt;
  }
  return packet.Decode1();
}

// 0x1540366 and DoActiveSkill_Heal 0x1534EE0 write u16, u8 before the mob list
void SkipInnerTrailer(net::InPacket& packet, const int32_t skill_id) {
  if (game::skill::HasSkillUseInnerTrailer(skill_id)) {
    [[maybe_unused]] const uint16_t inner_delay = packet.Decode2();
    [[maybe_unused]] const uint8_t inner_flag = packet.Decode1();
  }
}

// CUserLocal::DoActiveSkill_TownPortal 0x153B4B0 and the fountain: x, y, u8 0
[[nodiscard]] std::optional<game::field::FieldPoint> DecodeSkillUsePoint(
    net::InPacket& packet) {
  const auto x = static_cast<int16_t>(packet.Decode2());
  const auto y = static_cast<int16_t>(packet.Decode2());
  [[maybe_unused]] const uint8_t unknown_point_flag = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0) {
    return std::nullopt;
  }
  return game::field::FieldPoint{.x = x, .y = y};
}

// SendSkillUseRequest 0x153FCF0: u8 count, then u32 ids, then the trailer
[[nodiscard]] bool DecodeTargetMobs(net::InPacket& packet,
                                    game::skill::SkillTargetMobs& mobs) {
  const size_t count = packet.Decode1();
  if (packet.failed() || count > mobs.ids.size() ||
      packet.remaining() != count * sizeof(uint32_t) + kSkillUseTrailerBytes) {
    return false;
  }
  for (size_t index = 0; index < count; ++index) {
    mobs.ids[index] = packet.Decode4();
  }
  mobs.count = count;
  return !packet.failed();
}

// sub_15356D0 for 4331006: u32 count, (u32 mob, u8 pulled) each, u8 left, u8 0
[[nodiscard]] bool DecodeSerialAttackCast(net::InPacket& packet,
                                          game::skill::SkillTargetMobs& mobs,
                                          bool& pulled, bool& left) {
  constexpr size_t kTargetBytes = sizeof(uint32_t) + sizeof(uint8_t);
  constexpr size_t kTrailerBytes = 2;
  const size_t count = packet.Decode4();
  if (packet.failed() || count > mobs.ids.size() ||
      packet.remaining() != count * kTargetBytes + kTrailerBytes) {
    return false;
  }
  for (size_t index = 0; index < count; ++index) {
    mobs.ids[index] = packet.Decode4();
    pulled = packet.Decode1() != 0 || pulled;
  }
  mobs.count = count;
  left = packet.Decode1() != 0;
  [[maybe_unused]] const uint8_t zero = packet.Decode1();
  return !packet.failed();
}

void RefuseSkillUse(const ChannelServer& server, const user::User& user,
                    const int32_t skill_id, const std::string_view reason) {
  util::LogWarn("[{}] {} skill use request (skill {}) refused: {}",
                server.name(), user.character_id(), skill_id, reason);
  user.socket().SendPacket(net::packets::wvs_context::StatChanged(
      user.character_data(), 0,
      net::packets::wvs_context::StatChangedExtra{
          .excl_request_sent = true,
          .secondary_stat_changed_point = std::nullopt,
          .battle_recovery_info = std::nullopt}));
}

}  // namespace

// CUserLocal::SendSkillUseRequest 0x153FCF0: time, skill, level, then a tail
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSkillUseRequest) {
  const uint32_t update_time = packet.Decode4();
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  // is_zero_skill 0xC6D5E0: the sender writes a literal 0 before the level
  if (game::job::IsZeroJob(game::skill::GetSkillRoot(skill_id))) {
    [[maybe_unused]] const uint8_t unknown_zero_byte = packet.Decode1();
  }
  const uint8_t level = packet.Decode1();
  if (packet.failed() || packet.remaining() > kMaxSkillUseTailBytes) {
    RefuseSkillUse(server, client, skill_id, "malformed");
    return;
  }
  std::optional<uint8_t> affected_member_bits;
  std::optional<game::summoned::SummonedSkillUse> summon;
  std::optional<game::field::FieldPoint> point;
  int32_t bullet_item_id = 0;
  game::skill::SkillTargetMobs target_mobs;
  bool target_pulled = false;
  bool facing_left = false;
  if (skill_id == game::skill::SkillIdValue(SkillId::kDual4ChainsOfHell)) {
    if (!DecodeSerialAttackCast(packet, target_mobs, target_pulled,
                                facing_left)) {
      RefuseSkillUse(server, client, skill_id, "malformed serial attack tail");
      return;
    }
  } else if (game::skill::HasSkillUsePoint(skill_id)) {
    point = DecodeSkillUsePoint(packet);
    if (!point) {
      RefuseSkillUse(server, client, skill_id, "malformed point tail");
      return;
    }
  } else if (game::skill::HasSkillUsePartyBits(skill_id)) {
    // DoActiveSkill_Heal and TryDoingMagicAttack 0x15035C6 always write them
    affected_member_bits = packet.Decode1();
    SkipInnerTrailer(packet, skill_id);
  } else if (game::summoned::IsSummonedSkill(skill_id)) {
    // CUserLocal::DoActiveSkill_Summon 0x153DEC0 sends no delay trailer
    game::summoned::SummonedSkillUse use;
    if (!use.Decode(packet, skill_id)) {
      RefuseSkillUse(server, client, skill_id, "malformed summon tail");
      return;
    }
    summon = use;
  } else if (game::skill::IsFieldTransferSkill(skill_id)) {
    // DoActiveSkill_FieldTransfer 0x1536E40 writes nothing after the level
    if (packet.remaining() != 0) {
      RefuseSkillUse(server, client, skill_id, "malformed tail");
      return;
    }
  } else {
    affected_member_bits =
        DecodeAffectedMemberBits(packet, skill_id, bullet_item_id);
    SkipInnerTrailer(packet, skill_id);
  }
  if (packet.failed() || (game::skill::IsTargetMobSkill(skill_id) &&
                          !DecodeTargetMobs(packet, target_mobs))) {
    RefuseSkillUse(server, client, skill_id, "malformed tail");
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const std::optional<game::field::TransferTarget> transfer =
      client.OnSkillUseRequest(
          game::skill::SkillUseRequest{
              .skill_id = skill_id,
              .level = level,
              .update_time = update_time,
              .affected_member_bits = affected_member_bits,
              .summon = summon,
              .target_mobs = target_mobs,
              .point = point,
              .bullet_item_id = bullet_item_id,
              .target_pulled = target_pulled,
              .facing_left = facing_left},
          now);
  if (transfer) {
    server.field_manager().TransferUser(client, *transfer, now);
  }
}

// DoActiveSkill_FieldTransfer 0x153734B: u32 skill, u8 1, in the next field
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserSpecialEffectLocal) {
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  [[maybe_unused]] const uint8_t unknown_flag = packet.Decode1();
  if (packet.failed() || packet.remaining() != 0 ||
      !game::skill::IsFieldTransferSkill(skill_id)) {
    util::LogWarn("[{}] {} special effect request (skill {}) malformed",
                  server.name(), client.character_id(), skill_id);
    return;
  }
  util::LogDebug("[{}] {} arrived by field transfer skill {}", server.name(),
                 client.character_id(), skill_id);
}

// No CP 143 sender sets ExclRequestSent, so nothing answers it
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kUserEffectLocal) {
  game::combat::SkillEffectRequest request;
  if (!request.Decode(packet)) {
    util::LogWarn("[{}] {} skill effect request (skill {}) malformed",
                  server.name(), client.character_id(), request.skill_id);
    return;
  }
  client.OnSkillEffectRequest(request, std::chrono::steady_clock::now());
}

// CUserLocal::CMicroBuff::SendMicroBuffEndTime 0x1532BF0: u32 skill, u32 end
LONEMS_PACKET_HANDLER(ChannelServer, opcode::Client::kMicroBuffEndTime) {
  const auto skill_id = static_cast<int32_t>(packet.Decode4());
  const uint32_t end_time = packet.Decode4();
  if (packet.failed() || packet.remaining() != 0) {
    util::LogWarn("[{}] {} micro buff end time malformed", server.name(),
                  client.character_id());
    return;
  }
  client.OnMicroBuffEndTime(skill_id, end_time,
                            std::chrono::steady_clock::now());
}

}  // namespace lonems::server
