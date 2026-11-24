#include "game/item/nebulite.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>

#include "game/character/character_stat.h"
#include "game/character/new_character.h"
#include "game/constants/item/enchant_constants.h"
#include "game/constants/item/nebulite_constants.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/item/item_upgrade.h"
#include "util/rng.h"
#include "wz/item_info.h"
#include "wz/item_option_info.h"

namespace lonems::game::item {

namespace {

namespace nc = constants;
using constants::NebuliteGrade;

// get_nebulite_grade 0x6DA9A0: id / 1000 3060 to 3064 are D to S
constexpr int32_t kNebuliteGradeBase = 3060;
// is_nebulite_blocked_for_force_shield 0x920110: (id - 3060000) / 10 groups
constexpr std::array<int32_t, 12> kShieldBlockedNebuliteGroups = {
    5, 105, 119, 132, 205, 219, 230, 305, 319, 405, 419, 440};
constexpr int32_t kShieldBlockedEquipGroup = 1099;
constexpr int32_t kNebuliteGroupDivisor = 10;

// The optionType codes is_nebulite_suitable_for_equip 0x98A4D0 switches on
enum class SocketOptionType : int32_t {
  kWeapon = 10,
  kNotWeapon = 11,
  kArmor = 20,
  kNotArmor = 21,
  kAccessory = 40,
  kNotAccessory = 41,
  kCap = 51,
  kClothes = 52,
  kPantsOrLongcoat = 53,
  kGloves = 54,
  kShoes = 55,
};

// is_nebulite_suitable_for_equip 0x98A4D0 case 0x14: parts 1, 5-10, 50, 51
constexpr std::array<BodyPart, 9> kArmorBodyParts = {
    BodyPart::kCap,    BodyPart::kGloves,  BodyPart::kShoes,
    BodyPart::kShield, BodyPart::kClothes, BodyPart::kPants,
    BodyPart::kCape,   BodyPart::kBelt,    BodyPart::kShoulder};
// is_nebulite_suitable_for_equip 0x98A4D0 case 0x28: parts 2-4, 12, 13, 15-17
constexpr std::array<BodyPart, 8> kAccessoryBodyParts = {
    BodyPart::kPendant, BodyPart::kRing1, BodyPart::kRing2,
    BodyPart::kRing3,   BodyPart::kRing4, BodyPart::kFaceAcc,
    BodyPart::kEyeAcc,  BodyPart::kEarAcc};

[[nodiscard]] bool IsDragonOrMechanicPart(const BodyPart part) {
  return (part >= BodyPart::kDragonCap && part <= BodyPart::kDragonShoes) ||
         (part >= BodyPart::kMechanicEngine &&
          part <= BodyPart::kMechanicTransister);
}

[[nodiscard]] bool IsTotemPart(const BodyPart part) {
  return part >= BodyPart::kTotem && part <= BodyPart::kTotem3;
}

// get_bodypart_from_item 0x582E50 with a gender: the first part, 0 if none
[[nodiscard]] BodyPart FirstBodyPart(const int32_t item_id,
                                     const character::Gender gender) {
  return character::GetBodyPartFromItem(item_id, gender);
}

// Shared by CDraggableItem::CheckDropOnNebuliteMount 0x6DEE90 and two more
[[nodiscard]] UpgradeRefusal CheckSocketEquip(const UpgradeTarget& target,
                                              const character::Gender gender) {
  const ItemSlotEquip& equip = target.equip;
  const int32_t equip_id = equip.base.item_id;
  if (equip.IsProtectedItem()) {
    return "sealed";
  }
  if (IsSocketBlockedRing(equip_id)) {
    return "ring blocked from sockets";
  }
  const BodyPart part = FirstBodyPart(equip_id, gender);
  if (IsDragonOrMechanicPart(part) || IsTotemPart(part)) {
    return "body part has no socket";
  }
  if (equip.base.IsCashItem() || target.equip_item.cash() != 0) {
    return "cash equip";
  }
  if (target.equip_item.tuc() == 0 && !IsTucIgnoreItem(equip_id)) {
    return "no upgrade slots";
  }
  if (target.equip_item.no_potential() != 0) {
    return "noPotential equip";
  }
  return std::nullopt;
}

[[nodiscard]] bool HasState(const ItemSlotEquip& equip, const int16_t bit) {
  return (equip.option.socket_state & bit) != 0;
}

[[nodiscard]] bool InParts(const std::span<const BodyPart> parts,
                           const BodyPart part) {
  return std::ranges::contains(parts, part);
}

// A uniform nebulite of the grade, 0 when the grade loaded none
[[nodiscard]] int32_t PickNebulite(const NebuliteGrade grade, util::Rng& rng) {
  const std::span<const int32_t> ids =
      wz::ItemOptionInfo::Get().GetNebulites(std::to_underlying(grade));
  if (ids.empty()) {
    return 0;
  }
  return ids[static_cast<size_t>(
      rng.NextInt(0, static_cast<int32_t>(ids.size()) - 1))];
}

// The grade, or the next one with the chance in percent for that grade
[[nodiscard]] NebuliteGrade RollGradeUp(const NebuliteGrade grade,
                                        const std::span<const int32_t> percents,
                                        util::Rng& rng) {
  const auto index = std::to_underlying(grade);
  if (index < 0 || std::cmp_greater_equal(index, percents.size())) {
    return grade;
  }
  const bool up = rng.Roll(percents[index], constants::kMaxSuccessPercent);
  return up ? static_cast<NebuliteGrade>(index + 1) : grade;
}

}  // namespace

NebuliteGrade GetNebuliteGrade(const int32_t item_id) {
  const int32_t grade = item_id / 1000 - kNebuliteGradeBase;
  if (grade < 0 || grade >= wz::kNebuliteGradeCount) {
    return NebuliteGrade::kNone;
  }
  return static_cast<NebuliteGrade>(grade);
}

bool CanMountNebulite(const int32_t nebulite_id, const int32_t equip_id) {
  const wz::SocketOption* nebulite =
      wz::ItemOptionInfo::Get().GetNebulite(nebulite_id);
  if (nebulite == nullptr || wz::ItemInfo::Get().GetItem(equip_id) == nullptr) {
    return false;
  }
  if (equip_id / 1000 == kShieldBlockedEquipGroup &&
      std::ranges::contains(
          kShieldBlockedNebuliteGroups,
          (nebulite_id - nc::kNebuliteItemIdBase) / kNebuliteGroupDivisor)) {
    return false;
  }
  const BodyPart part = FirstBodyPart(equip_id, character::Gender::kNone);
  if (part == BodyPart::kNone || IsDragonOrMechanicPart(part)) {
    return false;
  }
  const bool weapon = part == BodyPart::kWeapon;
  const bool sub_weapon = IsSubWeapon(equip_id);
  const bool zero_sub_weapon = IsZeroSubWeaponItem(equip_id);
  switch (static_cast<SocketOptionType>(nebulite->option_type)) {
    case SocketOptionType::kWeapon:
      return weapon || sub_weapon || zero_sub_weapon;
    case SocketOptionType::kNotWeapon:
      return !weapon && !sub_weapon && !zero_sub_weapon;
    case SocketOptionType::kArmor:
      return InParts(kArmorBodyParts, part) && !zero_sub_weapon;
    case SocketOptionType::kNotArmor:
      return !InParts(kArmorBodyParts, part) || zero_sub_weapon;
    case SocketOptionType::kAccessory:
      return InParts(kAccessoryBodyParts, part);
    case SocketOptionType::kNotAccessory:
      return !InParts(kAccessoryBodyParts, part);
    case SocketOptionType::kCap:
      return part == BodyPart::kCap;
    case SocketOptionType::kClothes:
      return part == BodyPart::kClothes;
    case SocketOptionType::kPantsOrLongcoat:
      return (part == BodyPart::kClothes && IsLongCoat(equip_id)) ||
             part == BodyPart::kPants;
    case SocketOptionType::kGloves:
      return part == BodyPart::kGloves;
    case SocketOptionType::kShoes:
      return part == BodyPart::kShoes;
  }
  return true;
}

UpgradeRefusal CheckSocketCreate(const UpgradeTarget& target,
                                 const character::Gender gender) {
  if (const UpgradeRefusal refused = CheckSocketEquip(target, gender)) {
    return refused;
  }
  if (HasState(target.equip, nc::kSocketStateOpen0) ||
      HasState(target.equip, nc::kSocketStateFilled0)) {
    return "already has a socket";
  }
  return std::nullopt;
}

UpgradeRefusal CheckNebuliteMount(const UpgradeTarget& target,
                                  const character::Gender gender,
                                  const int32_t nebulite_id) {
  if (const UpgradeRefusal refused = CheckSocketEquip(target, gender)) {
    return refused;
  }
  const ItemSlotEquip& equip = target.equip;
  if (!HasState(equip, nc::kSocketStateHasSocket)) {
    return "no socket";
  }
  if (!HasState(equip, nc::kSocketStateOpen0) ||
      HasState(equip, nc::kSocketStateFilled0)) {
    return "socket not open or already filled";
  }
  if (!CanMountNebulite(nebulite_id, equip.base.item_id)) {
    return "nebulite does not fit the equip";
  }
  return std::nullopt;
}

UpgradeRefusal CheckNebuliteDiffuse(const UpgradeTarget& target,
                                    const character::Gender gender) {
  if (const UpgradeRefusal refused = CheckSocketEquip(target, gender)) {
    return refused;
  }
  const ItemSlotEquip& equip = target.equip;
  if (!HasState(equip, nc::kSocketStateHasSocket)) {
    return "no socket";
  }
  if (!HasState(equip, nc::kSocketStateOpen0) ||
      !HasState(equip, nc::kSocketStateFilled0)) {
    return "socket holds no nebulite";
  }
  return std::nullopt;
}

UpgradeRefusal CheckRerollableNebulite(const ItemSlot& item) {
  const int32_t item_id = Base(item).item_id;
  if (!IsNebuliteItem(item_id) ||
      wz::ItemOptionInfo::Get().GetNebulite(item_id) == nullptr) {
    return "not a nebulite";
  }
  const NebuliteGrade grade = GetNebuliteGrade(item_id);
  if (grade == NebuliteGrade::kNone || grade == NebuliteGrade::kS) {
    return "S grade nebulite";
  }
  return std::nullopt;
}

std::optional<FusionFee> GetFusionFee(const NebuliteGrade higher) {
  switch (higher) {
    case NebuliteGrade::kD:
      return FusionFee{.money = nc::kFusionMesoFee[0], .tickets = 0};
    case NebuliteGrade::kC:
      return FusionFee{.money = nc::kFusionMesoFee[1], .tickets = 0};
    case NebuliteGrade::kB:
      return FusionFee{.money = 0, .tickets = nc::kFusionTicketFee[0]};
    case NebuliteGrade::kA:
      return FusionFee{.money = 0, .tickets = nc::kFusionTicketFee[1]};
    case NebuliteGrade::kNone:
    case NebuliteGrade::kS:
      break;
  }
  return std::nullopt;
}

int32_t RollAlienCube(const int32_t nebulite_id, util::Rng& rng) {
  const NebuliteGrade grade = GetNebuliteGrade(nebulite_id);
  if (grade == NebuliteGrade::kNone || grade == NebuliteGrade::kS) {
    return 0;
  }
  return PickNebulite(RollGradeUp(grade, nc::kAlienCubeGradeUpPercent, rng),
                      rng);
}

int32_t RollBoAlienCube(const int32_t nebulite_id, util::Rng& rng) {
  constexpr std::array<int32_t, 4> kBoGradeUpPercent = {10, 5, 2, 1};
  const NebuliteGrade grade = GetNebuliteGrade(nebulite_id);
  if (grade == NebuliteGrade::kNone) {
    return 0;
  }
  return PickNebulite(RollGradeUp(grade, kBoGradeUpPercent, rng), rng);
}

int32_t RollNebuliteFusion(const int32_t first_id, const int32_t second_id,
                           util::Rng& rng) {
  const NebuliteGrade higher =
      std::max(GetNebuliteGrade(first_id), GetNebuliteGrade(second_id));
  if (higher == NebuliteGrade::kNone || higher == NebuliteGrade::kS) {
    return 0;
  }
  return PickNebulite(RollGradeUp(higher, nc::kFusionGradeUpPercent, rng), rng);
}

int32_t RollNebuliteBox(util::Rng& rng) {
  int32_t total = 0;
  for (const int32_t weight : nc::kNebuliteBoxGradeWeights) {
    total += weight;
  }
  int32_t roll = rng.NextInt(1, total);
  for (size_t grade = 0; grade < nc::kNebuliteBoxGradeWeights.size(); ++grade) {
    roll -= nc::kNebuliteBoxGradeWeights[grade];
    if (roll <= 0) {
      return PickNebulite(static_cast<NebuliteGrade>(grade), rng);
    }
  }
  return 0;
}

bool RollSocketCreate(const wz::ItemTemplate& creator, util::Rng& rng) {
  return rng.NextInt(1, constants::kMaxSuccessPercent) <= creator.success();
}

void AddSocket(ItemSlotEquip& equip) {
  equip.option.socket_state =
      static_cast<int16_t>(equip.option.socket_state |
                           nc::kSocketStateHasSocket | nc::kSocketStateOpen0);
}

void MountNebulite(ItemSlotEquip& equip, const int32_t nebulite_id) {
  equip.option.sockets[0] =
      static_cast<uint16_t>(nebulite_id - nc::kNebuliteItemIdBase);
  equip.option.socket_state =
      static_cast<int16_t>(equip.option.socket_state | nc::kSocketStateFilled0);
}

void EmptySocket(ItemSlotEquip& equip) {
  equip.option.sockets[0] = 0;
  equip.option.socket_state = static_cast<int16_t>(equip.option.socket_state &
                                                   ~nc::kSocketStateFilled0);
}

}  // namespace lonems::game::item
