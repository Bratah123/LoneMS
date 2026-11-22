#include "game/inventory/inventory.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/character/new_character.h"
#include "game/evolving/evolving_system.h"
#include "game/inventory/bag.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "wz/item_info.h"

namespace lonems::game::inventory {

const InventoryItem* Inventory::Find(const int16_t position) const {
  const std::optional<size_t> index = IndexOf(position);
  return index ? &items_[*index] : nullptr;
}

void Inventory::set_slot_count(const uint8_t slot_count) {
  slot_count_ = slot_count;
  bag_.assign(size_t{slot_count} + 1, kEmptySlot);
  sparse_.clear();
  for (size_t index = 0; index < items_.size(); ++index) {
    Link(items_[index].position, index);
  }
}

void Inventory::Put(InventoryItem item) {
  if (const std::optional<size_t> index = IndexOf(item.position)) {
    items_[*index] = std::move(item);
    return;
  }
  const int16_t position = item.position;
  items_.push_back(std::move(item));
  Link(position, items_.size() - 1);
}

int32_t Inventory::held(const int16_t position) const {
  for (const HeldSlot& slot : held_) {
    if (slot.position == position) {
      return slot.count;
    }
  }
  return 0;
}

void Inventory::Hold(const int16_t position, const int32_t count) {
  for (HeldSlot& slot : held_) {
    if (slot.position == position) {
      slot.count = count;
      return;
    }
  }
  held_.push_back({.position = position, .count = count});
}

void Inventory::Release(const int16_t position) {
  std::erase_if(held_, [position](const HeldSlot& slot) {
    return slot.position == position;
  });
}

bool Inventory::Remove(const int16_t position) {
  const std::optional<size_t> index = IndexOf(position);
  if (!index) {
    return false;
  }
  Release(position);
  Unlink(position);
  const size_t last = items_.size() - 1;
  if (*index != last) {
    items_[*index] = std::move(items_[last]);
    Link(items_[*index].position, *index);
  }
  items_.pop_back();
  return true;
}

std::optional<size_t> Inventory::IndexOf(const int16_t position) const {
  if (InBag(position)) {
    const uint16_t slot = bag_[static_cast<size_t>(position)];
    return slot != kEmptySlot ? std::optional<size_t>(slot - 1) : std::nullopt;
  }
  const auto found =
      std::ranges::lower_bound(sparse_, position, {}, &SparseSlot::position);
  return found != sparse_.end() && found->position == position
             ? std::optional<size_t>(found->index)
             : std::nullopt;
}

void Inventory::Link(const int16_t position, const size_t index) {
  if (InBag(position)) {
    bag_[static_cast<size_t>(position)] = static_cast<uint16_t>(index + 1);
    return;
  }
  const auto found =
      std::ranges::lower_bound(sparse_, position, {}, &SparseSlot::position);
  if (found != sparse_.end() && found->position == position) {
    found->index = static_cast<uint16_t>(index);
    return;
  }
  sparse_.insert(found,
                 {.position = position, .index = static_cast<uint16_t>(index)});
}

void Inventory::Unlink(const int16_t position) {
  if (InBag(position)) {
    bag_[static_cast<size_t>(position)] = kEmptySlot;
    return;
  }
  const auto found =
      std::ranges::lower_bound(sparse_, position, {}, &SparseSlot::position);
  if (found != sparse_.end() && found->position == position) {
    sparse_.erase(found);
  }
}

namespace {

int32_t Number(const item::ItemSlot& item) {
  const auto* bundle = std::get_if<item::ItemSlotBundle>(&item);
  return bundle != nullptr ? bundle->number : 1;
}

}  // namespace

int32_t GetItemCount(const character::CharacterData& character,
                     const int32_t item_id) {
  if (evolving::IsCoreItem(item_id)) {
    return evolving::CoreCount(character.records().cores, item_id);
  }
  const std::optional<InventoryType> tab = item::GetInventoryType(item_id);
  if (!tab) {
    return 0;
  }
  int32_t count = 0;
  character.inventory(*tab).ForEachItem([&](const InventoryItem& slot) {
    if (item::Base(slot.item).item_id == item_id) {
      count += Number(slot.item);
    }
  });
  return count;
}

bool IsItemWorn(const character::CharacterData& character,
                const int32_t item_id) {
  bool worn = false;
  character.inventory(InventoryType::kEquip)
      .ForEachItem([&](const InventoryItem& slot) {
        worn = worn ||
               (slot.position < 0 && item::Base(slot.item).item_id == item_id);
      });
  return worn;
}

int32_t GetSlotItemCount(const character::CharacterData& character,
                         const int32_t item_id) {
  if (evolving::IsCoreItem(item_id)) {
    return evolving::CoreCount(character.records().cores, item_id);
  }
  const std::optional<InventoryType> tab = item::GetInventoryType(item_id);
  if (!tab) {
    return 0;
  }
  const Inventory& inventory = character.inventory(*tab);
  int32_t count = 0;
  const auto add = [&](const int16_t position) {
    const InventoryItem* slot = inventory.Find(position);
    if (slot != nullptr && item::Base(slot->item).item_id == item_id) {
      count += Number(slot->item);
    }
  };
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    add(position);
  }
  for (uint8_t bag = 0; bag < GetMaxBagIndex(*tab); ++bag) {
    for (int16_t slot = 0; slot < kBagSlotCount; ++slot) {
      add(BagItemPosition(bag, slot));
    }
  }
  return count;
}

