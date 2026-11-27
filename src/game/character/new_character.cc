#include "game/character/new_character.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "db/character_rows.h"
#include "game/character/character_data.h"
#include "game/character/cosmetic/cosmetic.h"
#include "game/character/level.h"
#include "game/constants/character/story_quest_constants.h"
#include "game/constants/job/a_burster_constants.h"
#include "game/constants/job/beast_tamer_constants.h"
#include "game/constants/job/demon_constants.h"
#include "game/constants/job/evan_constants.h"
#include "game/constants/job/hayato_constants.h"
#include "game/constants/job/kanna_constants.h"
#include "game/constants/job/luminous_constants.h"
#include "game/constants/job/mercedes_constants.h"
#include "game/constants/job/phantom_constants.h"
#include "game/constants/job/shade_constants.h"
#include "game/constants/job/xenon_constants.h"
#include "game/constants/job/zero_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/constants/social/friend_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/skill/zero/zero.h"
#include "net/packet.h"
#include "util/ascii.h"
#include "util/fixed_string.h"
#include "util/numeric.h"
#include "wz/game_data.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::character {

namespace {

// CUINewCharRaceSelect_Ex::SelectRaceButton 0xA1CB20: sub jobs -> CLogin+1184
constexpr int16_t kSubJobDualBlade = 1;
constexpr int16_t kSubJobCannoneer = 2;
constexpr int16_t kSubJobJett = 10;
constexpr int16_t kSubJobNone = 0;

// CLogin::LoadNewCharInfo 0x9D6420: race 8 MakeCharInfo/000_1, else job %03d
constexpr std::string_view kDualBladeMakeCharKey = "000_1";
constexpr std::string_view kMaleSelection = "male";
constexpr std::string_view kFemaleSelection = "female";

// CLogin::GetSelectedAL 0x9CE030: a small list 2 value is a skin for these
constexpr std::array<job::Race, 12> kSkinInSecondListRaces = {
    job::Race::kResistance, job::Race::kNormal,         job::Race::kCygnus,
    job::Race::kPhantom,    job::Race::kDual,           job::Race::kLuminous,
    job::Race::kKaiser,     job::Race::kAngelicBurster, job::Race::kCannon,
    job::Race::kZero,       job::Race::kHidden,         job::Race::kBeastTamer};

// ...and a hair colour (hair = value + 10 * (hair / 10)) for these
constexpr std::array<job::Race, 4> kHairColourInSecondListRaces = {
    job::Race::kMichael, job::Race::kXenon, job::Race::kHayato,
    job::Race::kKanna};

// CLogin::GetSelectedAL 0x9CE030: a small list 3 value is a skin for these
constexpr std::array<job::Race, 8> kSkinInThirdListRaces = {
    job::Race::kResistance, job::Race::kNormal,  job::Race::kAran,
    job::Race::kEvan,       job::Race::kMichael, job::Race::kXenon,
    job::Race::kHayato,     job::Race::kKanna};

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
// kWeaponTypes as a flag per id / 10000 % 100, so the check is one load
constexpr std::array<bool, kWeaponTypeModulo> kIsWeaponType = [] {
  std::array<bool, kWeaponTypeModulo> out{};
  for (const item::WeaponType type : kWeaponTypes) {
    out[std::to_underlying(type)] = true;
  }
  return out;
}();
constexpr int32_t kWeaponCategoryDivisor = 100000;
constexpr int32_t kOneHandedWeaponGroup = 16;
constexpr int32_t kTwoHandedWeaponGroup = 17;
// get_gender_from_id 0x581F00: items 254xxxx are gendered like equips, and
// 119xxxx / 168xxxx never are
constexpr int32_t kGenderedNonEquipCategory = 254;
constexpr int32_t kItemGenderDivisor = 1000;
constexpr int32_t kItemGenderModulo = 10;

constexpr int32_t kSkinHeadItemBase = 12000;
constexpr std::string_view kMakeCharInfoInfo = "info";
constexpr std::string_view kMakeCharInfoHairColours = "color";
// Henesys for every class whose tutorial has no scripts yet
constexpr uint32_t kNewCharacterFieldId = 100000000;
// Map.wz Strange Space: Darkness, onUserEnter Advanture_tuto00 (quest 32200)
constexpr uint32_t kExplorerStartFieldId = 4000000;
// Quest.wz 32200-32216 subJobFlags 1: only a plain explorer (sub job 0)
constexpr int16_t kPlainExplorerSubJob = 0;
// Map.wz Starting Place, where quest 2600 (sub job 1) opens the line
constexpr uint32_t kDualBladeStartFieldId = 103050900;
// Map.wz Towards Maple Island, where Skipper offers quest 2573 (sub job 2)
constexpr uint32_t kCannoneerStartFieldId = 3000600;
// Map.wz Wounded Soldier's Camp, the Black Road where quest 21000 opens
constexpr uint32_t kAranStartFieldId = 914000000;
// Map.wz Neglected Rocky Mountain, the Citizen hide-and-seek (Resi_tutor10)
constexpr uint32_t kCitizenStartFieldId = 931000000;
// Map.wz Demonslayer Logo, onUserEnter ds_tuto_ill0
constexpr uint32_t kDemonStartFieldId = 931050310;
// Map.wz Great Temple Interior, onUserEnter kaiser_tuto_0_0
constexpr uint32_t kKaiserStartFieldId = 940001000;
// Map.wz Forest of Beginning 1, where Kimu 1102101 starts quest 20820
constexpr uint32_t kCygnusStartFieldId = 130030000;
// Map.wz Scene Change 1, onUserEnter np_tuto_0_0_before (the Hectare prelude)
constexpr uint32_t kJettStartFieldId = 552000060;
// Map.wz Limbert's General Store, where tuto_nineHeart starts quest 20030
constexpr uint32_t kMihileStartFieldId = 913070000;
// sub_9E0F40 0x9E17E8: choosableGender 2 offers only male, 3 only female
constexpr int32_t kMaleOnlyGenderChoice = 2;
constexpr int32_t kFemaleOnlyGenderChoice = 3;
// Skill.wz 1000.img Noblesse skills a new Cygnus Knight holds at creation
constexpr auto kCygnusCreationSkills = std::to_array<skill::SkillId>({
    skill::SkillId::kNoblesseElementalSlash,
    skill::SkillId::kNoblesseElementalShift,
    skill::SkillId::kNoblesseElementalShiftHighJump,
    skill::SkillId::kNoblesseElementalShiftFlashJump,
    skill::SkillId::kNoblesseImperialRecall,
});
constexpr uint64_t kNewCharacterSaveSeq = 1;

uint32_t GetStartFieldId(const NewCharacterPlan& plan) {
  if (plan.job == job::JobId(job::Job::kBeastTamerJr)) {
    return constants::kBeastTamerStartField;
  }
  if (plan.job == job::JobId(job::Job::kLuminousJr)) {
    return constants::kLuminousStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kMercedesJr)) {
    return constants::kMercedesStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kABursterJr)) {
    return constants::kAngelicBusterStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kEvanJr)) {
    return static_cast<uint32_t>(constants::kEvanStartFieldId);
  }
  if (plan.job == job::JobId(job::Job::kLegend)) {
    return kAranStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kCitizen)) {
    return kCitizenStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kDSlayerJr)) {
    return kDemonStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kKaiserJr)) {
    return kKaiserStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kKannaJr)) {
    return constants::kKannaStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kHayatoJr)) {
    return constants::kHayatoStartFieldId;
  }
  if (job::IsZeroJob(plan.job)) {
    return constants::kZeroStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kPhantomJr)) {
    return static_cast<uint32_t>(constants::kPhantomStartFieldId);
  }
  if (plan.job == job::JobId(job::Job::kNoblesse)) {
    return kCygnusStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kJett)) {
    return kJettStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kMichael0)) {
    return kMihileStartFieldId;
  }
  if (plan.job == job::JobId(job::Job::kResHybridJr)) {
    return static_cast<uint32_t>(constants::kXenonStartFieldId);
  }
  if (plan.job == job::JobId(job::Job::kHiddenJr)) {
    return static_cast<uint32_t>(constants::kShadeStartFieldId);
  }
  if (plan.job != job::JobId(job::Job::kNovice)) {
    return kNewCharacterFieldId;
  }
  if (plan.sub_job == kPlainExplorerSubJob) {
    return kExplorerStartFieldId;
  }
  if (plan.sub_job == kSubJobCannoneer) {
    return kCannoneerStartFieldId;
  }
  return plan.sub_job == kSubJobDualBlade ? kDualBladeStartFieldId
                                          : kNewCharacterFieldId;
}

