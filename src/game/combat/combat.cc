#include "game/combat/combat.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string_view>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/job.h"
#include "game/constants/combat_constants.h"
#include "game/inventory/inventory.h"
#include "game/item/item_slot.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/stat/basic_stat.h"
#include "game/stat/character_temporary_stat.h"
#include "game/stat/secondary_stat.h"
#include "game/stat/temporary_stat.h"
#include "net/packet.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::combat {

namespace {

// TryDoingMagicAttack 0x15001AF var_1BC: lines per attackCount in a mode
constexpr size_t kLarknessLineMultiplier = 2;

// The Larkness skill kind is the hundreds digit of the id
constexpr int32_t kLarknessDigitDivisor = 100;
constexpr int32_t kLarknessDigitModulo = 10;
// is_larkness_light_skill 0xC6DF10: the hundreds digit of the id is 1
constexpr int32_t kLarknessLightDigit = 1;
// is_larkness_dark_skill 0xC6DF80: the hundreds digit of the id is 2
constexpr int32_t kLarknessDarkDigit = 2;
// is_larkness_mix_skill 0xC6DFF0: the hundreds digit of the id is 3
constexpr int32_t kLarknessMixDigit = 3;

// A Luminous skill (root 27xx or 2004) whose hundreds digit is digit
bool IsLarknessDigitSkill(const int32_t skill_id, const int32_t digit) {
  const int32_t root = skill::GetSkillRoot(skill_id);
  return (character::IsJobBranch(root, character::Job::kLuminous) ||
          root == character::JobId(character::Job::kLuminousJr)) &&
         skill_id / kLarknessDigitDivisor % kLarknessDigitModulo == digit;
}

bool IsSkill(const int32_t skill_id, const skill::SkillId id) {
  return skill_id == skill::SkillIdValue(id);
}

// is_super_nova_skill 0xC6CB90
constexpr std::array<int32_t, 2> kSuperNovaSkills = {4221052, 65121052};

// is_rush_bomb_skill 0xC6B140, the ids its switch compares directly
constexpr std::array<int32_t, 10> kRushBombSkills = {
    2221012,  5101012,  42120003,  61111100,  61111111,
    61111113, 61111218, 101120200, 101120203, 101120205};

// sub_C6B800
constexpr std::array<int32_t, 2> kKeydownRectMoveSkills = {13111020, 112111016};

// is_zero_skill 0xC6D5E0 compares skill id / 10000 with these jobs
constexpr std::array<int32_t, 5> kZeroSkillJobs = {10000, 10100, 10110, 10111,
                                                   10112};
constexpr int32_t kSkillJobDivisor = 10000;

// CUserRemote::OnAttack 0x1577640 reads extra data for these skills
constexpr std::array<int32_t, 6> kSpecialRemoteAttackSkills = {
    42100007, 42111002, 80011050, 101000102, 101000202, 112110003};

// is_screen_center_attack_skill 0xC6CBB0, whose CP layout is not traced
constexpr std::array<int32_t, 6> kScreenCenterAttackSkills = {
    13121052, 14121052, 15121052, 80001429, 80001431, 100001283};

// CUserLocal::DoActiveSkill_Prepare 0x153C6E0 sends a position for this
constexpr int32_t kPreparePositionSkill = 14121004;

// Shoot option bit 6 is CTS NoBulletConsume (0x154A87B, 0x15840F3)
constexpr uint8_t kOptionNoBulletConsume = 0x40;

// is_davenger_job 0x471810
constexpr std::array<character::Job, 4> kDavengerJobs = {
    character::Job::kDAvenger, character::Job::kDAvenger2,
    character::Job::kDAvenger3, character::Job::kDAvenger4};

// The action word keeps the facing in bit 15
constexpr uint16_t kActionMask = 0x7FFF;
constexpr int kLeftShift = 15;
// The target byte keeps bDoomed in bit 7 and the force action below it
constexpr uint8_t kDoomedBit = 0x80;
constexpr uint8_t kLowSevenBits = 0x7F;
constexpr int kTargetCountShift = 4;
constexpr uint8_t kCountMask = 0x0F;

constexpr int64_t kPercent = 100;
constexpr int64_t kPrimaryStatFactor = 4;

constexpr std::array<stat::CharacterTemporaryStat, 3> kPadBuffs = {
    stat::CharacterTemporaryStat::kPAD, stat::CharacterTemporaryStat::kIndiePAD,
    stat::CharacterTemporaryStat::kEPAD};
constexpr std::array<stat::CharacterTemporaryStat, 3> kMadBuffs = {
    stat::CharacterTemporaryStat::kMAD, stat::CharacterTemporaryStat::kIndieMAD,
    stat::CharacterTemporaryStat::kEMAD};
constexpr std::array<stat::CharacterTemporaryStat, 2> kDamageRateBuffs = {
    stat::CharacterTemporaryStat::kDamR,
    stat::CharacterTemporaryStat::kIndieDamR};

template <size_t N>
bool Contains(const std::array<int32_t, N>& ids, const int32_t skill_id) {
  return skill_id != 0 && std::ranges::contains(ids, skill_id);
}

void DecodeTarget(net::InPacket& packet, const uint8_t hit_count,
                  AttackTarget& target) {
  target.mob_id = packet.Decode4();
  target.hit_action = packet.Decode1();
  target.foreground_action = packet.Decode1();
  target.alone = packet.Decode1();
  const uint8_t force = packet.Decode1();
  target.doomed = (force & kDoomedBit) != 0;
  target.force_action = force & kLowSevenBits;
  target.frame_index = packet.Decode1();
  target.template_id = static_cast<int32_t>(packet.Decode4());
  target.calc_damage_stat_index = packet.Decode1() & kLowSevenBits;
  target.x = static_cast<int16_t>(packet.Decode2());
  target.y = static_cast<int16_t>(packet.Decode2());
  target.prev_x = static_cast<int16_t>(packet.Decode2());
  target.prev_y = static_cast<int16_t>(packet.Decode2());
  target.delay = packet.Decode2();
  for (uint8_t hit = 0; hit < hit_count; ++hit) {
    target.damage[hit] = static_cast<int32_t>(packet.Decode4());
  }
  target.up_down_y_range = packet.Decode4();
  target.mob_crc = packet.Decode4();
}

}  // namespace