int32_t GetEmptySlotCount(const Inventory& inventory) {
  int32_t empty = 0;
  for (int16_t position = 1;
       std::cmp_less_equal(position, inventory.slot_count()); ++position) {
    empty += inventory.Find(position) == nullptr ? 1 : 0;
  }
  return empty;
}

namespace {

using item::BodyPart;
using item::EquipCategory;
using item::WeaponType;

// is_correct_bodypart: items without a weapon type that still go to part 11
constexpr int32_t kWeaponlessGroupA = 16;
constexpr int32_t kWeaponlessGroupB = 17;
constexpr int32_t kItemGroupDivisor100k = 100'000;

// get_job_category 0x5807A0: job % 1000 / 100, with Evan 27xx and Xenon 36xx
constexpr int32_t kEvanBranch = 27;
constexpr int32_t kXenonBranch = 36;
constexpr int32_t kEvanCategory = 2;
constexpr int32_t kXenonCategory = 4;
// IsAbleToEquipStat 0x98B1F0: GM (9) and Super GM (8) categories skip checks
constexpr int32_t kGmCategory = 9;
constexpr int32_t kSuperGmCategory = 8;
// IsAbleToEquipStat: Xenon also counts as a thief (bit 16)
constexpr int32_t kXenonExtraMask = 16;
// IsAbleToEquipStat: reqJob -1 means beginners only
constexpr int32_t kBeginnerOnlyReqJob = -1;
// IsAbleToEquipStat: reqJob2 99 lets a Kanna (is_kanna_job) wear it
constexpr int32_t kKannaReqJob2 = 99;
// IsAbleToEquip: a reqJob2 99 item fits a Kanna only at NonBP 5200
constexpr int32_t kKannaEquipPosition = 5200;
// IsAbleToEquip: the GM job passes the sub weapon and katara checks
constexpr int32_t kGmJob = 900;
// IsAbleToEquipSubWeapon 0x922250 groups 1350000 + offset
constexpr int32_t kSecondaryBase = 1'350'000;
constexpr int32_t kSecondaryCategory = 135;
constexpr int32_t kShieldCategory = 109;
constexpr int32_t kZeroSubWeaponCategory = 156;
constexpr int32_t kZeroWeaponCategory = 157;
// IsAbleToEquipSubWeapon: a Mihile wears only 1098xxx, a Demon only 1099xxx
constexpr int32_t kMihileShieldGroup = 1098;
constexpr int32_t kDemonShieldGroup = 1099;
// is_hybrid_secondary: 13530xx is the Xenon controller
constexpr int32_t kXenonSecondaryGroup = 13530;

using job::IsDualJobBorn;
using job::IsJobBranch;
using job::IsJobLine;
using job::IsJobRace;
using job::Job;
using job::JobId;

bool OneOf(const int16_t part, const std::initializer_list<BodyPart> parts) {
  return std::ranges::contains(parts, static_cast<BodyPart>(part));
}

bool Is(const int16_t part, const BodyPart body_part) {
  return static_cast<BodyPart>(part) == body_part;
}

int32_t GetJobCategory(const int32_t job) {
  if (job / 100 == kXenonBranch) {
    return kXenonCategory;
  }
  return job / 100 == kEvanBranch ? kEvanCategory : job % 1000 / 100;
}

bool IsJob(const int32_t job, const Job value) { return job == JobId(value); }

// is_res_hybrid_job 0x63DAC0
bool IsResHybridJob(const int32_t job) {
  return IsJobBranch(job, Job::kResHybrid) || IsJob(job, Job::kResHybridJr);
}

// is_davenger_job 0x471810
bool IsDavengerJob(const int32_t job) {
  return IsJob(job, Job::kDAvenger) || IsJob(job, Job::kDAvenger2) ||
         IsJob(job, Job::kDAvenger3) || IsJob(job, Job::kDAvenger4);
}

// is_dslayer_job 0x5B14C0
bool IsDSlayerJob(const int32_t job) {
  return IsJob(job, Job::kDSlayer) || IsJob(job, Job::kDSlayer2) ||
         IsJob(job, Job::kDSlayer3) || IsJob(job, Job::kDSlayer4) ||
         IsJob(job, Job::kDSlayerJr);
}

// The is_<job>_job predicates of the form job / 100 == branch || job == jr
bool IsBranchOrJr(const int32_t job, const Job branch, const Job jr) {
  return IsJobBranch(job, branch) || IsJob(job, jr);
}

// is_kanna_job 0x5B15E0
bool IsKannaJob(const int32_t job) {
  return IsBranchOrJr(job, Job::kKanna, Job::kKannaJr);
}

// Job_IsJett 0x5B15B0
bool IsJettJob(const int32_t job) {
  return IsJobLine(job, Job::kJett2) || IsJob(job, Job::kJett);
}

// is_<third job>_job 0x63D910 ...: the three advancements of one line
bool IsLineJob(const int32_t job, const Job first) {
  return job >= JobId(first) && job <= JobId(first) + 2;
}

// get_job_mask 0x709AF0
int32_t GetJobMask(const int32_t job) {
  const int32_t category = GetJobCategory(job);
  int32_t mask = category != 0 ? 1 << (category - 1) : 0;
  if (IsResHybridJob(job)) {
    mask += kXenonExtraMask;
  }
  return mask;
}

// The reqJob / reqRace rule IsAbleToEquipStat 0x98B1F0 ends with
bool IsJobAllowed(const int32_t job, const wz::EquipItem& item) {
  const int32_t mask = GetJobMask(job);
  const int32_t race = job % 10000 / 1000;
  const int32_t race_bit = race != 0 ? 1 << (race - 1) : 0;
  const int32_t req_job = item.req_job;
  const int32_t req_race = item.req_race;
  return req_job == 0 || (req_job == kBeginnerOnlyReqJob && mask == 0) ||
         (req_race == 0 && req_job > 0 && (req_job & mask) != 0) ||
         (req_race > 0 && (req_race & race_bit) != 0 && req_job > 0 &&
          (req_job & mask) != 0);
}

}  // namespace

