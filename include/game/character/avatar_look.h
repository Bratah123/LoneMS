#ifndef LONEMS_GAME_CHARACTER_AVATAR_LOOK_H_
#define LONEMS_GAME_CHARACTER_AVATAR_LOOK_H_

#include <array>
#include <cstddef>
#include <cstdint>

#include "net/packet.h"

namespace lonems::game::character {

// AvatarLook_Decode 0x6B5010: anHairEquip / anUnseenEquip hold body parts
// 0-65 (66 x u32); body part 0 is the hair.
inline constexpr size_t kBodyPartCount = 66;
// AvatarLook +561: DecodeBuffer of 12 bytes, three pet item ids.
inline constexpr size_t kAvatarPetCount = 3;
// AvatarLook +573: third (u8, u32) list, item body parts 5000-5002.
inline constexpr size_t kTotemCount = 3;
// sub_6BEEE0 (AvatarLook from CharacterData): body part 11 is the weapon.
inline constexpr size_t kWeaponBodyPart = 11;
// sub_6BEEE0: body part 10 is the sub weapon (shield).
inline constexpr size_t kSubWeaponBodyPart = 10;

struct AvatarLook {
  uint8_t gender = 0;
  uint8_t skin = 0;
  int32_t face = 0;
  int32_t weapon_sticker_id = 0;
  int32_t weapon_id = 0;
  int32_t sub_weapon_id = 0;
  std::array<int32_t, kBodyPartCount> hair_equip{};
  std::array<int32_t, kBodyPartCount> unseen_equip{};
  std::array<int32_t, kAvatarPetCount> pet_ids{};
  std::array<int32_t, kTotemCount> totem_equip{};
  int32_t job = 0;
  bool draw_elf_ear = false;
  int32_t demon_slayer_def_face_acc = 0;
  int32_t xenon_def_face_acc = 0;
  bool is_zero_beta_look = false;
  int32_t mixed_hair_color = 0;
  int32_t mix_hair_percent = 0;
  int32_t beast_tamer_def_face_acc = 0;
  bool beast_tamer_has_ear = false;
  bool beast_tamer_has_tail = false;
  int32_t beast_tamer_ear_id = 0;
  int32_t beast_tamer_tail_id = 0;

  [[nodiscard]] int32_t hair() const { return hair_equip[0]; }

  void Encode(net::OutPacket& packet) const;
  void Decode(net::InPacket& packet);
};

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_AVATAR_LOOK_H_
