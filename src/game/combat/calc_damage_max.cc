#include <algorithm>
#include <array>
#include <cstdint>
#include <utility>
#include <variant>

#include "game/character/avatar_look.h"
#include "game/character/character_data.h"
#include "game/character/new_character.h"
#include "game/combat/calc_damage.h"
#include "game/combat/calc_damage_pvm.h"
#include "game/inventory/inventory.h"
#include "game/item/body_part.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "util/numeric.h"
#include "wz/item_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

using Cts = CharacterTemporaryStat;
using item::WeaponType;

// CAvatar::NotifyAvatarModified 0x577244: the weapon id with none worn
constexpr int32_t kBareHandItemId = 1'392'000;
// is_correct_bullet_item 0xD026F0: this claw fires arrows like a bow
constexpr int32_t kMagicalMittenItemId = 1'472'063;
// is_correct_bullet_item 0xD026F0: arrows and crossbow bolts by id / 1000
constexpr int32_t kArrowGroup = 2060;
constexpr int32_t kCrossbowBoltGroup = 2061;
// is_pellet_fire_item 0xD02690 / is_pellet_ice_item 0xD026C0
constexpr int32_t kFirePelletGroup = 2331;
constexpr int32_t kIcePelletGroup = 2332;
// The weapons GetMaxDamage 0xD2CA30 looks for a bullet in the consume tab for
constexpr auto kBulletWeaponTypes = std::to_array<WeaponType>({
    WeaponType::kBow,
    WeaponType::kCrossbow,
    WeaponType::kThrowingGlove,
    WeaponType::kGun,
    WeaponType::kDualBow,
    WeaponType::kHandCannon,
    WeaponType::kSoulShooter,
});

// CItemInfo::CheckUseRequirement 0x99A8E0 allows any item in 6900010xx
constexpr int32_t kAnyItemFieldGroup = 6'900'010;
constexpr int32_t kFieldGroupDivisor = 100;
// sub_91FE10 and 0x99AAD8: the field types no item is usable in
constexpr auto kNoItemFieldTypes = std::to_array<int32_t>({46, 50, 53, 86});

// CField::vfunc 0x4C (sub_7B5500) outside PvP, so the IceKnight levels at
// 0, 1 and 2 never apply and IceKnight only sets the mastery
constexpr int32_t kIceKnightMastery = 100;
// dbl_1B095F8, the mastery fraction GetMaxDamage caps at
constexpr double kMaxMasteryRate = 0.95;
// dbl_1AC7890, added to the min before it is truncated
constexpr double kMinDamageRound = 0.5;
// GetMaxDamage clamps both ends to this range
constexpr int32_t kMinDamageRange = 1;
constexpr int32_t kMaxDamageRange = 2'000'000;
// GetMaxDamage adds level * lv2 damage x * 50 / 100.0 to both ends
constexpr int32_t kLevelDamageRate = 50;
// get_job_category 0x5807A0: the magicians take the lv2mdam bonus
constexpr int32_t kMagicianJobCategory = 2;
// LifeTidal n: 3 takes the max from HP, 1 adds extra 0 to the damage rate
constexpr int32_t kLifeTidalByHp = 3;
constexpr int32_t kLifeTidalDamage = 1;
// nAttackType get_weapon_mastery_for_wt gets for a ranged weapon
constexpr int32_t kShootAttackType = 1;
constexpr int32_t kMeleeAttackType = 0;
constexpr int32_t kNoSkill = 0;

int32_t WeaponTypeOf(const int32_t item_id) {
  return static_cast<int32_t>(character::GetWeaponType(item_id));
}

// SKILLENTRY::GetLevelData 0xCBE7A0 reads level 1 for a level out of range
wz::SkillLevelData LevelDataAt(const wz::SkillEntry& entry,
                               const int32_t level) {
  const bool in_range = level >= 1 && level <= entry.level_count();
  return entry.GetLevelData(in_range ? level : 1);
}

int32_t ItemId(const inventory::InventoryItem& found) {
  return item::Base(found.item).item_id;
}

bool IsJettJob(const int32_t job) {
  return job::IsJobLine(job, job::Job::kJett2) ||
         job == job::JobId(job::Job::kJett);
}

bool IsLuminousJob(const int32_t job) {
  return job::IsJobBranch(job, job::Job::kLuminous) ||
         job == job::JobId(job::Job::kLuminousJr);
}

bool IsHayatoJob(const int32_t job) {
  return job::IsJobBranch(job, job::Job::kHayato) ||
         job == job::JobId(job::Job::kHayatoJr);
}