bool IsMatchedItemIdGender(const int32_t item_id,
                           const character::Gender gender) {
  const auto category = static_cast<EquipCategory>(item::ItemSubType(item_id));
  if (category == EquipCategory::kEmblem || category == EquipCategory::kBits) {
    return true;
  }
  const character::Gender item_gender = character::GetGenderFromId(item_id);
  return gender == character::Gender::kNone ||
         item_gender == character::Gender::kNone || item_gender == gender;
}

namespace {

// CItemInfo::IsAbleToEquipStat 0x98B1F0. reqGrade (EQUIPITEM+160) is not
// typed: no v162.4 item sets it
bool IsAbleToEquipStat(const wz::EquipItem& item,
                       const item::ItemSlotEquip& equip,
                       const EquipCheck& check) {
  const int32_t category = GetJobCategory(check.job);
  if (category == kGmCategory || category == kSuperGmCategory) {
    return true;
  }
  const int32_t req_level =
      item.req_level + equip.item.inc_req - equip.item.reduce_req;
  const int32_t req_job2 = item.req_job2;
  return IsMatchedItemIdGender(item.item_id, check.gender) &&
         check.level >= req_level && check.str >= item.req_str &&
         check.dex >= item.req_dex && check.int_ >= item.req_int &&
         check.luk >= item.req_luk &&
         (item.req_pop == 0 || check.pop >= item.req_pop) &&
         (req_job2 == check.job / 100 || req_job2 == 0 ||
          (req_job2 == kKannaReqJob2 && IsKannaJob(check.job))) &&
         IsJobAllowed(check.job, item);
}

// is_orb 0x560A00, is_dragon_soul 0x560A40 and the other 1350000 + offset
// groups: [first, end)
bool IsSecondaryInRange(const int32_t item_id, const int32_t first,
                        const int32_t end) {
  const int32_t offset = item_id - kSecondaryBase;
  return item_id / 10000 == kSecondaryCategory && offset >= first &&
         offset < end;
}

struct JobSecondary {
  int32_t group = 0;
  bool (*fits)(int32_t job) = nullptr;
};

// is_hero_medal 0x560B40 to is_cygnus_gem 0x560E70: item id / 10 groups
constexpr std::array<JobSecondary, 18> kJobSecondaries = {{
    {.group = 135220,
     .fits = [](const int32_t job) { return IsLineJob(job, Job::kFighter); }},
    {.group = 135221,
     .fits = [](const int32_t job) { return IsLineJob(job, Job::kPage); }},
    {.group = 135222,
     .fits = [](const int32_t job) { return IsLineJob(job, Job::kSpearman); }},
    {.group = 135223,
     .fits =
         [](const int32_t job) {
           return IsLineJob(job, Job::kWizardFirePoison);
         }},
    {.group = 135224,
     .fits =
         [](const int32_t job) {
           return IsLineJob(job, Job::kWizardThunderCold);
         }},
    {.group = 135225,
     .fits = [](const int32_t job) { return IsLineJob(job, Job::kCleric); }},
    {.group = 135226,
     .fits = [](const int32_t job) { return IsLineJob(job, Job::kHunter); }},
    {.group = 135227,
     .fits =
         [](const int32_t job) { return IsLineJob(job, Job::kCrossbowman); }},
    {.group = 135228,
     .fits = [](const int32_t job) { return IsLineJob(job, Job::kThief); }},
    {.group = 135229,
     .fits = [](const int32_t job) { return IsLineJob(job, Job::kAssassin); }},
    {.group = 135290,
     .fits = [](const int32_t job) { return IsLineJob(job, Job::kInfighter); }},
    {.group = 135291,
     .fits =
         [](const int32_t job) { return IsLineJob(job, Job::kGunslinger); }},
    {.group = 135292,
     .fits =
         [](const int32_t job) {
           return IsJobLine(job, Job::kCannonShooter2) ||
                  IsJob(job, Job::kCannonShooter);
         }},
    {.group = 135293,
     .fits =
         [](const int32_t job) {
           return IsBranchOrJr(job, Job::kAran, Job::kLegend) ||
                  job::IsBeginnerJob(job);
         }},
    {.group = 135294,
     .fits =
         [](const int32_t job) {
           return IsBranchOrJr(job, Job::kEvan, Job::kEvanJr) ||
                  job::IsBeginnerJob(job);
         }},
    {.group = 135295,
     .fits = [](const int32_t job) { return IsJobBranch(job, Job::kBMage); }},
    {.group = 135296,
     .fits =
         [](const int32_t job) { return IsJobBranch(job, Job::kWildHunter); }},
    {.group = 135297,
     .fits =
         [](const int32_t job) {
           return IsJobRace(job, job::JobRace::kCygnus) ||
                  job::IsBeginnerJob(job);
         }},
}};

// CItemInfo::IsAbleToEquipSubWeapon 0x922250
bool IsAbleToEquipSubWeapon(const int32_t item_id, const int32_t weapon_id,
                            const int32_t job, const int32_t sub_job,
                            const bool cash) {
  const bool two_hand = IsTwoHandWeapon(weapon_id);
  const WeaponType weapon_type = character::GetWeaponType(weapon_id);
  const bool gm = job == kGmJob;
  if (IsSecondaryInRange(item_id, 0, 2100)) {
    return (!two_hand || weapon_type == WeaponType::kDualBow) &&
           (IsBranchOrJr(job, Job::kMercedes, Job::kMercedesJr) || gm);
  }
  if (IsSecondaryInRange(item_id, 2100, 2200)) {
    return !two_hand &&
           (IsBranchOrJr(job, Job::kPhantom, Job::kPhantomJr) || gm);
  }
  if (item_id / 10000 == kShieldCategory) {
    return (item_id / 1000 == kMihileShieldGroup || cash ||
            !IsBranchOrJr(job, Job::kMichael1, Job::kMichael0)) &&
           (item_id / 1000 == kDemonShieldGroup || cash ||
            !IsBranchOrJr(job, Job::kDSlayer, Job::kDSlayerJr)) &&
           !IsDualJobBorn(job, sub_job) && (cash || !IsResHybridJob(job));
  }
  if (IsSecondaryInRange(item_id, 2400, 2500)) {
    return !two_hand &&
           (IsBranchOrJr(job, Job::kLuminous, Job::kLuminousJr) || gm);
  }
  if (item_id / 100 == kXenonSecondaryGroup) {
    return !two_hand && (IsResHybridJob(job) || gm);
  }
  if (IsSecondaryInRange(item_id, 2500, 2600)) {
    return (!two_hand || weapon_type == WeaponType::kThSword) &&
           (IsBranchOrJr(job, Job::kKaiser1, Job::kKaiserJr) || gm);
  }
  if (IsSecondaryInRange(item_id, 2600, 2700)) {
    return !two_hand &&
           (IsBranchOrJr(job, Job::kABurster1, Job::kABursterJr) || gm);
  }
  if (IsSecondaryInRange(item_id, 2700, 2800)) {
    return IsJobBranch(job, Job::kMechanic) || gm;
  }
  const auto* const secondary =
      std::ranges::find(kJobSecondaries, item_id / 10, &JobSecondary::group);
  if (secondary != kJobSecondaries.end()) {
    return secondary->fits(job) || gm;
  }
  if (item_id / 10000 == kZeroSubWeaponCategory) {
    return job::IsZeroJob(job) || gm;
  }
  if (IsSecondaryInRange(item_id, 2810, 2820)) {
    return job::IsBeastTamerJob(job) || gm;
  }
  if (IsSecondaryInRange(item_id, 2300, 2400)) {
    return IsJettJob(job) || gm;
  }
  if (IsSecondaryInRange(item_id, 2800, 2810)) {
    return (!two_hand || weapon_type == WeaponType::kKatana) &&
           (IsBranchOrJr(job, Job::kHayato, Job::kHayatoJr) || gm);
  }
  if (IsSecondaryInRange(item_id, 2820, 2830)) {
    return IsJettJob(job) || gm;
  }
  return true;
}

// CItemInfo::IsAbleToEquipSpecialJob 0x922940
bool IsAbleToEquipSpecialJob(const int32_t job, const int32_t item_id) {
  if (GetJobCategory(job) == kGmCategory) {
    return true;
  }
  using enum WeaponType;
  const WeaponType type = character::GetWeaponType(item_id);
  const bool armed = type != kNone;
  if (IsBranchOrJr(job, Job::kDSlayer, Job::kDSlayerJr) && armed &&
      (!IsDavengerJob(job) || type != kOhDevilSword) &&
      (!IsDSlayerJob(job) || (type != kOhAxe && type != kOhMace))) {
    return false;
  }
  if (type == kOhDevilSword && !IsDavengerJob(job)) {
    return false;
  }
  if (IsBranchOrJr(job, Job::kMichael1, Job::kMichael0) && armed &&
      type != kOhSword && type != kOhAxe && type != kOhMace &&
      type != kDagger) {
    return false;
  }
  if (type == kRod && !IsBranchOrJr(job, Job::kLuminous, Job::kLuminousJr)) {
    return false;
  }
  if (IsBranchOrJr(job, Job::kKaiser1, Job::kKaiserJr) && armed &&
      type != kThSword && !IsSecondaryInRange(item_id, 2500, 2600)) {
    return false;
  }
  const bool angelic = IsBranchOrJr(job, Job::kABurster1, Job::kABursterJr);
  if ((type == kSoulShooter && !angelic) ||
      (angelic && armed && type != kSoulShooter &&
       !IsSecondaryInRange(item_id, 2600, 2700))) {
    return false;
  }
  if ((type == kChainSword && !IsResHybridJob(job)) ||
      (IsResHybridJob(job) && armed && type != kChainSword &&
       type != kMagicArrowAndCarte)) {
    return false;
  }
  const int32_t category = item_id / 10000;
  if ((category == kZeroSubWeaponCategory || category == kZeroWeaponCategory) &&
      !job::IsZeroJob(job)) {
    return false;
  }
  if (IsJettJob(job) && armed && type != kGun &&
      !IsSecondaryInRange(item_id, 2820, 2830)) {
    return false;
  }
  return type != kScepter || job::IsBeastTamerJob(job);
}

}  // namespace

