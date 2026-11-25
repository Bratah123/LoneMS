#ifndef LONEMS_GAME_COMBAT_ACTIVE_SKILL_CONSUME_H_
#define LONEMS_GAME_COMBAT_ACTIVE_SKILL_CONSUME_H_

#include <chrono>
#include <cstdint>
#include <string_view>

namespace lonems::game::character {
class CharacterData;
}  // namespace lonems::game::character

namespace lonems::game::stat {
class SecondaryStat;
class TemporaryStats;
struct BasicStat;
struct PassiveSkillData;
}  // namespace lonems::game::stat

namespace lonems::game::combat {

// What CUserLocal::CheckConsumeForActiveSkill 0x14C1210 returns
enum class ConsumeResult : int32_t {
  kOk = 1,
  // Not learned, a passive id, or Enrage with no orb
  kNotUsable = 2,
  kNoHp = 3,
  kNoMp = 4,
  kNoMoney = 5,
  kNoComboOrb = 6,
  kNoSurplusSupply = 7,
  kNoSoulMp = 8,
  kNoAranCombo = 9,
  kNoItem = 10,
};
[[nodiscard]] std::string_view ConsumeResultName(ConsumeResult result);

// Client state the server lacks, each default as before the client sets it
struct ConsumeContext {
  // a6, CUserLocal::GetFarmPSDX(72000003): a percent off the MP cost
  int32_t farm_psd_x = 0;
  // a9, CUserLocal +0xD2CC: the Aran combo the client counts
  int32_t aran_combo = 0;
  // a10: a user clone repeats the skill, which costs it no MP
  bool user_clone = false;
  // CUserLocal::IsTagPossible 0x1530A40, a Zero skill that tags for free
  bool zero_tag_possible = false;
  // CAvatar::GetMechanicMode 0x4A2120
  int32_t mechanic_mode = 0;
  // CUserLocal +0x838, set while Rocket Booster waits to launch
  bool rocket_booster_ready = false;
  // The Flame Wizard spirit the user summoned, 0 for none
  int32_t flame_spirit_summon_skill_id = 0;
  // False keeps a keydown skill's MP, for a repeat the server charges
  bool zero_keydown_mp = true;
  // A held keydown's attack, whose CP 231 already checked and paid powerCon
  bool keydown_power_paid = false;
  std::chrono::steady_clock::time_point now;
};

// The cost to pay once a request is accepted
struct ActiveSkillConsume {
  ConsumeResult result = ConsumeResult::kNotUsable;
  int32_t hp = 0;
  int32_t mp = 0;
  // moneyCon, checked only, as the client pays no money
  int32_t money = 0;
  // itemCon and itemConNo, which the server takes from the item's tab
  int32_t item_id = 0;
  int32_t item_count = 0;
  // forceCon a full viper gauge pays in place of the MP, 0 otherwise
  int32_t force = 0;
  // The combo ConCombo 0x14BB4E0 spends after the cast, 0 under ComboUnlimited
  int32_t combo = 0;
  // A soul skill's soulmpCon, which the server takes from the gauge
  int32_t soul_mp = 0;
  // A Xenon skill's powerCon, which the server takes from SurplusSupply
  int32_t power = 0;

  [[nodiscard]] bool ok() const { return result == ConsumeResult::kOk; }
};

// CUserLocal::CheckConsumeForActiveSkill 0x14C1210, the costs a7 a8 null pay
[[nodiscard]] ActiveSkillConsume CheckConsumeForActiveSkill(
    const character::CharacterData& character, const stat::BasicStat& basic,
    const stat::SecondaryStat& secondary, const stat::TemporaryStats& temporary,
    const stat::PassiveSkillData& psd, int32_t skill_id, int32_t skill_level,
    const ConsumeContext& context);

// get_required_combo_count 0xCDFDD0 outside PvP, 0 when not learned
[[nodiscard]] int32_t GetRequiredComboCount(
    const character::CharacterData& character,
    const stat::TemporaryStats& temporary, int32_t skill_id);

// is_teleport_skill 0xC6B840
[[nodiscard]] bool IsTeleportSkill(int32_t skill_id);

// is_soul_mp_skill 0xC70950 on get_novice_skill_from_race
[[nodiscard]] bool IsSoulMpSkill(int32_t skill_id);

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_ACTIVE_SKILL_CONSUME_H_