bool IsScreenCenterAttackSkill(const int32_t skill_id) {
  constexpr std::array<int32_t, 6> kScreenCenterSkills = {
      80001429, 80001431, 100001283, 13121052, 14121052, 15121052};
  return Contains(kScreenCenterSkills, skill_id);
}

bool IsSuperNovaSkill(const int32_t skill_id) {
  return Contains(kSuperNovaSkills, skill_id);
}

bool IsZeroSkill(const int32_t skill_id) {
  return skill_id != 0 &&
         std::ranges::contains(kZeroSkillJobs, skill_id / kSkillJobDivisor);
}

bool IsRushBombSkill(const int32_t skill_id) {
  return Contains(kRushBombSkills, skill_id);
}

bool IsKeydownRectMoveSkill(const int32_t skill_id) {
  return Contains(kKeydownRectMoveSkills, skill_id);
}

int32_t MaxKeydownAttacks(const KeydownHold& hold,
                          const std::chrono::steady_clock::time_point now) {
  const auto held =
      std::max(now - hold.started, std::chrono::steady_clock::duration::zero());
  return static_cast<int32_t>(held / constants::kMinKeydownAttackInterval) + 1;
}

AttackSupport GetAttackSupport(const int32_t skill_id) {
  if (IsSuperNovaSkill(skill_id) || IsRushBombSkill(skill_id) ||
      IsZeroSkill(skill_id) || Contains(kSpecialRemoteAttackSkills, skill_id) ||
      Contains(kScreenCenterAttackSkills, skill_id)) {
    return AttackSupport::kUnknownSkillLayout;
  }
  return AttackSupport::kSupported;
}

bool IsLarknessMixSkill(const int32_t skill_id) {
  return IsLarknessDigitSkill(skill_id, kLarknessMixDigit);
}

bool IsLarknessLightSkill(const int32_t skill_id) {
  return !IsSkill(skill_id, skill::SkillId::kLuminousJrSpectralLight) &&
         IsLarknessDigitSkill(skill_id, kLarknessLightDigit);
}

bool IsLarknessDarkSkill(const int32_t skill_id) {
  return !IsSkill(skill_id, skill::SkillId::kLuminousJrFlashBlink) &&
         IsLarknessDigitSkill(skill_id, kLarknessDarkDigit);
}

bool IsEquilibriumSkill(const int32_t skill_id) {
  return IsSkill(skill_id, skill::SkillId::kLuminousJrEquilibrium219) ||
         IsSkill(skill_id, skill::SkillId::kLuminousJrEquilibrium220);
}

