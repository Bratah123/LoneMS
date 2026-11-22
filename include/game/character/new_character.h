#ifndef LONEMS_GAME_CHARACTER_NEW_CHARACTER_H_
#define LONEMS_GAME_CHARACTER_NEW_CHARACTER_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/item/body_part.h"
#include "game/job/job.h"
#include "net/packet.h"

namespace lonems::game::character {

inline constexpr size_t kMaxNewCharacterSelections = 16;
inline constexpr size_t kMinCharacterNameLength = 4;
inline constexpr size_t kMaxCharacterNameLength = 12;

// CP 73 from the VM in SendNewCharPacketVM 0x9D3C38, in the client's order
struct NewCharacterRequest {
  std::string name;
  int32_t key_setting_type = 0;
  int32_t event_new_char_job = 0;
  int32_t race = 0;
  int16_t sub_job = 0;
  uint8_t gender = 0;
  uint8_t skin = 0;
  uint8_t selection_count = 0;
  std::array<int32_t, kMaxNewCharacterSelections> selections{};

  [[nodiscard]] std::span<const int32_t> selected() const {
    return std::span(selections).first(selection_count);
  }

  // False when the packet is short or has more selections than any list
  [[nodiscard]] bool Decode(net::InPacket& packet);
};

enum class NewCharacterError : uint8_t {
  kInvalidRace,
  kInvalidSubJob,
  kInvalidGender,
  kInvalidSelection,
  kInvalidSkin,
};

[[nodiscard]] std::string_view NewCharacterErrorName(NewCharacterError error);

struct NewCharacterEquip {
  item::BodyPart body_part = item::BodyPart::kNone;
  int32_t item_id = 0;
};

// What a validated request becomes: the look and the starting equips
struct NewCharacterPlan {
  std::string name;
  int32_t key_setting_type = 0;
  int16_t job = 0;
  int16_t sub_job = 0;
  uint8_t gender = 0;
  uint8_t skin = 0;
  int32_t face = 0;
  int32_t hair = 0;
  int32_t def_face_acc = 0;
  uint8_t equip_count = 0;
  std::array<NewCharacterEquip, kMaxNewCharacterSelections> equips{};
};

// CCurseProcess::IsValidCharacterName 0xD3F460: 4 to 12 alnum, not forbidden
[[nodiscard]] bool IsValidCharacterName(std::string_view name);
// Etc/ForbiddenName.img, read by CCurseProcess::LoadForbiddenName
[[nodiscard]] bool IsForbiddenName(std::string_view name);

// get_beginner_job_from_race 0x9CD260, nullopt for an unknown race
[[nodiscard]] std::optional<job::Job> GetBeginnerJobFromRace(int32_t race);
// get_weapon_type 0x581EA0, kNone when the item is not a weapon
[[nodiscard]] item::WeaponType GetWeaponType(int32_t item_id);
[[nodiscard]] inline int32_t WeaponTypeOf(const int32_t item_id) {
  return std::to_underlying(GetWeaponType(item_id));
}
// get_gender_from_id 0x581F00
[[nodiscard]] Gender GetGenderFromId(int32_t item_id);
// get_bodypart_from_item 0x582570: the first body part, kNone if none or the
// item is for the other gender
[[nodiscard]] item::BodyPart GetBodyPartFromItem(int32_t item_id,
                                                 Gender gender);

// Etc/MakeCharInfo.img checks, then the CLogin::GetSelectedAL 0x9CE030 picks
[[nodiscard]] std::expected<NewCharacterPlan, NewCharacterError>
ValidateNewCharacter(const NewCharacterRequest& request,
                     uint8_t account_gender);

// The new character with its starting equips, item SNs from first_sn on
[[nodiscard]] CharacterData MakeNewCharacter(const NewCharacterPlan& plan,
                                             uint32_t account_id,
                                             uint8_t world_id, int64_t first_sn,
                                             int64_t now_unix_millis);

}  // namespace lonems::game::character

#endif  // LONEMS_GAME_CHARACTER_NEW_CHARACTER_H_
