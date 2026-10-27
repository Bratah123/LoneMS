#include "game/character/new_character.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "db/character_repository.h"
#include "game/character/character_data.h"
#include "game/character/job.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item_slot.h"
#include "net/packet.h"
#include "util/fixed_string.h"
#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/wz_package.h"

namespace lonems::game::character {

namespace {

// sub_A1CB20 (race select): the sub job CLogin+1184 gets for these races
constexpr int16_t kSubJobDualBlade = 1;
constexpr int16_t kSubJobCannoneer = 2;
constexpr int16_t kSubJobJett = 10;
constexpr int16_t kSubJobNone = 0;
// sub_9D6420: race 8 reads MakeCharInfo/000_1, the others %03d of the job
constexpr std::string_view kDualBladeMakeCharKey = "000_1";
constexpr std::string_view kMaleSelection = "male";
constexpr std::string_view kFemaleSelection = "female";

// sub_9CE030: a small value in list 2 is a skin for these races...
constexpr std::array<Race, 12> kSkinInSecondListRaces = {
    Race::kResistance, Race::kNormal,   Race::kCygnus, Race::kPhantom,
    Race::kDual,       Race::kLuminous, Race::kKaiser, Race::kAngelicBurster,
    Race::kCannon,     Race::kZero,     Race::kHidden, Race::kBeastTamer};
// ...and a hair colour (hair = value + 10 * (hair / 10)) for these
constexpr std::array<Race, 4> kHairColourInSecondListRaces = {
    Race::kMichael, Race::kXenon, Race::kHayato, Race::kKanna};
// sub_9CE030: a small value in list 3 is a skin for these races
constexpr std::array<Race, 8> kSkinInThirdListRaces = {
    Race::kResistance, Race::kNormal, Race::kAran,   Race::kEvan,
    Race::kMichael,    Race::kXenon,  Race::kHayato, Race::kKanna};
constexpr size_t kSecondList = 2;
constexpr size_t kThirdList = 3;
constexpr int32_t kItemCategoryDivisor = 10000;
constexpr int32_t kFaceCategory = 2;
constexpr int32_t kHairCategory = 3;
constexpr int32_t kHairColourDivisor = 10;

// get_weapon_type 0x581EA0: table 0x1DFE348, entries 1 to 31
constexpr std::array<item::WeaponType, 31> kWeaponTypes = {
    item::WeaponType::kOhSword,
    item::WeaponType::kOhAxe,
    item::WeaponType::kOhMace,
    item::WeaponType::kDagger,
    item::WeaponType::kWand,
    item::WeaponType::kStaff,
    item::WeaponType::kThSword,
    item::WeaponType::kThAxe,
    item::WeaponType::kThMace,
    item::WeaponType::kSpear,
    item::WeaponType::kPolearm,
    item::WeaponType::kBow,
    item::WeaponType::kCrossbow,
    item::WeaponType::kThrowingGlove,
    item::WeaponType::kKnuckle,
    item::WeaponType::kGun,
    item::WeaponType::kBarehand,
    item::WeaponType::kSubDagger,
    item::WeaponType::kDualBow,
    item::WeaponType::kHandCannon,
    item::WeaponType::kMagicArrowAndCarte,
    item::WeaponType::kCane,
    item::WeaponType::kRod,
    item::WeaponType::kSoulShooter,
    item::WeaponType::kKatana,
    item::WeaponType::kFan,
    item::WeaponType::kOhDevilSword,
    item::WeaponType::kChainSword,
    item::WeaponType::kBigSword,
    item::WeaponType::kLongSword,
    item::WeaponType::kScepter};
constexpr int32_t kItemTypeDivisor = 1000000;
constexpr int32_t kWeaponTypeModulo = 100;
constexpr int32_t kWeaponCategoryDivisor = 100000;
constexpr int32_t kOneHandedWeaponGroup = 16;
constexpr int32_t kTwoHandedWeaponGroup = 17;
// get_gender_from_id 0x581F00: items 254xxxx are gendered like equips, and
// 119xxxx / 168xxxx never are
constexpr int32_t kGenderedNonEquipCategory = 254;
constexpr int32_t kItemGenderDivisor = 1000;
constexpr int32_t kItemGenderModulo = 10;

constexpr int32_t kSkinBodyItemBase = 2000;
constexpr int32_t kSkinHeadItemBase = 12000;
constexpr std::string_view kMakeCharInfoInfo = "info";
constexpr std::string_view kMakeCharInfoHairColours = "color";
// Henesys until the beginner tutorial fields have scripts
constexpr uint32_t kNewCharacterFieldId = 100000000;
constexpr uint64_t kNewCharacterSaveSeq = 1;

bool RaceIn(const int32_t race, const std::span<const Race> races) {
  return std::ranges::contains(races, race,
                               [](Race r) { return static_cast<int32_t>(r); });
}

bool IsEquipItem(const int32_t item_id) {
  return item_id / kItemTypeDivisor ==
         static_cast<int32_t>(inventory::InventoryType::kEquip);
}

int16_t SubJobForRace(const int32_t race) {
  switch (static_cast<Race>(race)) {
    case Race::kDual:
      return kSubJobDualBlade;
    case Race::kCannon:
      return kSubJobCannoneer;
    case Race::kJett:
      return kSubJobJett;
    default:
      return kSubJobNone;
  }
}

std::string MakeCharKey(const int32_t race, const Job job) {
  if (static_cast<Race>(race) == Race::kDual) {
    return std::string(kDualBladeMakeCharKey);
  }
  return std::format("{:03}", JobId(job));
}

// MakeCharInfo/3002 has male0 / male1 presets, the rest just male / female
bool IsSelectionForGender(const std::string_view name, const Gender gender) {
  const std::string_view prefix =
      gender == Gender::kMale ? kMaleSelection : kFemaleSelection;
  if (!name.starts_with(prefix)) {
    return false;
  }
  return std::ranges::all_of(name.substr(prefix.size()), [](char c) {
    return std::isdigit(static_cast<unsigned char>(c)) != 0;
  });
}

std::optional<size_t> ParseIndex(const std::string_view name) {
  size_t value = 0;
  const auto [end, error] =
      std::from_chars(name.data(), name.data() + name.size(), value);
  if (error != std::errc() || end != name.data() + name.size()) {
    return std::nullopt;
  }
  return value;
}

std::string Lowercase(const std::string_view text) {
  std::string lower(text);
  std::ranges::transform(lower, lower.begin(), [](char c) {
    return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  });
  return lower;
}

wz::WzProperty EtcImage(const std::string_view image) {
  const wz::WzPackage* etc_wz = wz::GameData::Get().package("Etc.wz");
  return etc_wz != nullptr ? etc_wz->root()[image] : wz::WzProperty();
}

// Etc/ForbiddenName.img, read by CCurseProcess::LoadForbiddenName
bool IsForbiddenName(const std::string_view name) {
  const std::string lower = Lowercase(name);
  const wz::WzProperty words = EtcImage("ForbiddenName.img");
  for (uint32_t index = 0; index < words.child_count(); ++index) {
    const std::string_view text = words.child(index).GetString();
    if (!text.empty() && lower.contains(Lowercase(text))) {
      return true;
    }
  }
  return false;
}

// The lists of one MakeCharInfo/<key>/<gender>, by their numeric names
size_t CategoryCount(wz::WzProperty selection) {
  size_t count = 0;
  for (const wz::WzProperty category : selection) {
    if (const std::optional<size_t> index = ParseIndex(category.name())) {
      count = std::max(count, *index + 1);
    }
  }
  return count;
}

// A hair list also allows every colour under its "color" node
bool CategoryAllows(wz::WzProperty selection, const size_t index,
                    const int32_t value) {
  for (const wz::WzProperty entry : selection[std::format("{}", index)]) {
    if (entry.name() == kMakeCharInfoHairColours) {
      for (const wz::WzProperty hair : entry) {
        for (const wz::WzProperty colour : hair) {
          if (colour.GetInt() == value) {
            return true;
          }
        }
      }
    } else if (ParseIndex(entry.name()) && entry.GetInt() == value) {
      return true;
    }
  }
  return false;
}

bool SkinExists(const uint8_t skin) {
  const wz::WzPackage* character_wz =
      wz::GameData::Get().package("Character.wz");
  return character_wz != nullptr &&
         character_wz
             ->root()[std::format("{:08}.img", kSkinBodyItemBase + skin)]
             .valid();
}

bool IsSkinAllowed(const uint8_t skin, std::optional<uint8_t> selected_skin,
                   wz::WzProperty make_char) {
  if (selected_skin) {
    return skin == *selected_skin;
  }
  const wz::WzProperty skins = make_char[kMakeCharInfoInfo]["skin"];
  if (skins.child_count() == 0) {
    return SkinExists(skin);
  }
  for (uint32_t index = 0; index < skins.child_count(); ++index) {
    if (skins.child(index).GetInt("id", kSkinHeadItemBase) -
            kSkinHeadItemBase ==
        skin) {
      return true;
    }
  }
  return false;
}

struct AppliedSelection {
  NewCharacterPlan plan;
  std::optional<uint8_t> skin;
};

std::optional<AppliedSelection> ApplySelection(
    const NewCharacterRequest& request, wz::WzProperty selection,
    const Job job) {
  const std::span<const int32_t> values = request.selected();
  const size_t category_count = CategoryCount(selection);
  if (values.empty() || values.size() > category_count ||
      values.size() + 1 < category_count) {
    return std::nullopt;
  }
  AppliedSelection applied;
  NewCharacterPlan& plan = applied.plan;
  for (size_t index = 0; index < values.size(); ++index) {
    const int32_t value = values[index];
    if (!CategoryAllows(selection, index, value)) {
      return std::nullopt;
    }
    const item::BodyPart part =
        GetBodyPartFromItem(value, static_cast<Gender>(request.gender));
    if (part != item::BodyPart::kNone) {
      if (wz::ItemInfo::Get().GetItem(value) == nullptr) {
        return std::nullopt;
      }
      if (part == item::BodyPart::kFaceAcc && HasDefFaceAcc(JobId(job))) {
        plan.def_face_acc = value;
      } else {
        plan.equips[plan.equip_count++] = {.body_part = part, .item_id = value};
      }
    } else if (value / kItemCategoryDivisor == kHairCategory) {
      plan.hair = value;
    } else if (value / kItemCategoryDivisor == kFaceCategory) {
      plan.face = value;
    } else if (index == kSecondList &&
               RaceIn(request.race, kHairColourInSecondListRaces)) {
      plan.hair =
          value + (kHairColourDivisor * (plan.hair / kHairColourDivisor));
    } else if ((index == kSecondList &&
                RaceIn(request.race, kSkinInSecondListRaces)) ||
               (index == kThirdList &&
                RaceIn(request.race, kSkinInThirdListRaces))) {
      applied.skin = static_cast<uint8_t>(value);
    }
  }
  if (plan.face == 0 || plan.hair == 0) {
    return std::nullopt;
  }
  return applied;
}

void ApplyEquipTemplate(const wz::ItemTemplate& source,
                        item::ItemSlotEquipBase& equip) {
  equip.ruc = static_cast<uint8_t>(source.tuc());
  equip.str = static_cast<int16_t>(source.inc_str());
  equip.dex = static_cast<int16_t>(source.inc_dex());
  equip.int_ = static_cast<int16_t>(source.inc_int());
  equip.luk = static_cast<int16_t>(source.inc_luk());
  equip.max_hp = static_cast<int16_t>(source.inc_mhp());
  equip.max_mp = static_cast<int16_t>(source.inc_mmp());
  equip.pad = static_cast<int16_t>(source.inc_pad());
  equip.mad = static_cast<int16_t>(source.inc_mad());
  equip.pdd = static_cast<int16_t>(source.inc_pdd());
  equip.mdd = static_cast<int16_t>(source.inc_mdd());
  equip.acc = static_cast<int16_t>(source.inc_acc());
  equip.eva = static_cast<int16_t>(source.inc_eva());
  equip.craft = static_cast<int16_t>(source.inc_craft());
  equip.speed = static_cast<int16_t>(source.inc_speed());
  equip.jump = static_cast<int16_t>(source.inc_jump());
}

}  // namespace

bool NewCharacterRequest::Decode(net::InPacket& packet) {
  name = std::string(packet.DecodeStr());
  key_setting_type = static_cast<int32_t>(packet.Decode4());
  event_new_char_job = static_cast<int32_t>(packet.Decode4());
  race = static_cast<int32_t>(packet.Decode4());
  sub_job = static_cast<int16_t>(packet.Decode2());
  gender = packet.Decode1();
  skin = packet.Decode1();
  selection_count = packet.Decode1();
  if (selection_count > kMaxNewCharacterSelections) {
    return false;
  }
  for (int32_t& selection : std::span(selections).first(selection_count)) {
    selection = static_cast<int32_t>(packet.Decode4());
  }
  return !packet.failed();
}

std::string_view NewCharacterErrorName(const NewCharacterError error) {
  switch (error) {
    case NewCharacterError::kInvalidRace:
      return "invalid race";
    case NewCharacterError::kInvalidSubJob:
      return "invalid sub job";
    case NewCharacterError::kInvalidGender:
      return "invalid gender";
    case NewCharacterError::kInvalidSelection:
      return "selection not in MakeCharInfo";
    case NewCharacterError::kInvalidSkin:
      return "invalid skin";
  }
  return "unknown";
}

bool IsValidCharacterName(const std::string_view name) {
  return name.size() >= kMinCharacterNameLength &&
         name.size() <= kMaxCharacterNameLength &&
         std::ranges::all_of(
             name,
             [](char c) {
               return std::isalnum(static_cast<unsigned char>(c)) != 0;
             }) &&
         !IsForbiddenName(name);
}

std::optional<Job> GetBeginnerJobFromRace(const int32_t race) {
  switch (static_cast<Race>(race)) {
    case Race::kShiningStar:
      return Job::kNorpgShiningStar;
    case Race::kResistance:
      return Job::kCitizen;
    case Race::kNormal:
    case Race::kDual:
    case Race::kCannon:
      return Job::kNovice;
    case Race::kCygnus:
      return Job::kNoblesse;
    case Race::kAran:
      return Job::kLegend;
    case Race::kEvan:
      return Job::kEvanJr;
    case Race::kMercedes:
      return Job::kMercedesJr;
    case Race::kDSlayer:
      return Job::kDSlayerJr;
    case Race::kPhantom:
      return Job::kPhantomJr;
    case Race::kMichael:
      return Job::kMichael0;
    case Race::kLuminous:
      return Job::kLuminousJr;
    case Race::kKaiser:
      return Job::kKaiserJr;
    case Race::kAngelicBurster:
      return Job::kABursterJr;
    case Race::kXenon:
      return Job::kResHybridJr;
    case Race::kZero:
      return Job::kZero4;
    case Race::kHidden:
      return Job::kHiddenJr;
    case Race::kJett:
      return Job::kJett;
    case Race::kHayato:
      return Job::kHayatoJr;
    case Race::kKanna:
      return Job::kKannaJr;
    case Race::kBeastTamer:
      return Job::kBeastTamerJr;
  }
  return std::nullopt;
}

item::WeaponType GetWeaponType(const int32_t item_id) {
  const auto type = static_cast<item::WeaponType>(
      (item_id / kItemCategoryDivisor) % kWeaponTypeModulo);
  if (!IsEquipItem(item_id) || !std::ranges::contains(kWeaponTypes, type)) {
    return item::WeaponType::kNone;
  }
  return type;
}

Gender GetGenderFromId(const int32_t item_id) {
  const auto category =
      static_cast<item::EquipCategory>(item_id / kItemCategoryDivisor);
  if ((!IsEquipItem(item_id) &&
       item_id / kItemCategoryDivisor != kGenderedNonEquipCategory) ||
      category == item::EquipCategory::kEmblem ||
      category == item::EquipCategory::kBits) {
    return Gender::kNone;
  }
  const auto gender =
      static_cast<Gender>((item_id / kItemGenderDivisor) % kItemGenderModulo);
  return gender == Gender::kMale || gender == Gender::kFemale ? gender
                                                              : Gender::kNone;
}

item::BodyPart GetBodyPartFromItem(const int32_t item_id, const Gender gender) {
  using item::BodyPart;
  using item::EquipCategory;
  const Gender item_gender = GetGenderFromId(item_id);
  if (gender != Gender::kNone && item_gender != Gender::kNone &&
      item_gender != gender) {
    return BodyPart::kNone;
  }
  switch (static_cast<EquipCategory>(item_id / kItemCategoryDivisor)) {
    case EquipCategory::kCap:
      return BodyPart::kCap;
    case EquipCategory::kFaceAccessory:
      return BodyPart::kFaceAcc;
    case EquipCategory::kEyeAccessory:
      return BodyPart::kEyeAcc;
    case EquipCategory::kEarrings:
      return BodyPart::kEarAcc;
    case EquipCategory::kCoat:
    case EquipCategory::kLongcoat:
      return BodyPart::kClothes;
    case EquipCategory::kPants:
      return BodyPart::kPants;
    case EquipCategory::kShoes:
      return BodyPart::kShoes;
    case EquipCategory::kGlove:
      return BodyPart::kGloves;
    case EquipCategory::kShield:
    case EquipCategory::kKatara:
    case EquipCategory::kSecondary:
    case EquipCategory::kZeroSecondary:
      return BodyPart::kShield;
    case EquipCategory::kCape:
      return BodyPart::kCape;
    case EquipCategory::kRing:
      return BodyPart::kRing1;
    case EquipCategory::kPendant:
      return BodyPart::kPendant;
    case EquipCategory::kBelt:
      return BodyPart::kBelt;
    case EquipCategory::kMedal:
      return BodyPart::kMedal;
    case EquipCategory::kShoulder:
      return BodyPart::kShoulder;
    case EquipCategory::kPocket:
      return BodyPart::kPocket;
    case EquipCategory::kMonsterBook:
      return BodyPart::kMonsterBook;
    case EquipCategory::kBadge:
      return BodyPart::kBadge;
    case EquipCategory::kEmblem:
      return BodyPart::kEmblem;
    case EquipCategory::kTotem:
      return BodyPart::kTotem;
    case EquipCategory::kMechanicEngine:
      return BodyPart::kMechanicEngine;
    case EquipCategory::kMechanicArm:
      return BodyPart::kMechanicArm;
    case EquipCategory::kMechanicLeg:
      return BodyPart::kMechanicLeg;
    case EquipCategory::kMechanicFrame:
      return BodyPart::kMechanicFrame;
    case EquipCategory::kMechanicTransister:
      return BodyPart::kMechanicTransister;
    case EquipCategory::kAndroid:
      return BodyPart::kAndroid;
    case EquipCategory::kMachineHeart:
      return BodyPart::kMachineHeart;
    case EquipCategory::kBits:
      return BodyPart::kBits;
    case EquipCategory::kPetEquip:
      return BodyPart::kPetWear;
    case EquipCategory::kMonsterBattleCap:
      return BodyPart::kMonsterBattleCap;
    case EquipCategory::kMonsterBattleClothes:
      return BodyPart::kMonsterBattleClothes;
    case EquipCategory::kMonsterBattleGloves:
      return BodyPart::kMonsterBattleGloves;
    case EquipCategory::kMonsterBattleShoes:
      return BodyPart::kMonsterBattleShoes;
    case EquipCategory::kMonsterBattleCape:
      return BodyPart::kMonsterBattleCape;
    case EquipCategory::kMonsterBattleWeapon:
      return BodyPart::kMonsterBattleWeapon;
    case EquipCategory::kTamingMob:
      return BodyPart::kTamingMob;
    case EquipCategory::kSaddle:
      return BodyPart::kSaddle;
    case EquipCategory::kMobEquip:
      return BodyPart::kMobEquip;
    case EquipCategory::kDragonCap:
      return BodyPart::kDragonCap;
    case EquipCategory::kDragonPendant:
      return BodyPart::kDragonPendant;
    case EquipCategory::kDragonWing:
      return BodyPart::kDragonWing;
    case EquipCategory::kDragonShoes:
      return BodyPart::kDragonShoes;
    default: {
      const int32_t group = item_id / kWeaponCategoryDivisor;
      if (GetWeaponType(item_id) != item::WeaponType::kNone ||
          group == kOneHandedWeaponGroup || group == kTwoHandedWeaponGroup) {
        return BodyPart::kWeapon;
      }
      return BodyPart::kNone;
    }
  }
}

std::expected<NewCharacterPlan, NewCharacterError> ValidateNewCharacter(
    const NewCharacterRequest& request, const uint8_t account_gender) {
  const std::optional<Job> job = GetBeginnerJobFromRace(request.race);
  if (!job) {
    return std::unexpected(NewCharacterError::kInvalidRace);
  }
  if (request.sub_job != SubJobForRace(request.race)) {
    return std::unexpected(NewCharacterError::kInvalidSubJob);
  }
  const wz::WzProperty make_char =
      EtcImage("MakeCharInfo.img")[MakeCharKey(request.race, *job)];
  if (!make_char[kMakeCharInfoInfo].valid()) {
    return std::unexpected(NewCharacterError::kInvalidRace);
  }
  const bool choosable_gender =
      make_char[kMakeCharInfoInfo].GetInt("choosableGender", 0) != 0;
  const auto gender = static_cast<Gender>(request.gender);
  if ((gender != Gender::kMale && gender != Gender::kFemale) ||
      (!choosable_gender && request.gender != account_gender)) {
    return std::unexpected(NewCharacterError::kInvalidGender);
  }
  std::optional<AppliedSelection> applied;
  for (const wz::WzProperty selection : make_char) {
    if (IsSelectionForGender(selection.name(), gender)) {
      applied = ApplySelection(request, selection, *job);
      if (applied) {
        break;
      }
    }
  }
  if (!applied) {
    return std::unexpected(NewCharacterError::kInvalidSelection);
  }
  if (!IsSkinAllowed(request.skin, applied->skin, make_char)) {
    return std::unexpected(NewCharacterError::kInvalidSkin);
  }
  NewCharacterPlan& plan = applied->plan;
  plan.name = request.name;
  plan.key_setting_type = request.key_setting_type;
  plan.job = static_cast<int16_t>(JobId(*job));
  plan.sub_job = request.sub_job;
  plan.gender = request.gender;
  plan.skin = request.skin;
  return std::move(plan);
}

CharacterData MakeNewCharacter(const NewCharacterPlan& plan,
                               const uint32_t account_id,
                               const uint8_t world_id, const int64_t first_sn,
                               const int64_t now_unix_millis) {
  db::Character row;
  row.account_id = account_id;
  row.world_id = world_id;
  row.name.assign(plan.name);
  row.gender = plan.gender;
  row.skin = plan.skin;
  row.face = plan.face;
  row.hair = plan.hair;
  row.job = plan.job;
  row.sub_job = plan.sub_job;
  row.def_face_acc = plan.def_face_acc;
  row.field_id = kNewCharacterFieldId;
  row.created_at = now_unix_millis;
  row.save_seq = kNewCharacterSaveSeq;
  CharacterData data = CharacterData::FromRows(row, {}, {}, {}, {}, 0);
  inventory::Inventory& equipped =
      data.mutable_inventory(inventory::InventoryType::kEquip);
  int64_t sn = first_sn;
  for (const NewCharacterEquip& equip :
       std::span(plan.equips).first(plan.equip_count)) {
    const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(equip.item_id);
    if (source == nullptr) {
      continue;
    }
    item::ItemSlotEquip slot;
    slot.base.item_id = equip.item_id;
    slot.sn = sn;
    ApplyEquipTemplate(*source, slot.item);
    equipped.Put({.position = static_cast<int16_t>(
                      -static_cast<int16_t>(equip.body_part)),
                  .sn = sn,
                  .item = slot});
    ++sn;
  }
  return data;
}

}  // namespace lonems::game::character
