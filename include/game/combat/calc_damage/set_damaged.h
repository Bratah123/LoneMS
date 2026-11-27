#ifndef LONEMS_GAME_COMBAT_CALC_DAMAGE_SET_DAMAGED_H_
#define LONEMS_GAME_COMBAT_CALC_DAMAGE_SET_DAMAGED_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/combat/calc_damage/calc_damage_mob.h"

namespace lonems::game::stat {
class TemporaryStats;
struct EquippedItems;
struct EquipUpgradeCounts;
}  // namespace lonems::game::stat

namespace lonems::game::skill {
class SkillValues;
}  // namespace lonems::game::skill

namespace lonems::wz {
class MobTemplate;
struct MobAttackInfo;
}  // namespace lonems::wz

namespace lonems::game::combat {

// Distinct props one defense option ZMap keeps (9 parts of 6 lines at most)
inline constexpr size_t kMaxDefenseOptionEntries = 16;
// The client rolls each entry on its global CRand32, so the server lists
// every outcome of at most this many rolls
inline constexpr size_t kMaxDefenseOptionRolls = 8;
inline constexpr size_t kMaxSetDamagedOutcomes = size_t{1}
                                                 << kMaxDefenseOptionRolls;

// One ZMap<long, long, long> entry: the prop and the summed amount
struct DefenseOptionEntry {
  int32_t prop = 0;
  int32_t value = 0;
};

// The ZMap ApplyDefenseOption 0x149B1C0 fills: prop -> summed amount
class DefenseOptionMap {
 public:
  // ZMap::Insert 0x5B5A20 adds to an existing prop in place
  void Add(int32_t prop, int32_t value);
  // GetNext 0x6AAAC0 order: bucket ror(prop, 5) % 31, newest key first
  [[nodiscard]] size_t Ordered(
      std::span<DefenseOptionEntry, kMaxDefenseOptionEntries> out) const;
  [[nodiscard]] size_t size() const { return count_; }
  [[nodiscard]] bool overflow() const { return overflow_; }

 private:
  std::array<DefenseOptionEntry, kMaxDefenseOptionEntries> entries_{};
  size_t count_ = 0;
  bool overflow_ = false;
};

// ignoreDAM(r) of ApplyDefenseOption 0x149B1C0, ApplyNebuliteDefenseOption
struct DefenseOptions {
  DefenseOptionMap line_flat;
  DefenseOptionMap line_rate;
  DefenseOptionMap socket_flat;
  DefenseOptionMap socket_rate;