bool IsBishopLineJob(const int32_t job) {
  return job == job::JobId(job::Job::kCleric) ||
         job == job::JobId(job::Job::kPriest) ||
         job == job::JobId(job::Job::kBishop);
}

// is_correct_bullet_item 0xD026F0
bool IsCorrectBulletItem(const int32_t weapon_item_id, const int32_t item_id) {
  const WeaponType weapon = character::GetWeaponType(weapon_item_id);
  if (weapon == WeaponType::kBow || weapon_item_id == kMagicalMittenItemId) {
    return item_id / item::kItemGroupDivisor == kArrowGroup;
  }
  switch (weapon) {
    case WeaponType::kCrossbow:
      return item_id / item::kItemGroupDivisor == kCrossbowBoltGroup;
    case WeaponType::kThrowingGlove:
      return item::IsJavelinItem(item_id);
    case WeaponType::kGun:
      return item::IsPelletItem(item_id);
    default:
      return false;
  }
}

// CItemInfo::CheckUseRequirement 0x99A8E0 for a bullet. No bullet sets the
// BUNDLEITEM field list or range, and none is a biyak or recipe item
bool CanUseBullet(const int32_t item_id, const stat::BasicStat& basic,
                  const stat::TemporaryStats& temporary,
                  const MaxDamageArgs& args) {
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr || basic.level < item->req_level()) {
    return false;
  }
  if (args.field_id / kFieldGroupDivisor == kAnyItemFieldGroup) {
    return true;
  }
  if (std::ranges::contains(kNoItemFieldTypes, args.field_type)) {
    return false;
  }
  return temporary.GetValue(Cts::kContagion) <= 0;
}

// The bullet GetMaxDamage 0xD2CA30 passes GetPAD: the first usable one in
// the consume tab. A Jett's scan never stops, so it passes none
int32_t FindBullet(const character::CharacterData& character,
                   const stat::BasicStat& basic,
                   const stat::TemporaryStats& temporary,
                   const MaxDamageArgs& args) {
  if (!std::ranges::contains(kBulletWeaponTypes,
                             character::GetWeaponType(args.weapon_item_id)) ||
      job::IsJobBranch(basic.job, job::Job::kMechanic) ||
      temporary.GetValue(Cts::kSoulArrow) != 0 || IsJettJob(basic.job)) {
    return 0;
  }
  const inventory::Inventory& consume =
      character.inventory(inventory::InventoryType::kConsume);
  for (int16_t slot = 1; std::cmp_less_equal(slot, consume.slot_count());
       ++slot) {
    const inventory::InventoryItem* found = consume.Find(slot);
    if (found == nullptr) {
      continue;
    }
    const int32_t item_id = ItemId(*found);
    const auto* bundle = std::get_if<item::ItemSlotBundle>(&found->item);
    if (IsCorrectBulletItem(args.weapon_item_id, item_id) &&
        bundle != nullptr && bundle->number > 0 &&
        CanUseBullet(item_id, basic, temporary, args) &&
        item_id / item::kItemGroupDivisor != kFirePelletGroup &&
        item_id / item::kItemGroupDivisor != kIcePelletGroup) {
      return item_id;
    }
  }
  return 0;
}

// The mastery switch of GetMaxDamage 0xD2CA30 on the weapon type
int32_t GetWindowMastery(const character::CharacterData& character,
                         const CalcDamageSkillSource& skills,
                         const int32_t weapon_type) {
  const int32_t job = character.character_stat().job;
  switch (static_cast<WeaponType>(weapon_type)) {
    case WeaponType::kNone:
    case WeaponType::kBarehand:
      return 0;
    case WeaponType::kRod:
    case WeaponType::kScepter:
    case WeaponType::kWand:
    case WeaponType::kStaff:
    case WeaponType::kFan: {
      CalcDamageUser user;
      user.job = job;
      user.skills = &skills;
      return GetMagicMastery(user, weapon_type);
    }
    default: {
      const bool shoot =
          std::ranges::contains(kBulletWeaponTypes,
                                static_cast<WeaponType>(weapon_type)) &&
          weapon_type != static_cast<int32_t>(WeaponType::kSoulShooter);
      return GetWeaponMasteryForWT(skills, job, weapon_type,
                                   shoot ? kShootAttackType : kMeleeAttackType,
                                   kNoSkill, IsEquipedDualDagger(character));
    }
  }
}