bool IsTwoHandWeapon(const int32_t item_id) {
  const auto type = std::to_underlying(character::GetWeaponType(item_id));
  return (type >= std::to_underlying(WeaponType::kThSword) &&
          type <= std::to_underlying(WeaponType::kHandCannon)) ||
         type == std::to_underlying(WeaponType::kKatana) ||
         type == std::to_underlying(WeaponType::kFan) ||
         type == std::to_underlying(WeaponType::kBigSword) ||
         type == std::to_underlying(WeaponType::kLongSword);
}

bool IsCorrectBodyPart(const int32_t item_id, const int16_t part,
                       const character::Gender gender,
                       const bool zero_sub_weapon) {
  const auto category = static_cast<EquipCategory>(item::ItemSubType(item_id));
  if (category != EquipCategory::kEmblem && category != EquipCategory::kBits) {
    // is_correct_bodypart 0x582000 checks FP_WEAPON as a male wearer
    const character::Gender wearer =
        Is(part, BodyPart::kFpWeapon) ? character::Gender::kMale : gender;
    const character::Gender item_gender = character::GetGenderFromId(item_id);
    if (wearer != character::Gender::kNone &&
        item_gender != character::Gender::kNone && item_gender != wearer) {
      return false;
    }
  }
  using enum BodyPart;
  switch (category) {
    case EquipCategory::kCap:
      return OneOf(part, {kCap, kAndroidCap, kDressUpCap, kZeroCap});
    case EquipCategory::kFaceAccessory:
      return OneOf(part,
                   {kFaceAcc, kAndroidFaceAcc, kDressUpFaceAcc, kZeroFaceAcc});
    case EquipCategory::kEyeAccessory:
      return OneOf(part, {kEyeAcc, kZeroEyeAcc});
    case EquipCategory::kEarrings:
      return OneOf(part, {kEarAcc, kZeroEarAcc});
    case EquipCategory::kCoat:
    case EquipCategory::kLongcoat:
      return OneOf(part, {kClothes, kAndroidClothes, kZeroClothes});
    case EquipCategory::kPants:
      return OneOf(part, {kPants, kAndroidPants, kZeroPants});
    case EquipCategory::kShoes:
      return OneOf(part, {kShoes, kAndroidShoes, kZeroShoes});
    case EquipCategory::kGlove:
      return OneOf(part,
                   {kGloves, kAndroidGloves, kDressUpGloves, kZeroGloves});
    case EquipCategory::kShield:
    case EquipCategory::kKatara:
    case EquipCategory::kSecondary:
      return Is(part, kShield);
    case EquipCategory::kCape:
      return OneOf(part, {kCape, kAndroidCape, kDressUpCape, kZeroCape});
    case EquipCategory::kRing:
      return OneOf(part,
                   {kRing1, kRing2, kRing3, kRing4, kZeroRing1, kZeroRing2});
    case EquipCategory::kPendant:
      return OneOf(part, {kPendant, kPendant2, kZeroPendant1, kZeroPendant2});
    case EquipCategory::kBelt:
      return Is(part, kBelt);
    case EquipCategory::kMedal:
      return Is(part, kMedal);
    case EquipCategory::kShoulder:
      return Is(part, kShoulder);
    case EquipCategory::kPocket:
      return Is(part, kPocket);
    case EquipCategory::kMonsterBook:
      return Is(part, kMonsterBook);
    case EquipCategory::kBadge:
      return Is(part, kBadge);
    case EquipCategory::kEmblem:
      return Is(part, kEmblem);
    case EquipCategory::kTotem:
      return OneOf(part, {kTotem, kTotem2, kTotem3});
    case EquipCategory::kZeroSecondary:
      return zero_sub_weapon ? OneOf(part, {kShield, kWeapon})
                             : Is(part, kShield);
    case EquipCategory::kMechanicEngine:
      return Is(part, kMechanicEngine);
    case EquipCategory::kMechanicArm:
      return Is(part, kMechanicArm);
    case EquipCategory::kMechanicLeg:
      return Is(part, kMechanicLeg);
    case EquipCategory::kMechanicFrame:
      return Is(part, kMechanicFrame);
    case EquipCategory::kMechanicTransister:
      return Is(part, kMechanicTransister);
    case EquipCategory::kAndroid:
      return Is(part, kAndroid);
    case EquipCategory::kMachineHeart:
      return OneOf(part, {kMachineHeart, kEmblem});
    case EquipCategory::kBits:
      return part >= std::to_underlying(kBits) &&
             part <= std::to_underlying(kBitsLast);
    case EquipCategory::kPetEquip:
      return OneOf(part, {kPetWear, kPetWear2, kPetWear3});
    case EquipCategory::kMonsterBattleCap:
      return Is(part, kMonsterBattleCap);
    case EquipCategory::kMonsterBattleClothes:
      return Is(part, kMonsterBattleClothes);
    case EquipCategory::kMonsterBattleGloves:
      return Is(part, kMonsterBattleGloves);
    case EquipCategory::kMonsterBattleShoes:
      return Is(part, kMonsterBattleShoes);
    case EquipCategory::kMonsterBattleCape:
      return Is(part, kMonsterBattleCape);
    case EquipCategory::kMonsterBattleWeapon:
      return Is(part, kMonsterBattleWeapon);
    case EquipCategory::kTamingMob:
      return Is(part, kTamingMob);
    case EquipCategory::kSaddle:
      return Is(part, kSaddle);
    case EquipCategory::kMobEquip:
      return Is(part, kMobEquip);
    case EquipCategory::kDragonCap:
      return Is(part, kDragonCap);
    case EquipCategory::kDragonPendant:
      return Is(part, kDragonPendant);
    case EquipCategory::kDragonWing:
      return Is(part, kDragonWing);
    case EquipCategory::kDragonShoes:
      return Is(part, kDragonShoes);
    default:
      break;
  }
  const WeaponType type = character::GetWeaponType(item_id);
  if (type == WeaponType::kNone &&
      item_id / kItemGroupDivisor100k != kWeaponlessGroupA &&
      item_id / kItemGroupDivisor100k != kWeaponlessGroupB) {
    return false;
  }
  if (type == WeaponType::kFan) {
    return OneOf(part, {kWeapon, kFpWeapon});
  }
  return OneOf(part, {kWeapon, kZeroWeapon});
}