  [[nodiscard]] size_t roll_count() const;
  [[nodiscard]] bool overflow() const;
};

// The two passes over the real normal parts 1, 5 .. 10, 50 and 51
[[nodiscard]] DefenseOptions MakeDefenseOptions(
    const stat::EquippedItems& equipped, int32_t field_type);

// What CUserLocal::SetDamaged 0x150A9F0 reads after the MvP call
struct SetDamagedUser {
  int32_t job = 0;
  // GW_CharacterStat nHP, nMHP and nMP (_ZtlSecureGet_nMP 0x53C090)
  int32_t hp = 0;
  int32_t max_hp = 0;
  int32_t mp = 0;
  // CharacterData nMoney, what GetMesoGuardReduce caps the reduce by
  int64_t money = 0;
  // PassiveSkillData +444, the damage share the shield absorbs
  int32_t psd_dam_absorb_shield_r = 0;
  // The user's position, which SetDamaged measures Iron Body's range from
  int32_t x = 0;
  int32_t y = 0;
  // CField +860 (Map.wz fieldLimit) and +856 (the field type)
  uint32_t field_limit = 0;
  int32_t field_type = 0;
  // PassiveSkillData nTERr (+112) and nIMDr (+128)
  int32_t psd_ter_r = 0;
  int32_t psd_imd_r = 0;
  // CSkillInfo::GetMultilateralBuff 0xCE1670 type 1, Xenon only
  int32_t multilateral_resistance = 0;
  // SecondaryStat +7272 (nIncTerR), the item option TER rate
  int32_t inc_ter_r = 0;
  // SecondaryStat +3356 (cDefenseAtt), the element CalcBuffDefenseAttr reads
  uint8_t defense_att = 0;
  // CharacterData::GetItem(1, -10) holds an item
  bool shield_slot_item = false;
  // is_vehicle 0x471CB0 of the riding vehicle
  bool riding_vehicle = false;
  // get_weapon_type 0x5B4DB0 of the worn weapon and of the shield slot item
  int32_t weapon_type = 0;
  int32_t sub_weapon_type = 0;
  const stat::TemporaryStats* temporary = nullptr;
  const CalcDamageSkillSource* skills = nullptr;
  const DefenseOptions* defense = nullptr;
  const stat::EquipUpgradeCounts* equip_upgrade = nullptr;
  // The hook values and the steady ms of the hit, for the 5120011 gate
  const skill::SkillValues* skill_values = nullptr;
  int64_t steady_ms = 0;
  // GetBlossomBarrierDamageReduce: the top x of the areas over the user
  int32_t blossom_barrier_x = 0;
};

// The CMob members SetDamaged reads besides its MobStat damage values
struct SetDamagedMob {
  const wz::MobTemplate* mob_template = nullptr;
  int32_t template_id = 0;
  // MobStat +384, n of mob stat 22 Blind
  int32_t blind = 0;
  // CMob::IsBossMob 0x4DB9C0
  bool boss = false;
  // The live mob's position, unknown for a mob the server no longer has
  bool has_position = false;
  int32_t x = 0;
  int32_t y = 0;
  // ProcessAttack 0xAEA430 a13, DamageSharingInfo +28 once +24 is set
  int32_t damage_share_count = 0;
};

// Why a hit's CP 111 damage is not one the server can compute
enum class SetDamagedSupport : uint8_t {
  kExact,
  // P/MDamageForMvP read an input the port refuses
  kMvP,
  // CheckMissByEtc 0x14989C0 reads the Dojang state in field type 19
  kDojangField,
  // More defense option props or rolls than the outcome list holds
  kDefenseOptions,
  // IllusionStep on a Phantom needs the stolen skill list
  kPhantomIllusionStep,
};
[[nodiscard]] std::string_view SetDamagedSupportName(SetDamagedSupport support);

// The CP 111 damages SetDamaged can send for one MvP result
struct SetDamagedResult {
  SetDamagedSupport support = SetDamagedSupport::kExact;
  // v344: a miss check, a guard or a damage of 0 or less
  bool missed = false;
  // v372, the guard byte CP 111 carries
  bool guard = false;
  bool deadly = false;
  // v361, the Shield Mastery block of a Page line
  bool page_guard = false;
  // v365, what GetAddEvasionBySkill 0xD081C0 wrote, CP 111's last u32
  int32_t evasion_skill_id = 0;
  // CheckMissByAddEvasionSkill 0x1498630's roll passed, nullopt if not ported
  std::optional<bool> add_evasion_rolled = false;
  // v374, the attack element CalcBuffDefenseAttr reads and CP 111 carries
  int32_t element = 0;
  // One per outcome of the defense option rolls, sorted and distinct
  std::array<int32_t, kMaxSetDamagedOutcomes> damages{};
  // v214 of each outcome, the damage before CalcBuffDefenseAttr
  std::array<int32_t, kMaxSetDamagedOutcomes> before_attr{};
  size_t damage_count = 0;