bool RaceIn(const int32_t race, const std::span<const job::Race> races) {
  return std::ranges::contains(
      races, race, [](job::Race r) { return std::to_underlying(r); });
}

bool IsEquipItem(const int32_t item_id) {
  return item_id / kItemTypeDivisor ==
         std::to_underlying(inventory::InventoryType::kEquip);
}

int16_t SubJobForRace(const int32_t race) {
  switch (static_cast<job::Race>(race)) {
    case job::Race::kDual:
      return kSubJobDualBlade;
    case job::Race::kCannon:
      return kSubJobCannoneer;
    case job::Race::kJett:
      return kSubJobJett;
    default:
      return kSubJobNone;
  }
}

std::string MakeCharKey(const int32_t race, const job::Job job) {
  if (static_cast<job::Race>(race) == job::Race::kDual) {
    return std::string(kDualBladeMakeCharKey);
  }
  return std::format("{:03}", job::JobId(job));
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

wz::WzProperty EtcImage(const std::string_view image) {
  const wz::WzPackage* etc_wz = wz::GameData::Get().package("Etc.wz");
  return etc_wz != nullptr ? etc_wz->root()[image] : wz::WzProperty();
}

bool ContainsForbiddenWord(const std::string_view name) {
  const wz::WzProperty words = EtcImage("ForbiddenName.img");
  for (uint32_t index = 0; index < words.child_count(); ++index) {
    const std::string_view word = words.child(index).GetString();
    if (!word.empty() && util::ContainsIgnoreCase(name, word)) {
      return true;
    }
  }
  return false;
}

// The lists of one MakeCharInfo/<key>/<gender>, by their numeric names
size_t CategoryCount(const wz::WzProperty selection) {
  size_t count = 0;
  for (const wz::WzProperty category : selection) {
    if (const std::optional<size_t> index = ParseIndex(category.name())) {
      count = std::max(count, *index + 1);
    }
  }
  return count;
}

// A hair list also allows every colour under its "color" node
bool CategoryAllows(const wz::WzProperty selection, const size_t index,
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
    const job::Job job) {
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
      if (part == item::BodyPart::kFaceAcc &&
          job::HasDefFaceAcc(job::JobId(job))) {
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

// The Type 1 pair in place of MakeCharInfo/10112's tutorial pair
int32_t ZeroStartWeapon(const int32_t item_id) {
  if (item_id == constants::kZeroTutorialAlphaWeapon) {
    return constants::kZeroStartAlphaWeapon;
  }
  if (item_id == constants::kZeroTutorialBetaWeapon) {
    return constants::kZeroStartBetaWeapon;
  }
  return item_id;
}

void SetZeroStartStats(db::Character& row) {
  row.level = constants::kZeroStoryStartLevel;
  row.str = constants::kZeroStartStr;
  row.dex = constants::kZeroStartOtherStat;
  row.int_ = constants::kZeroStartOtherStat;
  row.luk = constants::kZeroStartOtherStat;
  row.hp = constants::kZeroStartHp;
  row.max_hp = constants::kZeroStartHp;
  row.mp = constants::kZeroStartMp;
  row.max_mp = constants::kZeroStartMp;
}

// The level-ups a race that starts above level 1 skips, as IncExp gives them
void LevelToStart(CharacterStat& stat, const int32_t level) {
  const LevelUpGain gain = GetLevelUpGain(stat.job);
  while (std::cmp_less(stat.level, level)) {
    ++stat.level;
    stat.ap = static_cast<int16_t>(stat.ap + gain.ap);
    stat.max_hp += gain.max_hp;
    stat.max_mp += gain.max_mp;
    const LevelUpSp sp = GetLevelUpSp(stat.job, stat.sub_job, stat.level);
    static_cast<void>(IncSp(stat, sp.book, sp.sp));
    if (sp.split_book != 0) {
      static_cast<void>(IncSp(stat, sp.split_book, sp.sp));
    }
  }
  stat.hp = stat.max_hp;
  stat.mp = stat.max_mp;
}

// AvatarLook::LoadZeroBeta 0x6BF4B0 defaults, the MakeCharInfo female set
ZeroInfo MakeZeroStartInfo(const uint8_t skin, const CharacterStat& stat) {
  ZeroInfo info;
  info.sub_skin = skin;
  info.sub_hp = stat.max_hp;
  info.sub_max_hp = stat.max_hp;
  info.sub_mp = stat.max_mp;
  info.sub_max_mp = stat.max_mp;
  return info;
}

bool IsZeroBookRoot(const int32_t skill_id) {
  return std::ranges::contains(constants::kZeroSkillBookRoots,
                               skill::GetSkillRoot(skill_id));
}

// The beginner skills, the locked ones of the start level and book masters
void GrantZeroStartSkills(CharacterData& data) {
  const auto grant_max = [&data](const std::span<const int32_t> skills) {
    for (const int32_t skill_id : skills) {
      if (const wz::SkillEntry* entry =
              wz::SkillInfo::Get().GetSkill(skill_id)) {
        data.SetSkillRecord(
            {.skill_id = skill_id, .level = entry->max_level()});
      }
    }
  };
  grant_max(constants::kZeroCreationSkills);
  grant_max(constants::kZeroTeardropSkills);
  for (const constants::ZeroStorySkill story : constants::kZeroStorySkills) {
    data.SetSkillRecord({.skill_id = story.skill_id, .level = story.level});
  }
  for (const skill::ZeroLockedSkill& locked : skill::GetZeroLockedSkills()) {
    if (std::cmp_less_equal(locked.req_level, constants::kZeroStartLevel)) {
      data.SetSkillRecord({.skill_id = locked.skill_id, .level = locked.level});
    }
  }
  for (const wz::SkillEntry& entry : wz::SkillInfo::Get().skills()) {
    if (IsZeroBookRoot(entry.skill_id()) && entry.master_level() > 0 &&
        !entry.invisible() && entry.hyper() == 0 &&
        job::IsSkillNeedMasterLevel(entry.skill_id())) {
      data.SetSkillRecord(
          {.skill_id = entry.skill_id(), .master_level = entry.master_level()});
    }
  }
}

void GrantCygnusCreationSkills(CharacterData& data) {
  for (const skill::SkillId skill_id : kCygnusCreationSkills) {
    if (const wz::SkillEntry* entry =
            wz::SkillInfo::Get().GetSkill(skill::SkillIdValue(skill_id))) {
      data.SetSkillRecord({.skill_id = skill::SkillIdValue(skill_id),
                           .level = entry->max_level()});
    }
  }
}

void GrantXenonCreationSkills(CharacterData& data) {
  for (const int32_t skill_id : constants::kXenonCreationSkills) {
    if (const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(skill_id)) {
      data.SetSkillRecord({.skill_id = skill_id, .level = entry->max_level()});
    }
  }
}

// The 6500 advancement at level 1, then the level-ups to the start level
void StartAngelicBuster(CharacterData& data) {
  CharacterStat& stat = data.mutable_character_stat();
  const int32_t old_job = stat.job;
  stat.job = constants::kAngelicBusterStartJob;
  const JobAdvanceGrants grants =
      GetJobAdvanceGrants(old_job, stat.job, stat.sub_job, stat.level);
  for (const JobAdvanceGrant& grant : grants.view()) {
    if (grant.sp > 0) {
      static_cast<void>(IncSp(stat, grant.book, grant.sp));
    }
    stat.ap = static_cast<int16_t>(stat.ap + grant.ap);
  }
  LevelToStart(stat, constants::kAngelicBusterStartLevel);
  for (const skill::SkillId skill_id :
       constants::kAngelicBusterCreationSkills) {
    data.SetSkillRecord(
        {.skill_id = skill::SkillIdValue(skill_id), .level = 1});
  }
}

void CompleteStoryQuests(CharacterData& data,
                         const std::span<const constants::QuestIdRange> ranges,
                         const int64_t now_unix_millis) {
  for (const constants::QuestIdRange range : ranges) {
    for (uint32_t quest = range.first; quest <= range.last; ++quest) {
      data.SetQuestComplete(static_cast<uint16_t>(quest), now_unix_millis);
    }
  }
}

[[nodiscard]] std::span<const constants::QuestIdRange> RanmaruStoryQuests(
    const int32_t job) {
  if (job::IsHayatoJob(job)) {
    return constants::kRanmaruStoryQuestsHayato;
  }
  if (job::IsKannaJob(job)) {
    return constants::kRanmaruStoryQuestsKanna;
  }
  return constants::kRanmaruStoryQuestsOthers;
}

void UnlockBossStories(CharacterData& data, const int32_t job,
                       const int64_t now_unix_millis) {
  CompleteStoryQuests(data, constants::kRootAbyssStoryQuests, now_unix_millis);
  CompleteStoryQuests(data, constants::kGolluxStoryQuests, now_unix_millis);
  CompleteStoryQuests(data, RanmaruStoryQuests(job), now_unix_millis);
  CompleteStoryQuests(data, constants::kPrincessNoStoryQuests,
                      now_unix_millis);
}

void MarkZeroStoryDone(CharacterData& data, const int64_t now_unix_millis) {
  CompleteStoryQuests(data, constants::kZeroStoryQuests, now_unix_millis);
  for (const std::string_view key : constants::kZeroHiddenMapKeys) {
    static_cast<void>(data.SetQuestEx(constants::kZeroHiddenMapQuestEx, key,
                                      constants::kZeroHiddenMapOpen));
  }
}

// The chosen ear cap and tail cape name their 0501 look in effectItemID
void SeedBeastTamerEarTail(CharacterData& data, const NewCharacterPlan& plan) {
  for (const NewCharacterEquip& equip :
       std::span(plan.equips).first(plan.equip_count)) {
    const bool ear = equip.body_part == item::BodyPart::kCap;
    if (!ear && equip.body_part != item::BodyPart::kCape) {
      continue;
    }
    const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(equip.item_id);
    if (source == nullptr) {
      continue;
    }
    const std::string_view look = source->effect_item_id();
    const std::optional<int32_t> look_id = util::ParseInt32(look);
    if (!look_id || *look_id <= 0) {
      continue;
    }
    static_cast<void>(data.SetQuestEx(
        kBeastTamerLookQuestId,
        ear ? kBeastTamerEarIdKey : kBeastTamerTailIdKey, look));
    static_cast<void>(data.SetQuestEx(
        kBeastTamerLookQuestId, ear ? kBeastTamerEarKey : kBeastTamerTailKey,
        kBeastTamerPartShown));
  }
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

bool IsForbiddenName(const std::string_view name) {
  return ContainsForbiddenWord(name);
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

std::optional<job::Job> GetBeginnerJobFromRace(const int32_t race) {
  switch (static_cast<job::Race>(race)) {
    case job::Race::kShiningStar:
      return job::Job::kNorpgShiningStar;
    case job::Race::kResistance:
      return job::Job::kCitizen;
    case job::Race::kNormal:
    case job::Race::kDual:
    case job::Race::kCannon:
      return job::Job::kNovice;
    case job::Race::kCygnus:
      return job::Job::kNoblesse;
    case job::Race::kAran:
      return job::Job::kLegend;
    case job::Race::kEvan:
      return job::Job::kEvanJr;
    case job::Race::kMercedes:
      return job::Job::kMercedesJr;
    case job::Race::kDSlayer:
      return job::Job::kDSlayerJr;
    case job::Race::kPhantom:
      return job::Job::kPhantomJr;
    case job::Race::kMichael:
      return job::Job::kMichael0;
    case job::Race::kLuminous:
      return job::Job::kLuminousJr;
    case job::Race::kKaiser:
      return job::Job::kKaiserJr;
    case job::Race::kAngelicBurster:
      return job::Job::kABursterJr;
    case job::Race::kXenon:
      return job::Job::kResHybridJr;
    case job::Race::kZero:
      return job::Job::kZero4;
    case job::Race::kHidden:
      return job::Job::kHiddenJr;
    case job::Race::kJett:
      return job::Job::kJett;
    case job::Race::kHayato:
      return job::Job::kHayatoJr;
    case job::Race::kKanna:
      return job::Job::kKannaJr;
    case job::Race::kBeastTamer:
      return job::Job::kBeastTamerJr;
  }
  return std::nullopt;
}

item::WeaponType GetWeaponType(const int32_t item_id) {
  const int32_t type_id = (item_id / kItemCategoryDivisor) % kWeaponTypeModulo;
  if (!IsEquipItem(item_id) || !kIsWeaponType[static_cast<size_t>(type_id)]) {
    return item::WeaponType::kNone;
  }
  return static_cast<item::WeaponType>(type_id);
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
  const std::optional<job::Job> job = GetBeginnerJobFromRace(request.race);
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
  const int32_t gender_choice =
      make_char[kMakeCharInfoInfo].GetInt("choosableGender", 0);
  const auto gender = static_cast<Gender>(request.gender);
  if ((gender != Gender::kMale && gender != Gender::kFemale) ||
      (gender_choice == 0 && request.gender != account_gender) ||
      (gender_choice == kMaleOnlyGenderChoice && gender != Gender::kMale) ||
      (gender_choice == kFemaleOnlyGenderChoice && gender != Gender::kFemale)) {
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
  plan.job = static_cast<int16_t>(job::JobId(*job));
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
  const bool beast_tamer = plan.job == job::JobId(job::Job::kBeastTamerJr);
  // A v162.4 Beast Tamer is created as 11212, never as the race's 11000
  row.job = beast_tamer ? constants::kBeastTamerStartJob : plan.job;
  row.sub_job = plan.sub_job;
  row.def_face_acc = plan.def_face_acc;
  row.field_id = GetStartFieldId(plan);
  row.created_at = now_unix_millis;
  if (job::IsDSlayerJob(plan.job)) {
    row.mp = constants::kDemonSlayerBaseMaxFury;
    row.max_mp = constants::kDemonSlayerBaseMaxFury;
  }
  if (job::IsKannaJob(plan.job)) {
    row.mp = constants::kKannaMaxMana;
    row.max_mp = constants::kKannaMaxMana;
  }
  const bool zero = job::IsZeroJob(plan.job);
  if (zero) {
    SetZeroStartStats(row);
  }
  row.save_seq = kNewCharacterSaveSeq;
  row.pvp_mode_level = constants::kPvpModeLevel;
  CharacterData data = CharacterData::FromRows(row, {}, {}, {}, {}, 0);
  data.mutable_ex().friend_max = constants::kDefaultFriendMax;
  UnlockBossStories(data, plan.job, now_unix_millis);
  if (job::IsKannaJob(plan.job)) {
    data.SetQuestComplete(constants::kKannaMarkerQuest, now_unix_millis);
  }
  if (plan.job == job::JobId(job::Job::kHayatoJr)) {
    data.SetQuestComplete(constants::kHayatoMarkerQuest, now_unix_millis);
  }
  if (zero) {
    LevelToStart(data.mutable_character_stat(), constants::kZeroStartLevel);
    data.set_zero_info(MakeZeroStartInfo(plan.skin, data.character_stat()));
    GrantZeroStartSkills(data);
    MarkZeroStoryDone(data, now_unix_millis);
  }
  if (plan.job == job::JobId(job::Job::kNoblesse)) {
    GrantCygnusCreationSkills(data);
  }
  const bool angelic_buster = plan.job == job::JobId(job::Job::kABursterJr);
  if (angelic_buster) {
    StartAngelicBuster(data);
  }
  const bool xenon = plan.job == job::JobId(job::Job::kResHybridJr);
  if (xenon) {
    GrantXenonCreationSkills(data);
  }
  if (plan.job == job::JobId(job::Job::kMercedesJr)) {
    for (const skill::SkillId id : constants::kMercedesCreationSkills) {
      data.SetSkillRecord({.skill_id = skill::SkillIdValue(id), .level = 1});
    }
  }
  if (beast_tamer) {
    for (const skill::SkillId id : constants::kBeastTamerCreationSkills) {
      data.SetSkillRecord({.skill_id = skill::SkillIdValue(id), .level = 1});
    }
    SeedBeastTamerEarTail(data, plan);
  }
  if (const int32_t original = skill::GetMissingOriginalLinkedSkill(data);
      original != 0) {
    data.SetSkillRecord(
        {.skill_id = original, .level = constants::kLinkedOriginalSkillLevel});
  }
  inventory::Inventory& equipped =
      data.mutable_inventory(inventory::InventoryType::kEquip);
  int64_t sn = first_sn;
  for (const NewCharacterEquip& equip :
       std::span(plan.equips).first(plan.equip_count)) {
    const int32_t item_id =
        zero ? ZeroStartWeapon(equip.item_id) : equip.item_id;
    const wz::ItemTemplate* source = wz::ItemInfo::Get().GetItem(item_id);
    if (source == nullptr) {
      continue;
    }
    equipped.Put(
        {.position = static_cast<int16_t>(-std::to_underlying(equip.body_part)),
         .sn = sn,
         .item = item::MakeItem(*source, item_id, 1, sn, 0)});
    ++sn;
  }
  if (angelic_buster) {
    if (const wz::ItemTemplate* ring =
            wz::ItemInfo::Get().GetItem(constants::kAngelicBusterStartRing)) {
      equipped.Put({.position = -std::to_underlying(item::BodyPart::kShield),
                    .sn = sn,
                    .item = item::MakeItem(
                        *ring, constants::kAngelicBusterStartRing, 1, sn, 0)});
      ++sn;
    }
  }
  if (xenon) {
    if (const wz::ItemTemplate* controller =
            wz::ItemInfo::Get().GetItem(constants::kXenonCreationController)) {
      equipped.Put(
          {.position = -std::to_underlying(item::BodyPart::kShield),
           .sn = sn,
           .item = item::MakeItem(
               *controller, constants::kXenonCreationController, 1, sn, 0)});
      ++sn;
    }
  }
  if (plan.job == job::JobId(job::Job::kMercedesJr)) {
    const wz::ItemTemplate* source =
        wz::ItemInfo::Get().GetItem(constants::kMagicArrows);
    if (source != nullptr) {
      equipped.Put(
          {.position = -std::to_underlying(item::BodyPart::kShield),
           .sn = sn,
           .item = item::MakeItem(*source, constants::kMagicArrows, 1, sn, 0)});
    }
  }
  return data;
}

}  // namespace lonems::game::character
