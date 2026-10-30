#include "game/character/avatar_look.h"

#include <cstddef>
#include <cstdint>

#include "game/job/job.h"
#include "net/packet.h"

namespace lonems::game::character {

namespace {

// AvatarLook_Decode 0x6B5010: reads and drops a byte before the hair id
constexpr uint8_t kHairBodyPart = 0;
// AvatarLook_Decode: each (u8 body part, u32 item id) list ends with 0xFF
constexpr uint8_t kBodyPartListEnd = 0xFF;

void EncodeBodyParts(net::OutPacket& packet, const auto& items,
                     const size_t first) {
  for (size_t part = first; part < items.size(); ++part) {
    if (items[part] != 0) {
      packet.Encode1(static_cast<uint8_t>(part));
      packet.Encode4(static_cast<uint32_t>(items[part]));
    }
  }
  packet.Encode1(kBodyPartListEnd);
}

void DecodeBodyParts(net::InPacket& packet, auto& items, const size_t first) {
  for (uint8_t part = packet.Decode1();
       part != kBodyPartListEnd && !packet.failed(); part = packet.Decode1()) {
    const auto item_id = static_cast<int32_t>(packet.Decode4());
    if (part >= first && part < items.size()) {
      items[part] = item_id;
    }
  }
}

}  // namespace

void AvatarLook::Encode(net::OutPacket& packet) const {
  packet.Encode1(gender);
  packet.Encode1(skin);
  packet.Encode4(static_cast<uint32_t>(face));
  packet.Encode4(static_cast<uint32_t>(job));
  packet.Encode1(kHairBodyPart);
  packet.Encode4(static_cast<uint32_t>(hair()));
  EncodeBodyParts(packet, hair_equip, 1);
  EncodeBodyParts(packet, unseen_equip, 1);
  EncodeBodyParts(packet, totem_equip, 0);
  packet.Encode4(static_cast<uint32_t>(weapon_sticker_id));
  packet.Encode4(static_cast<uint32_t>(weapon_id));
  packet.Encode4(static_cast<uint32_t>(sub_weapon_id));
  packet.Encode1(draw_elf_ear ? 1 : 0);
  for (const int32_t pet_id : pet_ids) {
    packet.Encode4(static_cast<uint32_t>(pet_id));
  }
  if (job::IsDemonJob(job)) {
    packet.Encode4(static_cast<uint32_t>(demon_slayer_def_face_acc));
  } else if (job::IsXenonJob(job)) {
    packet.Encode4(static_cast<uint32_t>(xenon_def_face_acc));
  } else if (job::IsZeroJob(job)) {
    packet.Encode1(is_zero_beta_look ? 1 : 0);
  } else if (job::IsBeastTamerJob(job)) {
    packet.Encode4(static_cast<uint32_t>(beast_tamer_def_face_acc));
    packet.Encode1(beast_tamer_has_ear ? 1 : 0);
    packet.Encode4(static_cast<uint32_t>(beast_tamer_ear_id));
    packet.Encode1(beast_tamer_has_tail ? 1 : 0);
    packet.Encode4(static_cast<uint32_t>(beast_tamer_tail_id));
  }
  packet.Encode1(static_cast<uint8_t>(mixed_hair_color));
  packet.Encode1(static_cast<uint8_t>(mix_hair_percent));
}

void AvatarLook::Decode(net::InPacket& packet) {
  *this = AvatarLook{};
  gender = packet.Decode1();
  skin = packet.Decode1();
  face = static_cast<int32_t>(packet.Decode4());
  job = static_cast<int32_t>(packet.Decode4());
  packet.Decode1();
  hair_equip[0] = static_cast<int32_t>(packet.Decode4());
  DecodeBodyParts(packet, hair_equip, 1);
  DecodeBodyParts(packet, unseen_equip, 1);
  DecodeBodyParts(packet, totem_equip, 0);
  weapon_sticker_id = static_cast<int32_t>(packet.Decode4());
  weapon_id = static_cast<int32_t>(packet.Decode4());
  sub_weapon_id = static_cast<int32_t>(packet.Decode4());
  draw_elf_ear = packet.Decode1() != 0;
  for (int32_t& pet_id : pet_ids) {
    pet_id = static_cast<int32_t>(packet.Decode4());
  }
  if (job::IsDemonJob(job)) {
    demon_slayer_def_face_acc = static_cast<int32_t>(packet.Decode4());
  } else if (job::IsXenonJob(job)) {
    xenon_def_face_acc = static_cast<int32_t>(packet.Decode4());
  } else if (job::IsZeroJob(job)) {
    is_zero_beta_look = packet.Decode1() != 0;
  } else if (job::IsBeastTamerJob(job)) {
    beast_tamer_def_face_acc = static_cast<int32_t>(packet.Decode4());
    beast_tamer_has_ear = packet.Decode1() != 0;
    beast_tamer_ear_id = static_cast<int32_t>(packet.Decode4());
    beast_tamer_has_tail = packet.Decode1() != 0;
    beast_tamer_tail_id = static_cast<int32_t>(packet.Decode4());
  }
  mixed_hair_color = packet.Decode1();
  mix_hair_percent = packet.Decode1();
}

}  // namespace lonems::game::character
