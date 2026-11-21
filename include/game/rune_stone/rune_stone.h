#ifndef LONEMS_GAME_RUNE_STONE_RUNE_STONE_H_
#define LONEMS_GAME_RUNE_STONE_RUNE_STONE_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/field/field_state.h"
#include "game/stat/temporary_stat.h"

namespace lonems::wz {
class FieldTemplate;
}  // namespace lonems::wz

namespace lonems::util {
class Rng;
}  // namespace lonems::util

namespace lonems::game::field {
class MobPool;
}  // namespace lonems::game::field

namespace lonems::game::rune_stone {

using RuneStoneClock = std::chrono::steady_clock;

// OnRuneStoneSkillAck 0x148C6E0 and the RuneStone.img/runeStone/<n> order
enum class RuneStoneType : int32_t {
  kSwiftness = 0,
  kRecovery = 1,
  kDecay = 2,
  kDestruction = 3,
};
// CRuneStoneMgrForClient ctor 0xC3B7B0 builds one stone per type
inline constexpr int32_t kRuneStoneTypeCount = 4;

// CUserLocal::OnRuneStoneUseAck 0x14AF3F0 result, KMST ERuneResultType
enum class RuneResultType : int32_t {
  kDataMissMatch = 0,
  kPreoccupied = 1,
  kWaitToUseRune = 2,
  kCanNotUse = 3,
  kUnderRequiredLevel = 4,
  kSuccess = 5,
};

// OnRuneStoneAppear 0xC3B730 index -> m_aRST, the field's only stone
inline constexpr int32_t kRuneStoneSlot = 0;
// CUserRemote::OnRuneStoneAction 0x1570E70: 0 plays action 40
inline constexpr int32_t kNoRuneVehicle = 0;
// OnRuneStoneDisappear 0xC39BA0: no CUserLocal id, so no one gets the fade
inline constexpr uint32_t kNoRuneStoneLiberator = 0;

// v176 RuneStone.img runeStone/%d/appear/msgFont, v162.4 has no msgFont
inline constexpr std::string_view kRuneStoneAppearMessage =
    "A rune has appeared! Release and command its powers.";
// msgFont fontNameType -> get_font_name_type 0x63F730 StringPool 12671
inline constexpr int32_t kRuneStoneAppearFontNameType = 3;
// msgFont fontSize -> OnProgressMessage_Font 0xB50CC0 IWzFont size
inline constexpr int32_t kRuneStoneAppearFontSize = 15;
// msgFont fontColorType -> get_font_color_type 0x63D5C0 0xFF00FF00
inline constexpr int32_t kRuneStoneAppearFontColorType = 20;
// OnRuneStoneUseAck 0x14AF3F0 passes 0 for the client's own rune notices
inline constexpr int32_t kRuneStoneMessageFadeOutDelay = 0;

// One stone a field shows, CRuneStoneForClient m_eType, m_ptPos, m_bFlip
struct RuneStone {
  RuneStoneType type = RuneStoneType::kSwiftness;
  int32_t x = 0;
  int32_t y = 0;
  bool flip = false;
};

// The arrow prompt of the user who holds a stone
struct RuneStonePrompt {
  uint32_t character_id = 0;
  RuneStoneClock::time_point started;
  RuneStoneClock::time_point deadline;
};

// CP 711 from CRuneStoneMgrForClient::FindRuneStone 0xC3B140
struct RuneStoneUseRequest {
  // m_aRST index, kRuneStoneSlot for the only stone
  int32_t index = 0;
  int32_t type = 0;
};

// One user's rune session state, never saved
struct RuneStoneUse {
  // A failed or timed out prompt locks the next use until then
  RuneStoneClock::time_point retry_until;
  // LP 702 opened one rune attack until then
  RuneStoneClock::time_point attack_until;
};

// Whether a field spawns stones on its own, and its lowest mob level
struct RuneStoneField {
  bool enabled = false;
  int32_t mob_level = 0;
};

// A rune buff's Skill.wz stats, the most any rune sets
inline constexpr size_t kMaxRuneStoneBuffStats = 5;
struct RuneStoneBuff {
  std::array<stat::TemporaryStatEntry, kMaxRuneStoneBuffStats> stats{};
  size_t count = 0;

  [[nodiscard]] std::span<const stat::TemporaryStatEntry> entries() const {
    return std::span(stats).first(count);
  }
};

[[nodiscard]] bool IsRuneStoneType(int32_t value);
[[nodiscard]] std::string_view RuneStoneTypeName(RuneStoneType type);
// Not an instance or town, gens of non-boss mobs in the WZ levels, a floor
[[nodiscard]] RuneStoneField CheckRuneStoneField(
    const wz::FieldTemplate& field_template, const field::MobPool& mobs,
    bool instance);
// A random point on a wide floor foothold, nullopt when the field has none
[[nodiscard]] std::optional<field::FieldPoint> PickRuneStonePoint(
    const wz::FieldTemplate& field_template, util::Rng& rng);
// CUser::IsOnLadderOrRope 0x4A1C10 from the server's last position
[[nodiscard]] bool IsOnLadderOrRope(const wz::FieldTemplate& field_template,
                                    int32_t x, int32_t y, uint16_t foothold);
// The Skill.wz 8000 buff each type gives
[[nodiscard]] int32_t GetRuneStoneBuffSkill(RuneStoneType type);
// OnRuneStoneSkillAck 0x148C6E0 DoActiveSkill id, 0 for a type with none
[[nodiscard]] int32_t GetRuneStoneAttackSkill(RuneStoneType type);
// is_rune_attack_skill 0xC6F500: GetSkillLevel gives them 1 when liberated
[[nodiscard]] bool IsRuneLiberateSkill(int32_t skill_id);
// The buff skill's level 1 stats for its Skill.wz time
[[nodiscard]] RuneStoneBuff MakeRuneStoneBuff(
    RuneStoneType type, stat::TemporaryStatClock::time_point now);

}  // namespace lonems::game::rune_stone

#endif  // LONEMS_GAME_RUNE_STONE_RUNE_STONE_H_
