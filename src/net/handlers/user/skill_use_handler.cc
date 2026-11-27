#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/combat.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/job/job.h"
#include "game/pet/pet.h"
#include "game/skill/resistance/wild_hunter/wild_hunter.h"
#include "game/skill/skill.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_id.h"
#include "game/skill/town_portal.h"
#include "game/summoned/summoned.h"
#include "net/packet.h"
#include "net/packet_handler.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "server/channel/channel_server.h"
#include "server/server_config.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "util/log.h"
#include "world/party/party.h"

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

// DoActiveSkill_StatChange_ByPet 0x153B7A0 ends its trailer u16 0, u8 1
constexpr uint8_t kSkillUseTrailerCastByPet = 1;

// SendSkillUseRequest 0x153FCF0 ends the same trailer with u8 0
[[nodiscard]] bool HasCastByPetTrailer(const std::span<const uint8_t> tail,
                                       const int32_t skill_id) {
  return game::pet::IsPetAutoBuffSkill(skill_id) &&
         tail.size() >= kSkillUseTrailerBytes &&
         tail.back() == kSkillUseTrailerCastByPet;
}

bool HasAntiRepeatPoint(const int32_t skill_id) {
  return game::skill::IsAntiRepeatBuffSkill(skill_id) ||
         std::ranges::binary_search(kAntiRepeatPointSkills,
                                    static_cast<SkillId>(skill_id));
}

bool HasNoBulletConsumeItem(const int32_t skill_id) {
  return std::ranges::binary_search(kNoBulletConsumeSkills,
                                    static_cast<SkillId>(skill_id));
}

// SendSkillUseRequest 0x1540289: CheckPoseSkill 0x14CDD3B casts with 1
[[nodiscard]] bool DecodePoseAutoCast(net::InPacket& packet,
                                      const int32_t skill_id) {
  constexpr uint32_t kPosePressed = 0;
  constexpr uint32_t kPoseAutoCast = 1;
  const uint32_t pose = packet.Decode4();
  if (pose != kPosePressed && pose != kPoseAutoCast) {
    util::LogWarn("[Skill] stance {} sent pose cast value {}, read as pressed",
                  skill_id, pose);
  }
  return pose == kPoseAutoCast;
}

// SendSkillUseRequest 0x1540343: u8 bits, u16 delay, u8 0, only when bits
[[nodiscard]] bool HasInnerTrailerBits(const std::span<const uint8_t> tail) {
  constexpr size_t kBitsHeadBytes = 4;
  constexpr size_t kMobCountOffset = kBitsHeadBytes;
  constexpr size_t kInnerFlagOffset = 3;
  const auto tail_size_for = [](const size_t head, const uint8_t count) {
    return head + sizeof(uint8_t) + (count * sizeof(uint32_t)) +
           kSkillUseTrailerBytes;
  };
  const auto u16_at = [tail](const size_t offset) {
    return static_cast<uint16_t>(tail[offset] | (tail[offset + 1] << 8));
  };
  if (tail.size() <= kMobCountOffset || tail[0] == 0 ||
      tail[kInnerFlagOffset] != 0 || tail.back() != 0 ||
      tail.size() != tail_size_for(kBitsHeadBytes, tail[kMobCountOffset]) ||
      u16_at(1) != u16_at(tail.size() - kSkillUseTrailerBytes)) {
    return false;
  }
  // A tail that also reads as no bits and n mobs is read that way
  return tail.size() != tail_size_for(0, tail[0]);
}

