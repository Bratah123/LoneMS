#ifndef LONEMS_USER_COMBAT_USER_FORCE_ATOM_H_
#define LONEMS_USER_COMBAT_USER_FORCE_ATOM_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/combat/combat.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

class UserForceAtom {
 public:
  explicit UserForceAtom(User& user);
  UserForceAtom(const UserForceAtom&) = delete;
  UserForceAtom& operator=(const UserForceAtom&) = delete;
  UserForceAtom(UserForceAtom&&) = delete;
  UserForceAtom& operator=(UserForceAtom&&) = delete;
  ~UserForceAtom() = default;
  // LP 411 to the field with a new key, and the permit its attack needs
  void IssueForceAtom(int32_t skill_id, game::combat::ForceAtomType type,
                      uint32_t target_mob_id, game::combat::ForceAtomInfo atom,
                      std::chrono::steady_clock::time_point now);
  // LP 411 from a mob's rect, atom i at target i % count, one permit each
  void IssueMobForceAtoms(int32_t skill_id, uint32_t mob_id,
                          std::span<const uint32_t> targets,
                          std::span<game::combat::ForceAtomInfo> atoms,
                          const game::combat::ForceAtomRect& rect,
                          int32_t item_id,
                          std::chrono::steady_clock::time_point now);
  // LP 411 of a mob-start-local type to this user only, each atom rewarded
  void IssueOwnerForceAtoms(int32_t skill_id, game::combat::ForceAtomType type,
                            uint32_t mob_id,
                            std::span<game::combat::ForceAtomInfo> atoms,
                            int32_t value,
                            std::chrono::steady_clock::time_point now);
  // Who a field-wide rewarded atom's CP 293 arrival goes to, and its value
  struct ForceAtomReward {
    int32_t skill_id = 0;
    int32_t value = 0;
  };
  // LP 411 from this user at a list of mobs to the field, each atom rewarded
  void IssueUserForceAtoms(int32_t skill_id, game::combat::ForceAtomType type,
                           std::span<const uint32_t> targets,
                           std::span<game::combat::ForceAtomInfo> atoms,
                           const ForceAtomReward& reward,
                           std::chrono::steady_clock::time_point now);
  // LP 411 of a list type to the field, one attack permit per atom
  void IssueForceAtomAttacks(int32_t skill_id, game::combat::ForceAtomType type,
                             std::span<const uint32_t> targets,
                             std::span<game::combat::ForceAtomInfo> atoms,
                             std::chrono::steady_clock::time_point now);
  // LP 411 from a mob at one mob to the field, the atom rewarded
  void IssueMobForceAtomToMob(int32_t skill_id,
                              game::combat::ForceAtomType type, uint32_t mob_id,
                              uint32_t target_mob_id,
                              game::combat::ForceAtomInfo atom,
                              const ForceAtomReward& reward,
                              std::chrono::steady_clock::time_point now);
  // LP 411 from this user's rect at one mob to the field, the atom rewarded
  void IssueRectForceAtom(int32_t skill_id, game::combat::ForceAtomType type,
                          uint32_t target_mob_id,
                          game::combat::ForceAtomInfo atom,
                          const game::combat::ForceAtomRect& rect,
                          const ForceAtomReward& reward,
                          std::chrono::steady_clock::time_point now);
  // LP 411 from a mob, or the point once it is gone, at one mob, rewarded
  void IssueMobPointForceAtom(int32_t skill_id,
                              game::combat::ForceAtomType type, uint32_t mob_id,
                              uint32_t target_mob_id,
                              game::combat::ForceAtomInfo atom, int32_t x,
                              int32_t y, const ForceAtomReward& reward,
                              std::chrono::steady_clock::time_point now);
  // One CP 105 of the atom skill at the target, for an arrival CP 293 named
  void IssueForceAtomPermit(int32_t skill_id, uint32_t target_mob_id,
                            std::chrono::steady_clock::time_point now);
  // Spends one live permit of the skill, a listed target's first
  [[nodiscard]] bool TakeForceAtomPermit(
      int32_t skill_id, std::span<const game::combat::AttackTarget> targets,
      std::chrono::steady_clock::time_point now);
  // The caught rewards, one kForceAtomArrived per skill
  void OnForceAtomCollision(
      std::span<const game::combat::ForceAtomCollision> collisions,
      std::chrono::steady_clock::time_point now);
  // The cast's kFlameOrbRequest plans the atom, then the cast pays
  void OnFlameOrbRequest(const game::combat::FlameOrbRequest& request,
                         std::chrono::steady_clock::time_point now);
  // The skill's non-target atoms still in flight
  [[nodiscard]] size_t CountNonTargetForceAtoms(
      int32_t skill_id, std::chrono::steady_clock::time_point now);
  // The skill's LP 619 at the mob may follow a CP 655 inside the window
  void ArmExplosion(int32_t skill_id, uint32_t mob_id,
                    std::chrono::steady_clock::time_point not_before,
                    std::chrono::steady_clock::time_point expire,
                    std::chrono::steady_clock::time_point now);
  // LP 619 at an armed mob with a fresh key. False when none is armed
  bool IssueExplosionAttack(int32_t skill_id, uint32_t mob_id,
                            std::chrono::steady_clock::time_point now);
  // The LP 619 point of the attack's key, its ticket spent
  [[nodiscard]] std::optional<game::combat::AttackPoint> TakeExplosionAttack(
      int32_t skill_id, std::optional<uint32_t> key,
      std::chrono::steady_clock::time_point now);
  // A keyless LP 619 attack: the oldest issued ticket, a target's mob first
  [[nodiscard]] std::optional<game::combat::AttackPoint>
  TakeExplosionAttackKeyless(
      int32_t skill_id, std::span<const game::combat::AttackTarget> targets,
      std::chrono::steady_clock::time_point now);
  // A CP 575 tick on its atom's permit, each listed mob in the atom's reach
  [[nodiscard]] bool TakeNonTargetForceAtomHit(
      const game::combat::AttackRequest& request,
      std::chrono::steady_clock::time_point now);
  // The plain resets of User::OnEnterField, for the new CUserLocal
  void OnEnterField();

  [[nodiscard]] game::combat::ForceAtomPermits& mutable_force_atom_permits() {
    return force_atom_permits_;
  }

 private:
  User& user_;
  // A new key and create time for the atom, its CP 293 arrival rewarded
  void KeyRewardedForceAtom(game::combat::ForceAtomInfo& atom,
                            const ForceAtomReward& reward,
                            std::chrono::steady_clock::time_point now);
  game::combat::ForceAtomPermits force_atom_permits_;
  game::combat::ForceAtomRewards force_atom_rewards_;
  game::combat::NonTargetForceAtomPermits non_target_atoms_;
  // FORCE_ATOM_INFO create_time of the last non-target atom, kept unique
  uint32_t last_non_target_create_time_ = 0;
  game::combat::ExplosionTickets explosion_tickets_;
  uint32_t next_force_atom_key_ = 0;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_COMBAT_USER_FORCE_ATOM_H_