bool IsEquiped(const character::CharacterData& character,
               const int32_t item_id) {
  const auto holds = [&character, item_id](const int32_t position) {
    const item::ItemSlot* slot = character.GetItem(
        InventoryType::kEquip, static_cast<int16_t>(-position));
    return slot != nullptr && item::Base(*slot).item_id == item_id;
  };
  for (int32_t part = kFirstEquipedPart; part <= kLastEquipedPart; ++part) {
    if (holds(part)) {
      return true;
    }
  }
  for (size_t array = 0; array < kNonBpEquipFirst.size(); ++array) {
    for (int32_t position = kNonBpEquipFirst[array];
         position < kNonBpEquipEnd[array]; ++position) {
      if (holds(position)) {
        return true;
      }
    }
  }
  return false;
}

std::optional<BodyPart> FindWearBodyPart(
    const character::CharacterData& character, const int32_t item_id) {
  const auto gender =
      static_cast<character::Gender>(character.character_stat().gender);
  const Inventory& equips = character.inventory(InventoryType::kEquip);
  std::optional<BodyPart> taken;
  for (auto part = std::to_underlying(BodyPart::kCap);
       part <= std::to_underlying(BodyPart::kPendant2); ++part) {
    if (!IsCorrectBodyPart(item_id, part, gender, false)) {
      continue;
    }
    if (equips.Find(static_cast<int16_t>(-part)) == nullptr) {
      return static_cast<BodyPart>(part);
    }
    if (!taken) {
      taken = static_cast<BodyPart>(part);
    }
  }
  return taken;
}