// SendSkillUseRequest's fields up to FindParty's bitmap, sent when not 0
std::optional<uint8_t> DecodeAffectedMemberBits(
    net::InPacket& packet, const int32_t skill_id, int32_t& bullet_item_id,
    bool& pose_auto_cast, std::optional<game::field::FieldPoint>& area_point) {
  if (game::skill::IsSetPoseSkill(skill_id)) {
    pose_auto_cast = DecodePoseAutoCast(packet, skill_id);
  }
  if (HasAntiRepeatPoint(skill_id)) {
    const auto x = static_cast<int16_t>(packet.Decode2());
    const auto y = static_cast<int16_t>(packet.Decode2());
    if (skill_id ==
            game::skill::SkillIdValue(SkillId::kFlameWizard4BurningConduit) ||
        skill_id == game::skill::SkillIdValue(SkillId::kHidden3SpiritTrap) ||
        skill_id == game::skill::SkillIdValue(SkillId::kZeroJrTimeDistortion)) {
      area_point = game::field::FieldPoint{.x = x, .y = y};
    }
  }
  if (HasNoBulletConsumeItem(skill_id)) {
    bullet_item_id = static_cast<int32_t>(packet.Decode4());
  }
  if (!game::skill::IsPartyStatChangeSkill(skill_id)) {
    return std::nullopt;
  }
  if (game::skill::HasSkillUseInnerTrailer(skill_id)) {
    if (!HasInnerTrailerBits(packet.unread())) {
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

// CUserLocal::DoActiveSkill_StatChangeAdmin 0x1534AE0
std::optional<uint8_t> DecodeStatChangeAdminTargets(net::InPacket& packet,
                                                    const user::User& caster) {
  const uint8_t encoded_count = packet.Decode1();
  if (packet.remaining() < kSkillUseTrailerBytes) {
    return std::nullopt;
  }
  const size_t id_bytes = packet.remaining() - kSkillUseTrailerBytes;
  const size_t count = id_bytes / sizeof(uint32_t);
  if (id_bytes % sizeof(uint32_t) != 0 || count == 0 ||
      count > kChannelUserCapacity ||
      static_cast<uint8_t>(count) != encoded_count ||
      packet.Decode4() != caster.character_id()) {
    return std::nullopt;
  }
  uint8_t bits = 0;
  const auto& party = caster.party().party_members();
  for (size_t i = 1; i < count; ++i) {
    const uint32_t id = packet.Decode4();
    if (id != 0 && party.party_id != 0) {
      if (const auto slot = party.FindSlot(id)) {
        bits |= static_cast<uint8_t>(
            1U << (world::party::kMaxPartyMembers - 1 - *slot));
      }
    }
  }
  static_cast<void>(packet.Decode2());
  // DoActiveSkill_StatChangeAdmin 0x1534E5F sends the final byte
  constexpr uint8_t kStatChangeAdminTail = 0;
  if (packet.Decode1() != kStatChangeAdminTail) {
    return std::nullopt;
  }
  return bits;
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

// TryDoingMonsterMagnet: u32 count, (u32 mob, u8 pulled) each, u8 left, u8 0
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

// SendSkillUseRequest 0x15403DC adds the facing u8 after the trailer for these
[[nodiscard]] bool HasSkillUseFacing(const int32_t skill_id) {
  return skill_id == game::skill::SkillIdValue(
                         SkillId::kWildHunter3HuntingAssistantUnit) ||
         skill_id == game::skill::SkillIdValue(SkillId::kWildHunter4DrillSalvo);
}

// u16 x, u16 y, the u16 delay and u8 0 trailer, u8 facing
[[nodiscard]] std::optional<game::field::FieldPoint> DecodeFacingPointTail(
    net::InPacket& packet, bool& left) {
  const auto x = static_cast<int16_t>(packet.Decode2());
  const auto y = static_cast<int16_t>(packet.Decode2());
  [[maybe_unused]] const uint16_t delay = packet.Decode2();
  [[maybe_unused]] const uint8_t zero = packet.Decode1();
  left = packet.Decode1() != 0;
  if (packet.failed() || packet.remaining() != 0) {
    return std::nullopt;
  }
  return game::field::FieldPoint{.x = x, .y = y};
}

// DoActiveSkill_JaguarSkill 0x1532780: u16 x, u16 y, u8 left end the packet
[[nodiscard]] std::optional<game::field::FieldPoint> DecodeJaguarSkillTail(
    net::InPacket& packet, bool& left) {
  const auto x = static_cast<int16_t>(packet.Decode2());
  const auto y = static_cast<int16_t>(packet.Decode2());
  left = packet.Decode1() != 0;
  if (packet.failed() || packet.remaining() != 0) {
    return std::nullopt;
  }
  return game::field::FieldPoint{.x = x, .y = y};
}

// DoActiveSkill_MobCapture 0x15412F5: a u32 mob object id ends the packet
[[nodiscard]] bool DecodeCaptureTail(net::InPacket& packet,
                                     game::skill::SkillTargetMobs& mobs) {
  mobs.ids[0] = packet.Decode4();
  mobs.count = 1;
  return !packet.failed() && packet.remaining() == 0;
}

// DoActiveSkill_SummonMonster 0x15417C3: u32 template, u16 x, u16 y, u8 left
[[nodiscard]] std::optional<game::skill::CalledMob> DecodeCalledMobTail(
    net::InPacket& packet) {
  game::skill::CalledMob mob;
  mob.template_id = static_cast<int32_t>(packet.Decode4());
  mob.x = static_cast<int16_t>(packet.Decode2());
  mob.y = static_cast<int16_t>(packet.Decode2());
  mob.left = packet.Decode1() != 0;
  if (packet.failed() || packet.remaining() != 0) {
    return std::nullopt;
  }
  return mob;
}

// DoActiveSkill_FlareBlink 0x153A520: reserve x y, x y, u8 0, u8 can_trace
[[nodiscard]] std::optional<game::skill::ReserveTeleport>
DecodeReserveTeleportTail(net::InPacket& packet) {
  game::skill::ReserveTeleport teleport;
  teleport.reserve.x = static_cast<int16_t>(packet.Decode2());
  teleport.reserve.y = static_cast<int16_t>(packet.Decode2());
  teleport.position.x = static_cast<int16_t>(packet.Decode2());
  teleport.position.y = static_cast<int16_t>(packet.Decode2());
  [[maybe_unused]] const uint8_t zero = packet.Decode1();
  teleport.can_trace = packet.Decode1() != 0;
  if (packet.failed() || packet.remaining() != 0) {
    return std::nullopt;
  }
  return teleport;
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
  const bool admin_party_buff =
      game::skill::IsPartyStatChangeAdminSkill(skill_id);
  if (packet.failed() ||
      (!admin_party_buff && packet.remaining() > kMaxSkillUseTailBytes)) {
    RefuseSkillUse(server, client, skill_id, "malformed");
    return;
  }
  std::optional<uint8_t> affected_member_bits;
  std::optional<game::summoned::SummonedSkillUse> summon;
  std::optional<game::field::FieldPoint> point;
  int32_t bullet_item_id = 0;
  game::skill::SkillTargetMobs target_mobs;
  bool target_pulled = false;
  bool pose_auto_cast = false;
  bool cast_by_pet = false;
  bool facing_left = false;
  std::optional<game::skill::CalledMob> called_mob;
  std::optional<game::skill::ReserveTeleport> reserve_teleport;
  if (admin_party_buff) {
    affected_member_bits = DecodeStatChangeAdminTargets(packet, client);
    if (!affected_member_bits) {
      RefuseSkillUse(server, client, skill_id, "malformed area buff targets");
      return;
    }
  } else if (skill_id ==
             game::skill::SkillIdValue(SkillId::kFlameWizard2Flashfire)) {
    reserve_teleport = DecodeReserveTeleportTail(packet);
    if (!reserve_teleport) {
      RefuseSkillUse(server, client, skill_id, "malformed reserve point tail");
      return;
    }
  } else if (skill_id ==
             game::skill::SkillIdValue(SkillId::kDual4ChainsOfHell)) {
    if (!DecodeSerialAttackCast(packet, target_mobs, target_pulled,
                                facing_left)) {
      RefuseSkillUse(server, client, skill_id, "malformed serial attack tail");
      return;
    }
  } else if (HasSkillUseFacing(skill_id)) {
    point = DecodeFacingPointTail(packet, facing_left);
    if (!point) {
      RefuseSkillUse(server, client, skill_id, "malformed facing point tail");
      return;
    }
  } else if (game::skill::IsJaguarSkill(skill_id)) {
    point = DecodeJaguarSkillTail(packet, facing_left);
    if (!point) {
      RefuseSkillUse(server, client, skill_id, "malformed jaguar skill tail");
      return;
    }
  } else if (skill_id == game::skill::SkillIdValue(SkillId::kCitizenCapture)) {
    if (!DecodeCaptureTail(packet, target_mobs)) {
      RefuseSkillUse(server, client, skill_id, "malformed capture tail");
      return;
    }
  } else if (skill_id ==
             game::skill::SkillIdValue(SkillId::kCitizenCallOfTheHunter)) {
    called_mob = DecodeCalledMobTail(packet);
    if (!called_mob) {
      RefuseSkillUse(server, client, skill_id, "malformed called mob tail");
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
  } else if (game::summoned::IsCastSummonedSkill(skill_id)) {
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
    cast_by_pet = HasCastByPetTrailer(packet.unread(), skill_id);
    affected_member_bits = DecodeAffectedMemberBits(
        packet, skill_id, bullet_item_id, pose_auto_cast, point);
    if (point &&
        (packet.failed() || packet.remaining() != kSkillUseTrailerBytes ||
         !game::skill::IsCastPointNearUser(client, *point,
                                           game::constants::kCastPointSlack))) {
      RefuseSkillUse(server, client, skill_id, "invalid area cast point");
      return;
    }
    if (affected_member_bits) {
      SkipInnerTrailer(packet, skill_id);
    }
  }
  if (packet.failed() || (game::skill::IsTargetMobSkill(skill_id) &&
                          !DecodeTargetMobs(packet, target_mobs))) {
    RefuseSkillUse(server, client, skill_id, "malformed tail");
    return;
  }
  const std::chrono::steady_clock::time_point now =
      std::chrono::steady_clock::now();
  const std::optional<game::field::TransferTarget> transfer =
      client.skills().OnSkillUseRequest(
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
              .facing_left = facing_left,
              .called_mob = called_mob,
              .pose_auto_cast = pose_auto_cast,
              .reserve_teleport = reserve_teleport,
              .cast_by_pet = cast_by_pet},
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
  client.skills().OnSkillEffectRequest(request,
                                       std::chrono::steady_clock::now());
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
  client.combat().OnMicroBuffEndTime(skill_id, end_time,
                                     std::chrono::steady_clock::now());
}

}  // namespace lonems::server