// The damage percent GetMaxDamage 0xD2CA30 sums from the temporary stats
int32_t GetWindowDamageRate(const character::CharacterData& character,
                            const stat::BasicStat& basic,
                            const stat::TemporaryStats& temporary,
                            const CalcDamageSkillSource& skills) {
  int32_t rate = 0;
  if (temporary.GetValue(Cts::kSpiritLink) > 0) {
    const auto [level, entry] =
        skills.GetSkill(temporary.GetReason(Cts::kSpiritLink));
    rate = entry != nullptr ? LevelDataAt(*entry, level).damage() : 0;
  }
  if (const int32_t dam_r = temporary.GetValue(Cts::kDamR); dam_r > 0) {
    rate = util::AddWrapped(rate, dam_r);
  }
  if (const int32_t stack = temporary.GetValue(Cts::kStackBuff);
      stack > 0 && IsLuminousJob(basic.job)) {
    rate = util::AddWrapped(rate, stack);
  }
  if (temporary.GetValue(Cts::kLifeTidal) == kLifeTidalDamage) {
    rate = util::AddWrapped(rate, temporary.GetExtra(Cts::kLifeTidal, 0));
  }
  if (const int32_t arcane = temporary.GetValue(Cts::kArcaneAim); arcane > 0) {
    rate = util::AddWrapped(rate, arcane);
  }
  if (const int32_t charge = temporary.GetValue(Cts::kElementalCharge);
      charge > 0) {
    rate = util::AddWrapped(rate, charge);
  }
  rate = util::AddWrapped(rate, temporary.GetValue(Cts::kCrossOverChain));
  rate = util::AddWrapped(rate, temporary.GetValue(Cts::kBlessEnsenble));
  // Elemental Drain scales the sum by x * n percent, Fervent Drain's x first
  if (const int32_t drain = temporary.GetValue(Cts::kDotBasedBuff);
      drain > 0 && temporary.GetReason(Cts::kDotBasedBuff) ==
                       skill::SkillIdValue(
                           skill::SkillId::kWizardFirePoisonElementalDrain)) {
    const LearnedSkill elemental = skills.GetSkill(
        skill::SkillIdValue(skill::SkillId::kWizardFirePoisonElementalDrain));
    if (elemental.learned()) {
      const LearnedSkill fervent = skills.GetSkill(
          skill::SkillIdValue(skill::SkillId::kArchmageFirePoisonFerventDrain));
      int32_t x = fervent.learned()
                      ? LevelDataAt(*fervent.entry, fervent.level).x()
                      : 0;
      if (x <= 0) {
        x = LevelDataAt(*elemental.entry, elemental.level).x();
      }
      const auto sum = static_cast<double>(rate);
      rate = util::TruncateToInt32(
          (static_cast<double>(util::MulWrapped(x, drain)) / kPercent * sum) +
          sum);
    }
  }
  if (character.character_stat().job == job::JobId(job::Job::kPaladin) &&
      temporary.GetValue(Cts::kChargeBuff) > 0) {
    const LearnedSkill blast =
        skills.GetSkill(skill::SkillIdValue(skill::SkillId::kPaladinBlast));
    if (blast.learned()) {
      rate = util::AddWrapped(rate,
                              LevelDataAt(*blast.entry, blast.level).dam_r());
    }
  }
  if (const int32_t concentration = temporary.GetValue(Cts::kTimeFastBBuff);
      concentration > 0) {
    const wz::SkillEntry* combat = wz::SkillInfo::Get().GetSkill(
        skill::SkillIdValue(skill::SkillId::kZeroJrDoubletimeCombat));
    if (combat != nullptr) {
      rate = util::AddWrapped(rate, LevelDataAt(*combat, concentration).x());
    }
  }
  if (IsBishopLineJob(basic.job) &&
      temporary.GetValue(Cts::kVengeanceOfAngel) == 0) {
    const LearnedSkill indignant = skills.GetSkill(
        skill::SkillIdValue(skill::SkillId::kBishopRighteouslyIndignant));
    if (indignant.learned()) {
      rate = util::AddWrapped(
          rate, LevelDataAt(*indignant.entry, indignant.level).z());
    }
  }
  return util::AddWrapped(temporary.GetValue(Cts::kIndieDamR), rate);
}

// sub_D05200: a Kanna's fan adds Kasen's damR
int32_t GetKasenDamageRate(const character::CharacterData& character,
                           const CalcDamageSkillSource& skills,
                           const int32_t weapon_type) {
  if (weapon_type != static_cast<int32_t>(WeaponType::kFan) ||
      !IsKannaJob(character.character_stat().job)) {
    return 0;
  }
  const LearnedSkill kasen =
      skills.GetSkill(skill::SkillIdValue(skill::SkillId::kKanna4Kasen));
  if (kasen.level == 0 || kasen.entry == nullptr) {
    return 0;
  }
  return LevelDataAt(*kasen.entry, kasen.level).dam_r();
}