bool IsLarknessMultiple(const int32_t skill_id, const int32_t job,
                        const stat::TemporaryStats& temporary) {
  if (!character::IsJobLine(job, character::Job::kLuminous2)) {
    return false;
  }
  using stat::CharacterTemporaryStat;
  const int32_t mode = temporary.GetReason(CharacterTemporaryStat::kLarkness);
  const bool sunfire = IsSkill(mode, skill::SkillId::kLuminousJrSunfire);
  const bool eclipse = IsSkill(mode, skill::SkillId::kLuminousJrEclipse);
  const bool equilibrium = IsEquilibriumSkill(mode);
  if ((!sunfire && !eclipse && !equilibrium) ||
      temporary.GetValue(CharacterTemporaryStat::kLarkness) == 0) {
    return false;
  }
  return IsLarknessMixSkill(skill_id) ||
         ((eclipse || equilibrium) && IsLarknessDarkSkill(skill_id)) ||
         ((sunfire || equilibrium) && IsLarknessLightSkill(skill_id));
}

size_t GetMaxAttackHits(const int32_t skill_id, const wz::SkillLevelData& skill,
                        const int32_t job,
                        const stat::TemporaryStats& temporary) {
  const auto base = static_cast<size_t>(std::max(1, skill.attack_count()));
  const size_t multiplier = IsLarknessMultiple(skill_id, job, temporary)
                                ? kLarknessLineMultiplier
                                : 1;
  return std::min(base * multiplier, kMaxAttackHits);
}

int64_t AttackRequest::TotalDamage(const AttackTarget& target) const {
  int64_t total = 0;
  for (uint8_t hit = 0; hit < hit_count; ++hit) {
    total += target.damage[hit];
  }
  return total;
}

std::string_view AttackDecodeResultName(const AttackDecodeResult result) {
  switch (result) {
    case AttackDecodeResult::kDecoded:
      return "decoded";
    case AttackDecodeResult::kMalformed:
      return "malformed";
    case AttackDecodeResult::kBoxAttack:
      return "box attack layout";
    case AttackDecodeResult::kNoBulletConsume:
      return "NoBulletConsume bullet layout (sub_CDA5F0)";
  }
  return "unknown";
}

// TryDoingMeleeAttack 0x1520C30, Zero 0x157D960, shoot and magic senders
AttackDecodeResult AttackRequest::Decode(net::InPacket& packet,
                                         const AttackType attack_type) {
  type = attack_type;
  if (type == AttackType::kShoot) {
    box_attack = packet.Decode1() != 0;
  }
  field_key = packet.Decode1();
  const uint8_t mask = packet.Decode1();
  hit_count = mask & kCountMask;
  target_count = (mask >> kTargetCountShift) & kCountMask;
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = packet.Decode1();
  if (type != AttackType::kMagic) {
    add_attack_proc = packet.Decode1();
  }
  skill_crc = packet.Decode4();
  if (skill::IsKeydownSkill(skill_id) || IsSuperNovaSkill(skill_id)) {
    keydown = packet.Decode4();
  }
  if (IsRushBombSkill(skill_id)) {
    grenade = packet.Decode4();
  }
  if (IsZeroSkill(skill_id)) {
    zero_tag = packet.Decode1();
  }
  option = packet.Decode1();
  option2 = packet.Decode1();
  if (type == AttackType::kShoot) {
    jablin = packet.Decode1();
    if (box_attack) {
      return packet.failed() ? AttackDecodeResult::kMalformed
                             : AttackDecodeResult::kBoxAttack;
    }
  }
  const uint16_t action_word = packet.Decode2();
  action = action_word & kActionMask;
  left = (action_word >> kLeftShift) != 0;
  weapon_crc = packet.Decode4();
  action_type = packet.Decode1();
  attack_speed = packet.Decode1();
  update_time = packet.Decode4();
  unknown_after_time = packet.Decode4();
  if (type == AttackType::kMelee) {
    final_attack_skill_id = static_cast<int32_t>(packet.Decode4());
    if (final_attack_skill_id > 0) {
      final_attack_option = packet.Decode1();
    }
  } else if (type == AttackType::kShoot) {
    final_attack_skill_id = static_cast<int32_t>(packet.Decode4());
    bullet_position = packet.Decode2();
    cash_bullet_position = packet.Decode2();
    shoot_range = packet.Decode1();
    if (!packet.failed() && (option & kOptionNoBulletConsume) != 0) {
      return AttackDecodeResult::kNoBulletConsume;
    }
  }
  for (uint8_t index = 0; index < target_count; ++index) {
    DecodeTarget(packet, hit_count, targets[index]);
  }
  // The senders write GetPos x / y after the targets (0x15849BB, 0x1580404)
  constexpr size_t kUserPositionBytes = 4;
  if (!packet.failed() && !IsScreenCenterAttackSkill(skill_id) &&
      packet.remaining() >= kUserPositionBytes) {
    has_user_position = true;
    user_x = static_cast<int16_t>(packet.Decode2());
    user_y = static_cast<int16_t>(packet.Decode2());
  }
  return packet.failed() ? AttackDecodeResult::kMalformed
                         : AttackDecodeResult::kDecoded;
}