bool IsAbleToEquip(const wz::ItemTemplate& item,
                   const item::ItemSlotEquip& equip, const EquipCheck& check) {
  if (const wz::EquipItem* equip_item =
          wz::ItemInfo::Get().GetEquipItem(item)) {
    return IsAbleToEquip(*equip_item, equip, check);
  }
  return IsAbleToEquip(wz::MakeEquipItem(item), equip, check);
}

bool IsJobAllowed(const int32_t job, const wz::ItemTemplate& item) {
  if (const wz::EquipItem* equip_item =
          wz::ItemInfo::Get().GetEquipItem(item)) {
    return IsJobAllowed(job, *equip_item);
  }
  return IsJobAllowed(job, wz::MakeEquipItem(item));
}

bool IsAbleToEquip(const wz::EquipItem& item, const item::ItemSlotEquip& equip,
                   const EquipCheck& check) {
  const int32_t item_id = item.item_id;
  if (item.durability > 0 && equip.item.durability == 0) {
    return false;
  }
  const bool dual_blade =
      check.job >= JobId(Job::kDual1) && check.job <= JobId(Job::kDual5);
  if (character::GetWeaponType(item_id) == WeaponType::kSubDagger &&
      (IsTwoHandWeapon(check.weapon_item_id) ||
       (!dual_blade && check.job != kGmJob))) {
    return false;
  }
  if (!IsAbleToEquipSubWeapon(item_id, check.weapon_item_id, check.job,
                              check.sub_job, item.cash) ||
      !IsAbleToEquipSpecialJob(check.job, item_id)) {
    return false;
  }
  EquipCheck checked = check;
  if (IsCorrectBodyPart(item_id, std::to_underlying(BodyPart::kPetWear),
                        check.gender, false)) {
    if (check.pet == nullptr || !wz::ItemInfo::Get().IsItemSuitedForPet(
                                    item_id, check.pet->base.item_id)) {
      return false;
    }
    checked.level = check.pet->level;
  }
  const auto category = static_cast<EquipCategory>(item::ItemSubType(item_id));
  const int32_t pair_id = category == EquipCategory::kAndroid
                              ? check.machine_heart_item_id
                              : check.android_item_id;
  if ((category == EquipCategory::kAndroid ||
       category == EquipCategory::kMachineHeart) &&
      pair_id != 0) {
    if (const wz::ItemTemplate* pair_template =
            wz::ItemInfo::Get().GetItem(pair_id)) {
      const wz::EquipItem* found =
          wz::ItemInfo::Get().GetEquipItem(*pair_template);
      const wz::EquipItem pair =
          found != nullptr ? *found : wz::MakeEquipItem(*pair_template);
      const wz::EquipItem& android =
          category == EquipCategory::kAndroid ? item : pair;
      const wz::EquipItem& heart =
          category == EquipCategory::kAndroid ? pair : item;
      if (android.grade < heart.grade ||
          android.android_key != heart.android_key) {
        return false;
      }
    }
  }
  if (item.req_spec_job != 0 && check.job / 100 != item.req_spec_job) {
    return false;
  }
  const int32_t job_category = GetJobCategory(check.job);
  if (IsResHybridJob(check.job) || IsDavengerJob(check.job)) {
    if (job_category == kGmCategory || job_category == kSuperGmCategory) {
      return true;
    }
    const int32_t req_level =
        item.req_level + equip.item.inc_req - equip.item.reduce_req;
    return IsMatchedItemIdGender(item_id, check.gender) &&
           checked.level >= req_level &&
           (item.req_pop == 0 || check.pop >= item.req_pop) &&
           IsJobAllowed(check.job, item);
  }
  if (!IsAbleToEquipStat(item, equip, checked)) {
    return false;
  }
  if (job::IsZeroJob(check.job) &&
      character::GetGenderFromId(item_id) != character::Gender::kNone &&
      !item.cash) {
    return false;
  }
  return !IsKannaJob(check.job) || item.req_job2 != kKannaReqJob2 ||
         check.position == kKannaEquipPosition;
}