// sub_D2ADA0: Shimada Heart raises a Hayato's max by PDD / x percent
double ApplyShimadaHeart(const double max,
                         const character::CharacterData& character,
                         const stat::BasicStat& basic,
                         const stat::SecondaryStat& secondary,
                         const stat::PassiveSkillData& psd,
                         const stat::TemporaryStats& temporary,
                         const CalcDamageSkillSource& skills) {
  if (!IsHayatoJob(basic.job)) {
    return max;
  }
  const int32_t heart_id =
      skill::SkillIdValue(skill::SkillId::kHayatoJrShimadaHeart);
  const LearnedSkill heart = skills.GetSkill(heart_id);
  if (!heart.learned()) {
    return max;
  }
  PsdDamageParam param;
  param.SetFromPsd(psd);
  param.SetFromApsd(psd, heart_id);
  constexpr bool kNoShield = false;
  constexpr int32_t kNoReincarnation = 0;
  constexpr int32_t kNoMddToPdd = 0;
  const int32_t pdd = secondary.GetPdd(
      stat::CalcBasePdd(basic), character, temporary, param.pdd_r, param.pdd_x,
      kNoShield, kNoReincarnation, kNoMddToPdd);
  const int32_t x = LevelDataAt(*heart.entry, heart.level).x();
  return (static_cast<double>(pdd) / static_cast<double>(x) * max / kPercent) +
         max;
}

}  // namespace

bool IsEquipedDualDagger(const character::CharacterData& character) {
  const inventory::Inventory& equip =
      character.inventory(inventory::InventoryType::kEquip);
  const inventory::InventoryItem* weapon = equip.Find(
      static_cast<int16_t>(-static_cast<int16_t>(character::kWeaponBodyPart)));
  const inventory::InventoryItem* katara = equip.Find(static_cast<int16_t>(
      -static_cast<int16_t>(character::kSubWeaponBodyPart)));
  return weapon != nullptr && katara != nullptr &&
         character::GetWeaponType(ItemId(*weapon)) == WeaponType::kDagger &&
         character::GetWeaponType(ItemId(*katara)) == WeaponType::kSubDagger;
}

MaxDamageArgs MakeMaxDamageArgs(const character::CharacterData& character,
                                const stat::PassiveSkillData& psd,
                                const stat::SecondaryStat& secondary,
                                const int32_t field_id,
                                const int32_t field_type,
                                const int32_t dragon_fury) {
  const int32_t job = character.character_stat().job;
  int32_t weapon = kBareHandItemId;
  int32_t sub_weapon_id = 0;
  if (job::IsZeroJob(job)) {
    const character::AvatarLook look = character.MakeAvatarLook();
    weapon = look.hair_equip[character::kWeaponBodyPart];
    if (weapon == 0) {
      weapon = kBareHandItemId;
    }
    sub_weapon_id = look.sub_weapon_id;
  } else {
    const inventory::Inventory& equip_inv =
        character.inventory(inventory::InventoryType::kEquip);
    int32_t weapon_id = 0;
    int32_t weapon_look_id = 0;
    if (const inventory::InventoryItem* slot = equip_inv.Find(
            static_cast<int16_t>(
                -static_cast<int16_t>(character::kWeaponBodyPart)))) {
      weapon_id = item::Base(slot->item).item_id;
      const auto* equip = item::GetEquip(slot->item);
      weapon_look_id = equip != nullptr ? equip->LookItemId() : weapon_id;
    }
    if (const inventory::InventoryItem* sub = equip_inv.Find(
            static_cast<int16_t>(
                -static_cast<int16_t>(character::kSubWeaponBodyPart)))) {
      sub_weapon_id = item::Base(sub->item).item_id;
    }
    weapon = weapon_look_id != 0 ? weapon_look_id : kBareHandItemId;
    if (job::IsAngelicBursterJob(job) && weapon_id != 0) {
      weapon = weapon_id;
    }
  }
  return {
      .weapon_item_id = weapon,
      .sub_weapon_item_id = sub_weapon_id,
      .psd_damage_r =
          util::AddWrapped(util::AddWrapped(psd.dip_r, psd.pdam_r), psd.mdam_r),
      .item_damage_r = secondary.attack_item_option().total_dam_r,
      .field_id = field_id,
      .field_type = field_type,
      .dragon_fury = dragon_fury,
  };
}

