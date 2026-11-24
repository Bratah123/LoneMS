#ifndef LONEMS_GAME_FAMILIAR_FAMILIAR_H_
#define LONEMS_GAME_FAMILIAR_FAMILIAR_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "game/character/character_records.h"

namespace lonems::net {
class InPacket;
}  // namespace lonems::net

namespace lonems::wz {
struct FamiliarSkill;
struct FamiliarTemplate;
}  // namespace lonems::wz

namespace lonems::game::mob {
class Mob;
}  // namespace lonems::game::mob

namespace lonems::game::familiar {

using FamiliarClock = std::chrono::steady_clock;

inline constexpr int32_t kBoosterPackItem = 5220084;
// CUIFamiliarBoosterPack::OnBoosterPackResult 0xE1BA75 -> three card IDs
using BoosterPackCards = std::array<int32_t, 3>;

// CUser ctor 0x147DAF3 sets +0xBB2C, so the only slot is 0
inline constexpr uint8_t kFamiliarSlot = 0;
// CFamiliar::SetVitality 0x738040: total vitality is 300 fatigue per orb
inline constexpr uint32_t kFamiliarVitalityPerOrb = 300;
// Strings 9186 / 9187: re-registering stops at 3 orbs
inline constexpr uint16_t kMaxFamiliarVitality = 3;
// FamiliarToolTip_UpdateFatigueAndDraw 0x73E890: 10 per orb every 20 s
inline constexpr int64_t kFamiliarFatigueHealPerOrb = 10;
inline constexpr int64_t kFamiliarFatigueHealStepSeconds = 20;
// CWvsContext::SendFamiliarRegisterRequest 0x168F6C0 CanSendExclRequest(500)
inline constexpr std::chrono::milliseconds kFamiliarRegisterInterval{500};
// CP 240 gate at 0x112DBA0, 5000 ms since CWvsContext+8764
inline constexpr std::chrono::milliseconds kFamiliarSummonInterval{5000};
// Strings 9173 / 9174: a name is 4 to 12 bytes
inline constexpr size_t kFamiliarNameMinBytes = 4;
inline constexpr size_t kFamiliarNameMaxBytes = 12;
// Familiar_TryAttack 0x73C130 returns when attackCount passes 15
inline constexpr size_t kMaxFamiliarAttackLines = 15;
// The most targets a CP 526 holds, above every FamiliarSkill targetCount
inline constexpr size_t kMaxFamiliarAttackTargets = 15;
// CFamiliar::UpdateAttack 0x73DD40: search rect is 40 px above and below
inline constexpr int32_t kFamiliarSearchRangeY = 40;
// CP 240 mode byte, 0x16AC610
inline constexpr uint8_t kFamiliarSummonMode = 1;
// CP 240 gate at 0x112DBA0: 5964 "Cannot be done in the current map"
inline constexpr int32_t kFamiliarBlockedFieldType = 36;
// Item/Consume/0287.img: every card is one item of a 1 slotMax stack
inline constexpr int32_t kFamiliarCardCount = 1;

// What one CP 527 may apply of the familiar's passive
enum class FamiliarPassiveGrant : uint8_t {
  kNone,
  kBuffsOnly,
  kFull,
};

struct FamiliarPassiveGate {
  // When a CP 527 may next apply the passive's one-off effects
  FamiliarClock::time_point next_at;
  // LP 518 restarts the client's timer, so the next CP 527 only sets buffs
  bool buffs_pending = false;

  // Spends the grant of a CP 527 that arrived at now
  [[nodiscard]] FamiliarPassiveGrant Take(const FamiliarClock::time_point now) {
    const bool due = now >= next_at;
    if (!due && !buffs_pending) {
      return FamiliarPassiveGrant::kNone;
    }
    buffs_pending = false;
    return due ? FamiliarPassiveGrant::kFull : FamiliarPassiveGrant::kBuffsOnly;
  }
};

// Client CFamiliar, the live summoned familiar. Fatigue stays on the record
struct Familiar {
  uint32_t familiar_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  uint8_t move_action = 0;
  uint16_t foothold = 0;
  FamiliarClock::time_point last_single_attack;
  FamiliarClock::time_point last_skill_attack;
  FamiliarPassiveGate passive;
  // A fatigue change the next throttled LP 519 still has to show
  bool fatigue_update_pending = false;
};

// CWvsContext::SendFamiliarSummonRequest 0x16AC610
struct FamiliarSummonRequest {
  uint32_t familiar_id = 0;
  uint8_t mode = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// Familiar_TrySingleTargetAttack 0x73BCE0
struct FamiliarSingleTargetAttackRequest {
  uint8_t slot = 0;
  uint32_t familiar_id = 0;
  uint8_t field_key = 0;
  uint8_t left = 0;
  uint32_t mob_id = 0;
  uint32_t hit_action = 0;
  uint32_t delay = 0;
  uint32_t damage = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// One ATTACKINFO of Familiar_TryAttack 0x73C130
struct FamiliarAttackTarget {
  uint32_t mob_id = 0;
  uint32_t hit_action = 0;
  std::array<uint32_t, kMaxFamiliarAttackLines> damage{};
};

// Familiar_TryAttack 0x73C130
struct FamiliarAttackRequest {
  uint8_t slot = 0;
  uint32_t familiar_id = 0;
  uint8_t field_key = 0;
  uint32_t skill_id = 0;
  uint8_t left = 0;
  size_t target_count = 0;
  size_t line_count = 0;
  std::array<FamiliarAttackTarget, kMaxFamiliarAttackTargets> targets{};
  uint32_t skill_crc = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
  [[nodiscard]] std::span<const FamiliarAttackTarget> target_list() const {
    return std::span(targets).first(target_count);
  }
};

// Familiar_SendSkillPacket 0x73A9F0
struct FamiliarSkillRequest {
  uint8_t slot = 0;
  uint32_t familiar_id = 0;
  uint8_t field_key = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CFamiliar::SetVitality 0x738040: fatigue held before the familiar stops
[[nodiscard]] uint32_t GetFamiliarTotalVitality(
    const character::FamiliarRecord& record);
// FamiliarRecord_IsExpired 0x6AC8E0. date_expire 0 never expires
[[nodiscard]] bool IsFamiliarExpired(const character::FamiliarRecord& record,
                                     int64_t now_millis);
// FamiliarToolTip_UpdateFatigueAndDraw 0x73E890. True when it changed fatigue
[[nodiscard]] bool HealFamiliarFatigue(character::FamiliarRecord& record,
                                       int64_t now_millis);
// The record of a first card, or the one a card makes of an expired familiar
void ResetFamiliarRecord(character::FamiliarRecord& record,
                         uint32_t familiar_id, int64_t now_millis);
// Strings 9173 / 9174 and the curse filter of the LP 631 naming dialog
[[nodiscard]] bool IsValidFamiliarName(std::string_view name);
// CFamiliar::GetSkillInfoCrc 0xC746B0: seed 162, the skill's dwords in order
[[nodiscard]] uint32_t GetFamiliarSkillCrc(const wz::FamiliarSkill& skill);
// CFamiliar::CalcAttackDamage 0x7397F0 top roll. CP 525 also allows fixedDamage
[[nodiscard]] int64_t GetFamiliarMaxDamage(const wz::FamiliarTemplate& familiar,
                                           const mob::Mob& mob, int32_t job,
                                           bool single_target);

}  // namespace lonems::game::familiar

#endif  // LONEMS_GAME_FAMILIAR_FAMILIAR_H_