bool ChecksEquipStats(const int32_t job) {
  const int32_t category = GetJobCategory(job);
  return !IsResHybridJob(job) && !IsDavengerJob(job) &&
         category != kGmCategory && category != kSuperGmCategory;
}

const item::ItemSlotPet* FindActivePet(
    const character::CharacterData& character, const int32_t index) {
  const Inventory& cash = character.inventory(InventoryType::kCash);
  const InventoryItem* slot = cash.FindIf([index](const InventoryItem& held) {
    const auto* pet = std::get_if<item::ItemSlotPet>(&held.item);
    return pet != nullptr && pet->active_state == index + 1;
  });
  return slot != nullptr ? std::get_if<item::ItemSlotPet>(&slot->item)
                         : nullptr;
}

namespace {

constexpr std::array<BodyPart, 3> kPetWearParts = {
    BodyPart::kPetWear, BodyPart::kPetWear2, BodyPart::kPetWear3};

}  // namespace

bool IsPetWearBodyPart(const int16_t part) {
  return std::ranges::contains(kPetWearParts, static_cast<BodyPart>(part));
}

const item::ItemSlotPet* GetActivePetForPetEquip(
    const character::CharacterData& character, const int16_t part) {
  const auto* const found =
      std::ranges::find(kPetWearParts, static_cast<BodyPart>(part));
  return found != kPetWearParts.end()
             ? FindActivePet(character, static_cast<int32_t>(
                                            found - kPetWearParts.begin()))
             : nullptr;
}