  [[nodiscard]] std::span<const int32_t> view() const {
    return std::span(damages).first(damage_count);
  }
  [[nodiscard]] bool Allows(int32_t damage) const;
  [[nodiscard]] int32_t lowest() const;
  [[nodiscard]] int32_t highest() const;
  // v214 of the outcome that sends the damage, the damage itself otherwise
  [[nodiscard]] int32_t BeforeAttrOf(int32_t damage) const;
};

// Why GetMobHitLoss may take more HP than the client counts off
enum class MobHitLossSupport : uint8_t {
  kExact,
  // v367 off jobs 110 to 112 needs is_powerguard_applied 0xCDFF80, unported
  kPowerGuard,
  // 5120011's roll passed with no SkillValues to read its cooldown from
  kViperRevenge,
  // v344 compares the SSFShootingAttack reason with a global not traced
  kSsfShootingAttack,
};
[[nodiscard]] std::string_view MobHitLossSupportName(MobHitLossSupport support);

// The CP 111 damage the HP and MP split starts from
struct MobHitLossInput {
  // v265, the damage CP 111 carries
  int32_t damage = 0;
  // v214, SetDamagedResult::BeforeAttrOf
  int32_t before_attr = 0;
  // v374, SetDamagedResult::element
  int32_t element = 0;
  // v363, the reduce P/MDamageForMvP returned for Meso Guard
  int32_t meso_guard = 0;
  // MobAttackInfo +216 (mpBurn) of a hit that landed
  int32_t mp_burn = 0;
  // The hit's SetDamaged randoms, value[3] rolls 5120011
  const MobHitRandoms* randoms = nullptr;
};

// SetDamaged 0x150A9F0's v247 and Magic Guard split of one hit
struct MobHitLoss {
  MobHitLossSupport support = MobHitLossSupport::kExact;
  // v247, what the guards and shields take before any HP or MP
  int32_t reduced = 0;
  // The PowerTransferGauge share inside reduced (0x150D0B4)
  int32_t power_transfer = 0;
  // HIDWORD(v330), the MP Magic Guard (or 27000003 / 12000024) takes
  int32_t mp = 0;
  // What is left of the CP 111 damage after v247 and the MP
  int32_t hp = 0;
  // The MP an mpBurn attack takes, which CP 111 sends as damage 1
  int32_t mp_burned = 0;
  // The mesos Meso Guard's reduce costs, which no packet carries
  int64_t meso_cost = 0;
  // 0x150D2ED took the 5120011 share past its cooldown
  bool viper_revenge = false;
  // 5310009 or 41120010 passed is_powerguard_applied, its reduce took it all
  bool counter = false;
};
// SetDamaged 0x150BCE9 adds no reflect for it, its reduce takes the whole hit
[[nodiscard]] bool IsCounterGuardSkill(int32_t skill_id);
[[nodiscard]] MobHitLoss GetMobHitLoss(const SetDamagedUser& user,
                                       const SetDamagedMob& mob,
                                       const MobHitLossInput& input);
// The split of a hit the replay did not match, its damage taken as v214
[[nodiscard]] MobHitLoss GetUnreplayedMobHitLoss(const SetDamagedUser& user,
                                                 const SetDamagedMob& mob,
                                                 int32_t damage,
                                                 int32_t mp_burn);
// CUserLocal::GetAchillesReduce 0x149A050
[[nodiscard]] int32_t GetAchillesReduce(const SetDamagedUser& user,
                                        int32_t damage);

struct ClientTickUser {
  int32_t job = 0;
  const stat::TemporaryStats* temporary = nullptr;
  const CalcDamageSkillSource* skills = nullptr;
  bool mirrored_target_out = false;
};

[[nodiscard]] int32_t ClientTickDamReduce(const ClientTickUser& user,
                                          int32_t damage);
[[nodiscard]] MobHitLoss ClientTickHitLoss(const ClientTickUser& user,
                                           int32_t damage);

// get_resistance 0xC744C0: MagicResistance n for the attack's element
[[nodiscard]] int32_t GetResistance(int32_t magic_resistance, int32_t element);
// get_magic_attack_element_attribute 0xAF89B0 of Mob.wz elemAttr
[[nodiscard]] int32_t GetMobAttackElement(std::string_view elem_attr);
// CalcDamage::GetAddEvasionBySkill 0xD081C0, skill_id the a6 it writes
[[nodiscard]] int32_t GetAddEvasionBySkill(const SetDamagedUser& user,
                                           int32_t& skill_id,
                                           bool& unsupported);
// CUserLocal::CalcBuffDefenseAttr 0x14884F0
[[nodiscard]] int32_t CalcBuffDefenseAttr(int32_t element, int32_t damage,
                                          uint8_t defense_att,
                                          int32_t defense_att_n);
// CalcDamage_ApplyDamageByEquipUpgrade 0x95C9F0 a3 0, nullopt when unchanged
[[nodiscard]] std::optional<int32_t> GetEquipUpgradeDefendDamage(
    int32_t template_id, const stat::EquipUpgradeCounts* counts, int32_t damage,
    int32_t max_hp);

// CUserLocal::SetDamaged 0x150A9F0 from the MvP result to CP 111's damage
[[nodiscard]] SetDamagedResult SetDamaged(const MobDamage& mvp,
                                          const MobHitRandoms& randoms,
                                          const MobHitAttack& attack,
                                          const wz::MobAttackInfo* attack_info,
                                          const SetDamagedUser& user,
                                          const SetDamagedMob& mob);

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_CALC_DAMAGE_SET_DAMAGED_H_