int32_t GetBulletItemId(const character::CharacterData& character,
                        const AttackRequest& request) {
  if (request.type != AttackType::kShoot) {
    return 0;
  }
  const inventory::InventoryItem* bullet =
      character.inventory(inventory::InventoryType::kConsume)
          .Find(static_cast<int16_t>(request.bullet_position));
  return bullet == nullptr ? 0 : item::Base(bullet->item).item_id;
}

// CUserLocal::SetDamaged 0x150A9F0
bool HitRequest::Decode(net::InPacket& packet) {
  rand = packet.Decode4();
  update_time = packet.Decode4();
  attack_index = static_cast<int8_t>(packet.Decode1());
  element = packet.Decode1();
  damage = static_cast<int32_t>(packet.Decode4());
  // CUserLocal::SetDamagedByMobSkill 0x14D5870 writes two 0 bytes, then these
  if (attack_index == kHitBySkillObject) {
    [[maybe_unused]] const uint8_t zero_after_damage = packet.Decode1();
    calc_damage_stat_index = packet.Decode1();
    mob_skill_id = static_cast<int32_t>(packet.Decode4());
    mob_skill_level = static_cast<int32_t>(packet.Decode4());
    mob_skill_param = packet.Decode4();
    return !packet.failed();
  }
  if (!by_mob()) {
    const uint8_t first_after_damage = packet.Decode1();
    calc_damage_stat_index = packet.Decode1();
    obstacle = packet.Decode2();
    const uint8_t last = packet.Decode1();
    if (attack_index == kHitByClientTick) {
      tick_poison_high = first_after_damage;
      tick_value = obstacle;
      tick_source = last;
    }
    return !packet.failed();
  }
  [[maybe_unused]] const uint8_t unknown_after_damage = packet.Decode1();
  calc_damage_stat_index = packet.Decode1();
  template_id = static_cast<int32_t>(packet.Decode4());
  mob_id = packet.Decode4();
  left = packet.Decode1() != 0;
  power_guard_skill_id = static_cast<int32_t>(packet.Decode4());
  reflect_damage = static_cast<int32_t>(packet.Decode4());
  guard = packet.Decode1();
  const uint8_t has_reflect = packet.Decode1();
  if (has_reflect != 0 || reflect_damage > 0) {
    [[maybe_unused]] const uint8_t reflect_type = packet.Decode1();
    [[maybe_unused]] const uint32_t reflect_mob_id = packet.Decode4();
    reflect_hit_action = packet.Decode1();
    [[maybe_unused]] const uint16_t reflect_unknown_x = packet.Decode2();
    [[maybe_unused]] const uint16_t reflect_unknown_y = packet.Decode2();
    reflect_x = static_cast<int16_t>(packet.Decode2());
    reflect_y = static_cast<int16_t>(packet.Decode2());
  }
  stance = packet.Decode1();
  stance_skill_id = static_cast<int32_t>(packet.Decode4());
  return !packet.failed();
}

// CUserLocal::DoActiveSkill_Prepare 0x153C6E0
bool SkillPrepareRequest::Decode(net::InPacket& packet) {
  skill_id = static_cast<int32_t>(packet.Decode4());
  skill_level = packet.Decode1();
  const uint16_t action_word = packet.Decode2();
  action = action_word & kActionMask;
  left = (action_word >> kLeftShift) != 0;
  attack_speed = packet.Decode1();
  has_rect_move = IsKeydownRectMoveSkill(skill_id);
  if (has_rect_move) {
    rect_move_x = static_cast<int16_t>(packet.Decode2());
    rect_move_y = static_cast<int16_t>(packet.Decode2());
  }
  unknown_53496 = packet.Decode4();
  has_position = skill_id == kPreparePositionSkill;
  if (has_position) {
    x = static_cast<int16_t>(packet.Decode2());
    y = static_cast<int16_t>(packet.Decode2());
  }
  return !packet.failed();
}