bool CanEquip(const character::CharacterData& character,
              const EquipStatTotals& stats, const wz::ItemTemplate& item,
              const item::ItemSlotEquip& equip, const int16_t part,
              const bool cash) {
  const character::CharacterStat& stat = character.character_stat();
  const Inventory& equipped = character.inventory(InventoryType::kEquip);
  const auto equipped_id = [&](const BodyPart body_part) {
    const InventoryItem* slot =
        equipped.Find(static_cast<int16_t>(-std::to_underlying(body_part)));
    return slot != nullptr ? item::Base(slot->item).item_id : 0;
  };
  // EquipHelper::WearEquipItem 0x713670 checks the android's parts as either
  const bool android_costume = IsAndroidCostumePart(part);
  const EquipCheck check{
      .gender = android_costume ? character::Gender::kNone
                                : static_cast<character::Gender>(stat.gender),
      .level = stat.level,
      .job = stat.job,
      .sub_job = stat.sub_job,
      .str = stats.str,
      .dex = stats.dex,
      .int_ = stats.int_,
      .luk = stats.luk,
      .pop = stat.pop,
      .pvp_grade = stat.pvp_grade,
      .pet = GetActivePetForPetEquip(character, part),
      .weapon_item_id = equipped_id(BodyPart::kWeapon),
      .android_item_id = equipped_id(BodyPart::kAndroid),
      .machine_heart_item_id = equipped_id(BodyPart::kMachineHeart),
      .position = cash || part >= kNonBpEquipFirst.front()
                      ? part
                      : kNormalEquipCheckPosition};
  return IsAbleToEquip(item, equip, check);
}

std::optional<int32_t> FindBaggedUnchangeableShield(
    const character::CharacterData& character) {
  const auto shield = std::to_underlying(BodyPart::kShield);
  const Inventory& equips = character.inventory(InventoryType::kEquip);
  if (equips.Find(static_cast<int16_t>(-shield)) != nullptr) {
    return std::nullopt;
  }
  const auto gender =
      static_cast<character::Gender>(character.character_stat().gender);
  std::optional<int32_t> found;
  equips.ForEachItem([&](const InventoryItem& slot) {
    const int32_t item_id = item::Base(slot.item).item_id;
    if (found || slot.position <= 0) {
      return;
    }
    const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
    if (item != nullptr && item->unchangeable() != 0 &&
        IsCorrectBodyPart(item_id, shield, gender, false)) {
      found = item_id;
    }
  });
  return found;
}

}  // namespace lonems::game::inventory