DamageRange GetMaxDamage(const character::CharacterData& character,
                         const stat::BasicStat& basic,
                         const stat::SecondaryStat& secondary,
                         const stat::PassiveSkillData& psd,
                         const stat::TemporaryStats& temporary,
                         const MaxDamageArgs& args) {
  const CharacterDataSkillSource skills(character);
  const int32_t weapon_type = WeaponTypeOf(args.weapon_item_id);
  PsdDamageParam param;
  param.SetFromPsd(psd);
  param.SetFromWpsd(psd, weapon_type);
  const bool shield = args.sub_weapon_item_id / item::kItemSubTypeDivisor ==
                      static_cast<int32_t>(item::EquipCategory::kShield);
  const int32_t inc_pad = std::max(temporary.GetValue(Cts::kWizardIgnite), 0) +
                          temporary.GetValue(Cts::kBlessingArmorIncPAD);
  const int32_t pad = secondary.GetPad(
      character, temporary, FindBullet(character, basic, temporary, args),
      param.pad_x, param.pad_r, param.lv2pad, inc_pad, shield);
  int32_t mad = secondary.GetMad(character, temporary, param.mad_x, param.mad_r,
                                 param.lv2mad, args.dragon_fury);
  int32_t mastery = GetWindowMastery(character, skills, weapon_type);
  if (temporary.GetValue(Cts::kIceKnight) != 0) {
    mastery = kIceKnightMastery;
  }
  if (IsKannaJob(basic.job)) {
    const LearnedSkill blessing = skills.GetSkill(
        skill::SkillIdValue(skill::SkillId::kKannaJrElementalBlessing));
    if (blessing.learned()) {
      const int32_t y = LevelDataAt(*blessing.entry, blessing.level).y();
      if (y != 0) {
        mad = util::AddWrapped(mad, basic.mhp / y);
      }
    }
  }
  CalcDamageUser user;
  user.job = basic.job;
  user.str = basic.str;
  user.dex = basic.dex;
  user.int_ = basic.int_;
  user.luk = basic.luk;
  const int32_t life_tidal_extra = temporary.GetExtra(Cts::kLifeTidal, 0);
  const int32_t base_damage = temporary.GetValue(Cts::kSetBaseDamage);
  int32_t max = base_damage;
  if (base_damage <= 0) {
    max = life_tidal_extra > 0 &&
                  temporary.GetValue(Cts::kLifeTidal) == kLifeTidalByHp
              ? CalcDamageByHP(life_tidal_extra, user, pad)
              : CalcDamageByWT(weapon_type, user, pad, mad, kNoSkill);
  }
  max = std::max(max, temporary.GetValue(Cts::kSetBaseDamageByBuff));
  const double mastery_rate =
      std::min(static_cast<double>(mastery) / kPercent, kMaxMasteryRate);
  int32_t min =
      util::TruncateToInt32(((GetMasteryConstByWT(weapon_type) + mastery_rate) *
                             static_cast<double>(max)) +
                            kMinDamageRound);
  int32_t psd_damage_r = args.psd_damage_r;
  if (job::IsXenonJob(basic.job)) {
    psd_damage_r = util::AddWrapped(
        psd_damage_r,
        stat::GetMultilateralBuff(character, stat::MultilateralBuff::kDamage));
  }
  const int32_t rate = GetWindowDamageRate(character, basic, temporary, skills);
  max = util::TruncateToInt32(ApplyShimadaHeart(static_cast<double>(max),
                                                character, basic, secondary,
                                                psd, temporary, skills));
  const int32_t total_rate = util::AddWrapped(
      util::AddWrapped(util::AddWrapped(args.item_damage_r, psd_damage_r),
                       GetKasenDamageRate(character, skills, weapon_type)),
      rate);
  min = util::AddWrapped(min, util::MulWrapped(total_rate, min) / kPercentRate);
  max = util::AddWrapped(max, util::MulWrapped(total_rate, max) / kPercentRate);
  const int32_t level_damage_x =
      GetJobCategory(basic.job) == kMagicianJobCategory ? param.lv2mdam_x
                                                        : param.lv2pdam_x;
  const int32_t level_bonus = util::TruncateToInt32(
      static_cast<double>(util::MulWrapped(
          util::MulWrapped(basic.level, level_damage_x), kLevelDamageRate)) /
      kPercent);
  min = std::clamp(util::AddWrapped(min, level_bonus), kMinDamageRange,
                   kMaxDamageRange);
  max = std::clamp(util::AddWrapped(max, level_bonus), kMinDamageRange,
                   kMaxDamageRange);
  if (temporary.GetValue(Cts::kHalfstatByDebuff) != 0) {
    min /= 2;
    max /= 2;
  }
  return {.min = min, .max = max};
}

}  // namespace lonems::game::combat
