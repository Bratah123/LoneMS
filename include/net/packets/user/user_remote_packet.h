#ifndef LONEMS_NET_PACKETS_USER_USER_REMOTE_PACKET_H_
#define LONEMS_NET_PACKETS_USER_USER_REMOTE_PACKET_H_

#include <cstdint>
#include <span>
#include <string_view>

#include "game/combat/combat.h"
#include "game/combat/grenade.h"
#include "game/constants/job/evan_constants.h"
#include "game/guild/guild_mark.h"
#include "net/packet.h"

namespace lonems::game::skill {
class SkillValues;
}  // namespace lonems::game::skill

namespace lonems::net::packets::user_remote {

// The attacker as CUserRemote::OnAttack 0x1577640 shows it
struct RemoteAttacker {
  uint32_t character_id = 0;
  uint8_t level = 0;
  int32_t bullet_item_id = 0;
  // The server position, for the points the attack packet lacks
  int16_t x = 0;
  int16_t y = 0;
  // The attacker's hook values, which hold the Soul Bomb ticket
  const game::skill::SkillValues* skill_values = nullptr;
};

// CUserRemote::OnAttack 0x1577640: LP 531 / 532 / 533 / 534 by attack type
[[nodiscard]] OutPacket UserAttack(const RemoteAttacker& attacker,
                                   const game::combat::AttackRequest& request);

// CUserRemote::OnHit 0x1578FA0. The stance skill is GetStanceSkillId's
[[nodiscard]] OutPacket UserHit(uint32_t character_id,
                                const game::combat::HitRequest& hit,
                                int32_t damage, int32_t stance_skill_id);

// CUserRemote::OnSkillPrepare 0x1569740
[[nodiscard]] OutPacket UserSkillPrepare(
    uint32_t character_id, const game::combat::SkillPrepareRequest& request);

// CUserRemote::OnMovingShootAttackPrepare 0x1569AA0 (LP 536), a CP 110 relay
[[nodiscard]] OutPacket UserMovingShootAttackPrepare(
    uint32_t character_id, uint8_t level, uint8_t skill_level,
    const game::combat::MovingShootAttackPrepareRequest& request);

// CUserRemote::OnSkillCancel 0x1569C20: u32 skill id
[[nodiscard]] OutPacket UserSkillCancel(uint32_t character_id,
                                        int32_t skill_id);

// CheckAndSendLaserRotateInfo 0x1498330: neither, up, down input flags
enum class LaserRotate : uint32_t {
  kNone = 0,
  kUp = 1,
  kDown = 2,
};

// UpdateKeyDownAreaMove 0x14A8E30 flushes at ten update records
inline constexpr uint8_t kKeyDownAreaMoveBatchSize = 10;

// UpdateKeyDownAreaMove 0x1567B10 applies these to CUserRemote+47108
enum class KeyDownAreaMove : uint8_t { kRight = 0, kNone = 1, kLeft = 2 };

[[nodiscard]] OutPacket UserKeyDownAreaMove(uint32_t character_id,
                                            std::span<const uint8_t> moves);

[[nodiscard]] OutPacket UserLaserInfoForRemote(uint32_t character_id,
                                               LaserRotate rotate,
                                               uint32_t skill_level);

// CUser::OnUserHitByCounter 0x141CCA0 (LP 474): the counter a user took
[[nodiscard]] OutPacket UserHitByCounter(uint32_t character_id, int32_t damage);

struct PyramidLethalHit {
  uint32_t mob_id = 0;
  int32_t damage = 0;
};

// CUser::OnPyramidLethalAttack 0x1459160 (LP 475): Ra's Eye on each mob
[[nodiscard]] OutPacket PyramidLethalAttack(
    uint32_t character_id, std::span<const PyramidLethalHit> hits);

// CUserRemote::OnGuildNameChanged 0x1572BC0 (LP 554): guild name, "" for none
[[nodiscard]] OutPacket UserGuildNameChanged(uint32_t character_id,
                                             std::string_view guild_name);

// CUserRemote::OnGuildMarkChanged 0x1567E50 (LP 555)
[[nodiscard]] OutPacket UserGuildMarkChanged(
    uint32_t character_id, const game::guild::GuildMark& mark);

// CUserRemote::OnThrowGrenade 0x15684D0 (LP 575), the thrower's CP 257
[[nodiscard]] OutPacket UserThrowGrenade(
    uint32_t character_id, const game::combat::ThrowGrenadeRequest& request,
    int32_t level);

// CWvsContext::OnFlameWizardFlameWalkEffect 0x1663B30 (LP 329)
[[nodiscard]] OutPacket FlameWizardFlameWalkEffect(uint32_t character_id);

// What CWvsContext::OnFlameWizardFlareBlink 0x1668460 (LP 330) does
enum class FlareBlinkChange : uint8_t {
  // SetFlareBlink: the trail at the point
  kSet,
  // ClearFlareBlink(0): the user went back to the point
  kTeleport,
  // OnFlameWizardFlareBlinkClear 0x165D500: ClearFlareBlink(1)
  kClear,
};
// LP 330: the change, the skill level and the trail point
[[nodiscard]] OutPacket FlameWizardFlareBlink(uint32_t character_id,
                                              FlareBlinkChange change,
                                              int32_t level, int16_t x,
                                              int16_t y);

// CUserRemote::OnDestroyGrenade 0x15685B0 (LP 563)
[[nodiscard]] OutPacket UserDestroyGrenade(uint32_t character_id, uint32_t key);

// CUserRemote::OnSetMoveGrenade 0x15685F0 (LP 568), the mover's CP 260
[[nodiscard]] OutPacket UserSetMoveGrenade(
    uint32_t character_id, const game::combat::SetMoveGrenadeRequest& request);

// CUserRemote::OnDragonGlide 0x1568EB0 (LP 559): the vehicle only on a start
[[nodiscard]] OutPacket UserDragonGlide(uint32_t character_id,
                                        game::constants::DragonGlideMode mode,
                                        int32_t vehicle_id);

// CUserRemote::OnRuneStoneAction 0x1570E70 (LP 570): the rune pose
[[nodiscard]] OutPacket UserRuneStoneAction(uint32_t character_id, bool end,
                                            int32_t vehicle);

// CUserRemote::OnShowUpgradeTombEffect 0x1567EC0 (LP 547), the CP 124 tomb
[[nodiscard]] OutPacket UserShowUpgradeTombEffect(uint32_t character_id,
                                                  int32_t item_id, int32_t x,
                                                  int32_t y);

}  // namespace lonems::net::packets::user_remote

#endif  // LONEMS_NET_PACKETS_USER_USER_REMOTE_PACKET_H_
