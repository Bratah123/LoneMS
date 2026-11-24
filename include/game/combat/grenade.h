#ifndef LONEMS_GAME_COMBAT_GRENADE_H_
#define LONEMS_GAME_COMBAT_GRENADE_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "game/constants/skill/skill_constants.h"
#include "net/packet.h"

namespace lonems::game::combat {

using GrenadeClock = std::chrono::steady_clock;

// CP 257 from CUserLocal::ThrowGrenade 0x14CC4E0
struct ThrowGrenadeRequest {
  int32_t x = 0;
  int32_t y = 0;
  // The thrower's y, which LP 575 does not carry
  int32_t thrower_y = 0;
  // DoActiveSkill_NotPrepare_Bomb 0x15406F0 passes 800, LP 575 echoes it
  int32_t unknown_throw_arg = 0;
  int32_t skill_id = 0;
  uint32_t summoned_id = 0;
  bool left = false;
  int32_t action_speed = 0;
  // CGrenade+32, which every CP 105 of the grenade carries
  uint32_t key = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 258 from CGrenade::OnLimitTime 0x8D9B00
struct DestroyGrenadeRequest {
  uint32_t key = 0;
  // 0x8D9BE7 sends 1 for an end by time or travel, read by no remote
  uint8_t unknown_destroy_flag = 0;
  int32_t skill_id = 0;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 259 from CGrenade::Update 0x8DA3C0 each w px a 101120205 twister moves
struct CreateAuraByGrenadeRequest {
  uint32_t key = 0;
  int32_t skill_id = 0;
  int16_t x = 0;
  int16_t y = 0;
  // CGrenade::IsLeft 0x8D7E80
  bool left = false;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CP 260 from CGrenade::SetMove 0x8D99E0, sent when a Zero attack pushes it
struct SetMoveGrenadeRequest {
  uint32_t key = 0;
  // 0x148F139: the pushing skill's float, SetMove -> TSecType<double> +72
  double walk_speed = 0;
  // 0x148F132: the pushing skill's distance, SetMove negates it going left
  int32_t end_x = 0;
  bool left = false;

  [[nodiscard]] bool Decode(net::InPacket& packet);
};

// CUserRemote::OnSetMoveGrenade 0x1568674 moves only a Wind Cutter twister
[[nodiscard]] bool IsMovableGrenadeSkill(int32_t skill_id);

// One grenade in the air (client CGrenade), owned by its thrower
struct Grenade {
  uint32_t key = 0;
  uint32_t donor_clone_id = 0;
  int32_t skill_id = 0;
  int32_t level = 0;
  GrenadeClock::time_point expires;
  // The earliest its Bomb attack may come
  GrenadeClock::time_point explodes_from;
  // The last CP 105 pass, so passes keep the skill's attackDelay apart
  std::optional<GrenadeClock::time_point> last_pass;
  // The last keyless attack CGrenade::Update fired from it
  std::optional<GrenadeClock::time_point> last_chain;
  // CGrenade::IncAttackCount 0x1487D70 counts a reflect bomb's mob hits
  int32_t mob_hits = 0;
  // CGrenade::Init 0x8DBABC: attackCount ends a reflect bomb, 0 for no cap
  int32_t max_mob_hits = 0;
  // CP 257's start point, which every pass of the grenade is near
  int32_t x = 0;
  int32_t y = 0;
  // CGrenade::Init 0x8DB580 -> +68: nX of horizontal travel, which Update uses
  int32_t travel_x = 0;
  // CGrenade+72 walk speed in px/s, 0 while the grenade stands still
  int32_t speed_x = 0;
  GrenadeClock::time_point moving_since;
};

// CGrenade::Init 0x8DB9FA: a 101120203 / 101120205 twister walks at its t
[[nodiscard]] int32_t GetGrenadeSpeedX(int32_t skill_id, double walk_speed);
// The farthest a pass or drop may lie from the throw point, horizontally
[[nodiscard]] int32_t GetGrenadeReachX(const Grenade& grenade,
                                       GrenadeClock::time_point now);

// A grenade's Skill.wz time, seconds for most and ms for CGrenade::Init's few
[[nodiscard]] std::chrono::milliseconds GrenadeLife(int32_t skill_id,
                                                    int32_t time);

[[nodiscard]] std::chrono::milliseconds GetRushBombPassInterval(
    int32_t skill_id, int32_t attack_delay);

// How far in front of the thrower CP 257's point starts, 0 for most
[[nodiscard]] int32_t GetGrenadeThrowOffsetX(int32_t skill_id);

// CGrenade::OnLimitTime 0x8D9B00: the skill its Bomb attacks with, else 0
[[nodiscard]] int32_t GetGrenadeExplosionSkill(int32_t skill_id);
[[nodiscard]] bool IsGrenadeExplosionSkill(int32_t skill_id);
// A Bomb attack whose CP 105 carries its grenade's key, as a rush bomb's does
[[nodiscard]] bool IsKeyedGrenadeExplosionSkill(int32_t skill_id);
// The grenade whose CGrenade::Update fires this keyless attack, else 0
[[nodiscard]] int32_t GetGrenadeChainSourceSkill(int32_t skill_id);

// CUser's grenade list, the grenades one user has in the air
class GrenadeSlots {
 public:
  // False when the key is live already or every slot is taken
  [[nodiscard]] bool Add(const Grenade& grenade);
  [[nodiscard]] const Grenade* Find(uint32_t key) const;
  // A pass of its own skill min_interval apart, its targets added to the hits
  [[nodiscard]] bool TakePass(uint32_t key, int32_t skill_id,
                              std::chrono::milliseconds min_interval,
                              int32_t targets, GrenadeClock::time_point now);
  // CGrenade::Update 0x8DA61C ends a reflect bomb once its hits reach the cap
  [[nodiscard]] bool IsSpent(uint32_t key) const;
  // CGrenade::SetMove 0x8D99E0 sets a twister walking, false without the key
  bool SetMove(uint32_t key, int32_t speed_x, GrenadeClock::time_point now);
  // The keyed Bomb takes its own grenade. A keyless Bomb takes the oldest due
  [[nodiscard]] std::optional<Grenade> TakeExplosion(
      int32_t explosion_skill_id, uint32_t key, GrenadeClock::time_point now);
  // A due source grenade of the chain, the one thrown nearest near_x first
  [[nodiscard]] std::optional<Grenade> TakeChain(int32_t chain_skill_id,
                                                 std::optional<int32_t> near_x,
                                                 GrenadeClock::time_point now);
  bool Remove(uint32_t key);
  // The keys of grenades past their time, which the caller ends
  size_t TakeExpired(GrenadeClock::time_point now,
                     std::span<uint32_t, constants::kMaxGrenades> out);
  // Every live key, then the slots are empty
  size_t TakeAll(std::span<uint32_t, constants::kMaxGrenades> out);
  [[nodiscard]] bool empty() const { return count_ == 0; }

 private:
  std::array<Grenade, constants::kMaxGrenades> grenades_{};
  size_t count_ = 0;
};

}  // namespace lonems::game::combat

#endif  // LONEMS_GAME_COMBAT_GRENADE_H_
