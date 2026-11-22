#include "game/familiar/familiar.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "game/character/character_records.h"
#include "game/character/new_character.h"
#include "game/constants/companion/familiar_constants.h"
#include "game/mob/mob.h"
#include "game/mob/mob_stat_flag.h"
#include "net/packet.h"
#include "util/numeric.h"
#include "wz/familiar_info.h"
#include "wz/mob_info.h"

namespace lonems::game::familiar {

namespace {

constexpr size_t kDamageBands = 20;
constexpr size_t kDamageGrades = 4;
constexpr int32_t kDamageBandLevels = 10;

// get_familiar_level_scaled_value 0x7410F0 at 0x1ADD118: level band by grade
constexpr std::array<std::array<double, kDamageGrades>, kDamageBands>
    kFamiliarDamageRate = {
        {{1.11, 1.48, 2.22, 3.7},    {1.08, 1.44, 2.16, 3.6},
         {1.38, 1.84, 2.76, 4.6},    {3.15, 4.2, 6.3, 10.5},
         {3.54, 4.72, 7.08, 11.8},   {3.48, 4.64, 6.96, 11.6},
         {3.63, 4.84, 7.26, 12.1},   {3.75, 5.0, 7.5, 12.5},
         {4.53, 6.04, 9.06, 15.1},   {5.07, 6.76, 10.14, 16.9},
         {5.61, 7.48, 11.22, 18.7},  {6.15, 8.2, 12.3, 20.5},
         {6.69, 8.92, 13.38, 22.3},  {7.23, 9.64, 14.46, 24.1},
         {7.77, 10.36, 15.54, 25.9}, {8.31, 11.08, 16.62, 27.7},
         {8.85, 11.8, 17.7, 29.5},   {9.39, 12.52, 18.78, 31.3},
         {9.93, 13.24, 19.86, 33.1}, {10.47, 13.96, 20.94, 34.9}}};
// CFamiliar::CalcAttackDamage 0x7397F0 dbl_1AC7890: a boss template takes half
constexpr double kFamiliarBossDamageRate = 0.5;
// CFamiliar::CalcAttackDamage 0x7397F0: v == 0 keeps d below this
constexpr int64_t kFamiliarMinDamageKept = 10;

// CFamiliar::GetSkillInfoCrc 0xC746B0 first CCrc32::GetCrc32 input
constexpr uint32_t kFamiliarSkillCrcSeed = 162;
// CCrc32::GetCrc32 0x63CB80 is the MSB first CRC 32 of dword_1DFE538
constexpr uint32_t kCrcPolynomial = 0x04C11DB7;
constexpr uint32_t kCrcTopBit = 0x80000000;
constexpr int32_t kCrcByteBits = 8;
constexpr int32_t kCrcTopByteShift = 24;
constexpr uint32_t kByteMask = 0xFF;
constexpr size_t kCrcTableSize = 256;

constexpr std::array<uint32_t, kCrcTableSize> MakeCrcTable() {
  std::array<uint32_t, kCrcTableSize> table{};
  for (size_t index = 0; index < table.size(); ++index) {
    auto value = static_cast<uint32_t>(index) << kCrcTopByteShift;
    for (int32_t bit = 0; bit < kCrcByteBits; ++bit) {
      value = (value & kCrcTopBit) != 0 ? (value << 1U) ^ kCrcPolynomial
                                        : value << 1U;
    }
    table[index] = value;
  }
  return table;
}

constexpr std::array<uint32_t, kCrcTableSize> kCrcTable = MakeCrcTable();

uint32_t AddCrcDword(uint32_t crc, const int32_t dword) {
  auto value = std::bit_cast<uint32_t>(dword);
  for (size_t index = 0; index < sizeof(value); ++index) {
    crc = kCrcTable[(value ^ (crc >> kCrcTopByteShift)) & kByteMask] ^
          (crc << kCrcByteBits);
    value >>= kCrcByteBits;
  }
  return crc;
}

}  // namespace

bool FamiliarSummonRequest::Decode(net::InPacket& packet) {
  static_cast<void>(packet.Decode4());
  familiar_id = packet.Decode4();
  mode = packet.Decode1();
  return !packet.failed();
}

bool FamiliarSingleTargetAttackRequest::Decode(net::InPacket& packet) {
  slot = packet.Decode1();
  familiar_id = packet.Decode4();
  field_key = packet.Decode1();
  left = packet.Decode1();
  mob_id = packet.Decode4();
  hit_action = packet.Decode4();
  delay = packet.Decode4();
  damage = packet.Decode4();
  return !packet.failed();
}

bool FamiliarAttackRequest::Decode(net::InPacket& packet) {
  slot = packet.Decode1();
  familiar_id = packet.Decode4();
  field_key = packet.Decode1();
  skill_id = packet.Decode4();
  left = packet.Decode1();
  target_count = packet.Decode1();
  if (packet.failed() || target_count > targets.size()) {
    return false;
  }
  for (size_t index = 0; index < target_count; ++index) {
    FamiliarAttackTarget& target = targets[index];
    target.mob_id = packet.Decode4();
    target.hit_action = packet.Decode4();
    // ATTACKINFO flag / action, frame, calc damage index, effect after
    static_cast<void>(packet.Decode1());
    static_cast<void>(packet.Decode4());
    static_cast<void>(packet.Decode1());
    static_cast<void>(packet.Decode4());
    const size_t lines = packet.Decode1();
    if (packet.failed() || lines > target.damage.size() ||
        (index > 0 && lines != line_count)) {
      return false;
    }
    line_count = lines;
    for (size_t line = 0; line < lines; ++line) {
      target.damage[line] = packet.Decode4();
    }
  }
  skill_crc = packet.Decode4();
  return !packet.failed();
}

bool FamiliarSkillRequest::Decode(net::InPacket& packet) {
  slot = packet.Decode1();
  familiar_id = packet.Decode4();
  field_key = packet.Decode1();
  static_cast<void>(packet.Decode4());
  return !packet.failed();
}

uint32_t GetFamiliarTotalVitality(const character::FamiliarRecord& record) {
  return record.vitality * kFamiliarVitalityPerOrb;
}

bool IsFamiliarExpired(const character::FamiliarRecord& record,
                       const int64_t now_millis) {
  return record.date_expire != 0 && record.date_expire <= now_millis;
}

bool HealFamiliarFatigue(character::FamiliarRecord& record,
                         const int64_t now_millis) {
  constexpr int64_t kMillisPerSecond = 1000;
  const int64_t steps = ((now_millis / kMillisPerSecond) -
                         (record.last_inc_date / kMillisPerSecond)) /
                        kFamiliarFatigueHealStepSeconds;
  if (record.fatigue == 0 || steps <= 0) {
    return false;
  }
  const int64_t healed = steps * kFamiliarFatigueHealPerOrb * record.vitality;
  record.fatigue = static_cast<uint32_t>(
      std::max<int64_t>(int64_t{record.fatigue} - healed, 0));
  record.last_inc_date = now_millis;
  return true;
}

void ResetFamiliarRecord(character::FamiliarRecord& record,
                         const uint32_t familiar_id, const int64_t now_millis) {
  const int64_t friendship = constants::kFamiliarFriendshipDuration.count();
  record.familiar_id = familiar_id;
  record.vitality = 1;
  record.max_vitality = 1;
  record.fatigue = 0;
  record.last_inc_date = now_millis;
  record.date_expire = friendship > 0 ? now_millis + friendship : 0;
}

bool IsValidFamiliarName(const std::string_view name) {
  return name.size() >= kFamiliarNameMinBytes &&
         name.size() <= kFamiliarNameMaxBytes &&
         !character::IsForbiddenName(name);
}

uint32_t GetFamiliarSkillCrc(const wz::FamiliarSkill& skill) {
  // CFamiliar::GetSkillInfoCrc 0xC746B0 writes lt.x, rb.x, lt.y, rb.y
  const std::array dwords = {
      skill.interval,     skill.time,         skill.speed,     skill.prop,
      skill.target_count, skill.attack_count, skill.knockback, skill.attract,
      skill.stun,         skill.slow,         skill.poison,    skill.lt.x,
      skill.rb.x,         skill.lt.y,         skill.rb.y};
  uint32_t crc = AddCrcDword(0, static_cast<int32_t>(kFamiliarSkillCrcSeed));
  for (const int32_t dword : dwords) {
    crc = AddCrcDword(crc, dword);
  }
  return crc;
}

int64_t GetFamiliarMaxDamage(const wz::FamiliarTemplate& familiar,
                             const mob::Mob& mob, const int32_t job,
                             const bool single_target) {
  const wz::MobTemplate& mob_template = mob.mob_template();
  // CMobTemplate::GetBaseFixedDamage 0x7384A0: the template's plain fixedDamage
  const int64_t fixed = single_target ? mob_template.fixed_damage() : 0;
  if (familiar.level < 1) {
    return std::max<int64_t>(fixed, 0);
  }
  const auto band = std::min<size_t>(
      static_cast<size_t>((familiar.level - 1) / kDamageBandLevels),
      kDamageBands - 1);
  const auto grade = static_cast<size_t>(
      std::clamp<int32_t>(familiar.grade, 0, kDamageGrades - 1));
  const auto base =
      static_cast<int64_t>(kFamiliarDamageRate[band][grade] * familiar.pad);
  const mob::MobTemporaryStatEntry* pdr =
      mob.GetTemporaryStat(mob::MobStatFlag::kPDR);
  const double kept =
      (util::kPercentDouble - (pdr != nullptr ? pdr->value : 0)) /
      util::kPercentDouble;
  auto damage = static_cast<int64_t>(kept * static_cast<double>(base));
  if (damage == 0 && base < kFamiliarMinDamageKept) {
    damage = base;
  }
  if (mob::IsBossTemplate(mob_template)) {
    damage = static_cast<int64_t>(static_cast<double>(damage) *
                                  kFamiliarBossDamageRate);
  }
  if (const wz::MobDamageModification* rule =
          mob::FindDamageModification(mob_template, job);
      rule != nullptr && rule->type == wz::MobDamageModificationType::kFixed) {
    damage = rule->value;
  }
  return std::max({damage, fixed, int64_t{0}});
}

}  // namespace lonems::game::familiar
