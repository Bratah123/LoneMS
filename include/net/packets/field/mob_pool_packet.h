#ifndef LONEMS_NET_PACKETS_FIELD_MOB_POOL_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_MOB_POOL_PACKET_H_

#include <chrono>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "game/field/move_path.h"
#include "game/mob/escort.h"
#include "game/mob/mob.h"
#include "game/mob/mob_casting_bar.h"
#include "game/mob/mob_teleport.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"

namespace lonems::net::packets::mob_pool {

// CMobPool::OnMobEnterField 0xAF63D0
[[nodiscard]] OutPacket MobEnterField(const game::mob::Mob& mob,
                                      game::mob::MobAppearType appear);

// CMobPool::OnMobLeaveField 0xAF5E10
[[nodiscard]] OutPacket MobLeaveField(uint32_t object_id,
                                      game::mob::MobLeaveType leave_type);

// CMob::ProcessStatSet 0xAED1F0 u16 delay -> UpdateAffectedSkillList
inline constexpr uint16_t kMobStatSetNoDelay = 0;
// CMovePath::SetStatChangedPoint 0xB393F0: attr 12 element holds it (inferred)
inline constexpr uint8_t kMobStatMoveChangeSet = 1;
inline constexpr uint8_t kMobStatMoveChangeReset = 0;

// CMob::OnStatSet 0xAEE890 -> CMob::ProcessStatSet 0xAED1F0
[[nodiscard]] OutPacket MobStatSet(const game::mob::Mob& mob,
                                   const game::mob::MobStatFlags& flags,
                                   game::mob::MobStatClock::time_point now);

// CMob::OnStatReset 0xAEE8E0 -> ProcessStatReset 0xAEDCD0. Bit 62 Burned stays
[[nodiscard]] OutPacket MobStatReset(const game::mob::Mob& mob,
                                     const game::mob::MobStatFlags& flags);

// CMob::OnHPIndicator 0xAE90E0 through CMobPool::OnMobPacket 0xAF2080
inline constexpr int32_t kHiddenMobHpTag = 0;
[[nodiscard]] field::MobHpTag MobHpTagOf(const game::mob::Mob& mob, int32_t hp);
[[nodiscard]] OutPacket MobHpIndicator(const game::mob::Mob& mob);

[[nodiscard]] OutPacket MobSuspendReset(uint32_t object_id);
// One attack index per set bit of Mob::blocked_attacks
[[nodiscard]] OutPacket MobAttackBlock(uint32_t object_id,
                                       uint32_t blocked_attacks);

[[nodiscard]] OutPacket MobSpeaking(uint32_t object_id, uint32_t speak_index,
                                    uint32_t string_index);

// CMob::OnAffected 0xAB8F60 delay before the affected effect plays
inline constexpr int16_t kMobAffectedNoDelay = 0;

// CMob::OnAffected 0xAB8F60. A mob skill's affected effect, nothing else
[[nodiscard]] OutPacket MobAffected(uint32_t object_id, int32_t skill,
                                    int32_t level);
// CMob::OnAffected 0xAB8F60 for a user skill: its Skill.wz mob effect
[[nodiscard]] OutPacket MobAffectedByUserSkill(uint32_t object_id,
                                               int32_t skill, int32_t level);

// CMob::OnStealEffect 0xABB8F0 plays 4201004/affected over the mob
[[nodiscard]] OutPacket MobStealEffect(uint32_t object_id);

// CMob::OnCatchEffect 0xAAE180 second u8: nonzero delays the effect 270 ms
inline constexpr uint8_t kCatchEffectImmediate = 0;

// ShowCatchEffect 0xAA8B90 draws BasicEff Catch/Success, or Catch/Fail
[[nodiscard]] OutPacket MobCatchEffect(uint32_t object_id, bool success);

// CMob::OnDamaged 0xAE9030 type byte
enum class MobDamagedType : uint8_t {
  kShown = 0,
  kHpOnly = 2,
};

// CMob::OnDamaged 0xAE9030. A negative amount draws a heal number
[[nodiscard]] OutPacket MobDamaged(
    const game::mob::Mob& mob, int32_t amount,
    MobDamagedType type = MobDamagedType::kShown);

// CMob::OnMobAttackedByMob 0xAE1910. Attack -1 is a body touch
[[nodiscard]] OutPacket MobAttackedByMob(uint32_t object_id, int8_t attack,
                                         int32_t damage,
                                         int32_t attacker_template_id,
                                         bool left);

// CMobPool::OnMobChangeController 0xAF66E0. Never sends the option 2 seeds
[[nodiscard]] OutPacket MobChangeController(
    const game::mob::Mob& mob, game::mob::MobControllerLevel level);

// CMob::OnCtrlAck 0xAC3530 skill command 0 means no skill is cast next
inline constexpr uint8_t kNoMobSkillCommand = 0;
// CMob::OnCtrlAck 0xAC3530 skill level sent with no skill command
inline constexpr uint8_t kNoMobSkillLevel = 0;
// CMob::OnCtrlAck 0xAC3530 appends a forced attack only when nonzero
inline constexpr int32_t kNoForcedAttack = 0;

// The controller's skill choice that CMob::OnCtrlAck 0xAC3530 applies
struct MobCtrlAckInfo {
  uint16_t ctrl_sn = 0;
  bool next_attack_possible = false;
  uint8_t skill_command = kNoMobSkillCommand;
  uint8_t skill_level = kNoMobSkillLevel;
  int32_t forced_attack_index = kNoForcedAttack;
};

// CMob::OnCtrlAck 0xAC3530
[[nodiscard]] OutPacket MobCtrlAck(const game::mob::Mob& mob,
                                   const MobCtrlAckInfo& ack);

[[nodiscard]] OutPacket MobNextAttack(uint32_t object_id, int32_t attack_index);
[[nodiscard]] OutPacket MobSetAfterAttack(uint32_t object_id,
                                          int16_t attack_index,
                                          uint32_t trigger_action,
                                          uint8_t left);
[[nodiscard]] OutPacket MobForcedAction(uint32_t object_id);

struct MobCastingBarStartInfo {
  uint32_t style = 0;
  std::chrono::milliseconds casting{};
  uint8_t gauge_type = 0;
  bool hide_bar = false;
};

struct MobCastingBarEndInfo {
  bool success = false;
  game::mob::MobCastingFollowUpKind kind =
      game::mob::MobCastingFollowUpKind::kNone;
  int32_t attack_index = 0;
  int32_t skill_id = 0;
  int32_t skill_level = 0;
};

[[nodiscard]] MobCastingBarStartInfo MobCastingBarStartOf(
    std::chrono::milliseconds casting, bool hide_bar);
[[nodiscard]] OutPacket MobCastingBarStart(uint32_t object_id,
                                           const MobCastingBarStartInfo& start);
[[nodiscard]] OutPacket MobCastingBarEnd(uint32_t object_id,
                                         const MobCastingBarEndInfo& end);
[[nodiscard]] OutPacket MobForcedSkillAction(uint32_t object_id, int32_t skill,
                                             int32_t level);

// The CP 641 fields that CMob::OnMove 0xAE8840 reads back
struct MobMoveInfo {
  uint8_t flags = 0;
  uint8_t action = 0;
  uint32_t target_info = 0;
  std::span<const std::pair<int16_t, int16_t>> multi_target;
  std::span<const int16_t> rand_times;
  bool unknown_after_path = false;
};

// CMob::OnMove 0xAE8840. The path goes without the keypad and rect trailer
[[nodiscard]] OutPacket MobMove(uint32_t object_id, const MobMoveInfo& move,
                                const game::field::MovePath& path);

// CMob::OnSpecialEffectBySkill 0xAD56F0 (LP 773): the skill's special UOL
[[nodiscard]] OutPacket MobSpecialEffectBySkill(uint32_t object_id,
                                                int32_t skill_id,
                                                uint32_t character_id,
                                                uint16_t delay);

// CMob::OnTimeResist 0xAD5A40: each viewer's resist effect, a chat line
[[nodiscard]] OutPacket MobTimeResist(uint32_t object_id, int32_t skill_id,
                                      uint16_t seconds, uint32_t character_id);

// CMob::OnDamageShareInfoToLocal 0xAAEA60: the reporter's inside and count
[[nodiscard]] OutPacket MobDamageShareInfoToLocal(
    uint32_t object_id, const game::mob::DamageShareReport& report);

// CMob::OnDamageShareInfoToRemote 0xAAEAA0: u8 count -> DamageSharingInfo +28
[[nodiscard]] OutPacket MobDamageShareInfoToRemote(uint32_t object_id,
                                                   uint8_t count);

[[nodiscard]] OutPacket MobTeleport(
    uint32_t object_id, const game::mob::MobTeleportRequest& request);
[[nodiscard]] OutPacket MobSkillAfterAction(uint32_t object_id);

[[nodiscard]] OutPacket MobOnekillDamage(uint32_t object_id);
[[nodiscard]] OutPacket MobBreakDownTimeZoneTimeOut(uint32_t object_id);
[[nodiscard]] OutPacket MobLtrbDamageSkill(uint32_t object_id, int32_t skill,
                                           int32_t level);

// CMob::OnEscortFullPath 0xAB4A30. An arrived escort sends an empty path
[[nodiscard]] OutPacket MobRequestResultEscortInfo(
    const game::mob::Mob& mob, const game::mob::Escort& escort,
    game::mob::EscortClock::time_point now);

// CMob::OnEscortStopEndPermmision 0xAA9060
[[nodiscard]] OutPacket MobEscortStopEndPermmision(uint32_t object_id);

// One CMob::OnEscortStopSay 0xAE1D90 line. An empty say draws nothing
struct MobEscortStopSayInfo {
  std::chrono::milliseconds time{};
  int32_t chat_balloon = 0;
  bool no_balloon = false;
  std::string_view say;
  int32_t act = game::mob::kNoEscortSayAct;
};

// CMob::OnEscortStopSay 0xAE1D90, which every client of the field handles
[[nodiscard]] OutPacket MobEscortStopSay(uint32_t object_id,
                                         const MobEscortStopSayInfo& line);

// CMob::OnEscortReturnBefore 0xAC7850: on node dest_index - 1, toward it
[[nodiscard]] OutPacket MobEscortReturnBefore(uint32_t object_id,
                                              int32_t dest_index);

[[nodiscard]] OutPacket MobLaserControl(uint32_t object_id, int32_t angle,
                                        int32_t step, bool increasing);

struct MobSkillDelayRect {
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;
};

[[nodiscard]] OutPacket MobSkillDelay(uint32_t object_id, int32_t delay_ms,
                                      int32_t skill, int32_t level,
                                      int32_t sequence_delay_ms,
                                      std::span<const MobSkillDelayRect> rects);

struct BounceAttackDropInfo {
  int32_t skill = 0;
  int32_t level = 0;
  bool use_ing_art = true;
  int32_t y_offset = 0;
  int32_t density = 0;
  int32_t friction = 0;
  int32_t restitution = 0;
  int32_t lifetime_ms = 0;
  std::span<const uint32_t> ball_ids;
};

[[nodiscard]] OutPacket BounceAttackDrop(uint32_t object_id,
                                         const BounceAttackDropInfo& info);

struct BounceAttackBall {
  uint32_t ball_id = 0;
  int32_t vx = 0;
  int32_t vy = 0;
};

struct BounceAttackBallInfo {
  int32_t skill = 0;
  int32_t level = 0;
  int32_t x = 0;
  int32_t y = 0;
  std::span<const BounceAttackBall> balls;
  int32_t friction = 0;
  int32_t restitution = 0;
  int32_t lifetime_ms = 0;
  int32_t start_delay_ms = 0;
  bool no_gravity = false;
  bool extended = false;
  int32_t slipper_first = 0;
  int32_t slipper_second = 0;
  int32_t growth = 0;
  int32_t max_scale = 0;
  int32_t radius_trim = 0;
  int32_t spin = 0;
};

[[nodiscard]] OutPacket BounceAttackBalls(uint32_t object_id,
                                          const BounceAttackBallInfo& info);

}  // namespace lonems::net::packets::mob_pool

#endif  // LONEMS_NET_PACKETS_FIELD_MOB_POOL_PACKET_H_