AttackerStat MakeAttackerStat(const character::CharacterData& character,
                              const stat::BasicStat& basic,
                              const stat::SecondaryStat& secondary,
                              const stat::TemporaryStats& temporary) {
  const character::CharacterStat& base = character.character_stat();
  const bool has_basic = basic.level > 0;
  int32_t item_pad = 0;
  int32_t item_mad = 0;
  character.inventory(inventory::InventoryType::kEquip)
      .ForEachItem([&](const inventory::InventoryItem& entry) {
        if (entry.position >= 0) {
          return;
        }
        if (const auto* equip = std::get_if<item::ItemSlotEquip>(&entry.item)) {
          item_pad += equip->item.pad;
          item_mad += equip->item.mad;
        }
      });
  const auto buff =
      [&](const std::span<const stat::CharacterTemporaryStat> stats) {
        int32_t total = 0;
        for (const stat::CharacterTemporaryStat id : stats) {
          if (const stat::TemporaryStatEntry* entry = temporary.Get(id)) {
            total += std::max(entry->value, 0);
          }
        }
        return total;
      };
  const int64_t max_hp = has_basic ? basic.mhp : base.max_hp;
  const bool davenger = std::ranges::contains(
      kDavengerJobs, static_cast<character::Job>(base.job));
  return AttackerStat{
      .level = base.level,
      .str = has_basic ? basic.str : base.str,
      .dex = has_basic ? basic.dex : base.dex,
      .int_ = has_basic ? basic.int_ : base.int_,
      .luk = has_basic ? basic.luk : base.luk,
      .max_hp_stat = davenger
                         ? max_hp * constants::kDavengerHpPerStatNumerator /
                               constants::kDavengerHpPerStatDenominator
                         : 0,
      .pad = std::max(secondary.pad(), item_pad) + buff(kPadBuffs),
      .mad = std::max(secondary.mad(), item_mad) + buff(kMadBuffs),
      .damage_r = buff(kDamageRateBuffs)};
}

// Not CalcDamage::GetMaxDamage: every stat a line can reach, times headroom
int64_t GetProvisionalMaxDamage(const AttackerStat& attacker,
                                const wz::SkillLevelData& skill) {
  const int64_t stats = int64_t{attacker.str} + attacker.dex + attacker.int_ +
                        attacker.luk + attacker.level + attacker.max_hp_stat;
  const int64_t attack = constants::kProvisionalBareHandAttack +
                         std::max(attacker.pad, attacker.mad);
  const int64_t skill_percent =
      skill.valid() ? std::max<int64_t>(kPercent, skill.damage()) : kPercent;
  const int64_t bound = stats * kPrimaryStatFactor * attack / kPercent *
                        skill_percent / kPercent *
                        (kPercent + attacker.damage_r) / kPercent *
                        constants::kProvisionalDamageHeadroom;
  return std::clamp<int64_t>(bound, 1, constants::kMaxDamageLine);
}

AttackReach GetAttackReach(const wz::SkillLevelData& skill) {
  if (!skill.valid()) {
    return AttackReach{.x = constants::kAttackRangeX,
                       .y = constants::kAttackRangeY};
  }
  return AttackReach{
      .x = constants::kAttackRangeX +
           std::max(std::abs(skill.lt_x()), std::abs(skill.rb_x())),
      .y = constants::kAttackRangeY +
           std::max(std::abs(skill.lt_y()), std::abs(skill.rb_y()))};
}

int64_t GetMaxMobDamage(const wz::MobTemplate& mob, const int8_t attack_index) {
  int64_t attack = std::max(mob.pa_damage(), mob.ma_damage());
  if (attack_index >= 0 &&
      static_cast<size_t>(attack_index) < mob.attacks().size()) {
    const wz::MobAttackInfo& info =
        mob.attacks()[static_cast<size_t>(attack_index)];
    attack = std::max<int64_t>(attack, info.fix_damage);
  }
  attack =
      std::max(attack, int64_t{mob.level()} * constants::kMobDamagePerLevel);
  return attack * constants::kMobDamageHeadroom;
}

}  // namespace lonems::game::combat
