#include "user/combat/user_force_atom.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string_view>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/combat/active_skill_consume.h"
#include "game/combat/combat.h"
#include "game/constants/character/level_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/voyage/voyage.h"
#include "game/mob/mob_geometry.h"
#include "game/skill/skill_handler.h"
#include "game/skill/skill_level.h"
#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_combat.h"
#include "user/combat/user_skills.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/time.h"
#include "wz/skill_info.h"

namespace lonems::user {

void UserForceAtom::IssueForceAtom(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const uint32_t target_mob_id, game::combat::ForceAtomInfo atom,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead()) {
    return;
  }
  next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
  atom.key = next_force_atom_key_;
  atom.create_time = static_cast<uint32_t>(util::NowSteadyMillis());
  force_atom_permits_.Issue(skill_id, target_mob_id,
                            now + game::constants::kForceAtomPermitTime);
  user_.field()->user_pool().Broadcast(
      net::packets::field::CreateForceAtom(user_.character_id(), type,
                                           target_mob_id, skill_id, atom),
      nullptr);
}

void UserForceAtom::IssueMobForceAtoms(
    const int32_t skill_id, const uint32_t mob_id,
    const std::span<const uint32_t> targets,
    const std::span<game::combat::ForceAtomInfo> atoms,
    const game::combat::ForceAtomRect& rect, const int32_t item_id,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead() || targets.empty() ||
      atoms.empty()) {
    return;
  }
  const auto create_time = static_cast<uint32_t>(util::NowSteadyMillis());
  for (size_t index = 0; index < atoms.size(); ++index) {
    next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
    atoms[index].key = next_force_atom_key_;
    atoms[index].create_time = create_time;
    force_atom_permits_.Issue(skill_id, targets[index % targets.size()],
                              now + game::constants::kForceAtomPermitTime);
  }
  user_.field()->user_pool().Broadcast(
      net::packets::field::CreateMobForceAtom(user_.character_id(), mob_id,
                                              targets, skill_id, atoms, rect,
                                              item_id),
      nullptr);
}

void UserForceAtom::IssueOwnerForceAtoms(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const uint32_t mob_id, const std::span<game::combat::ForceAtomInfo> atoms,
    const int32_t value, const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead() || atoms.empty()) {
    return;
  }
  const auto create_time = static_cast<uint32_t>(util::NowSteadyMillis());
  for (game::combat::ForceAtomInfo& atom : atoms) {
    next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
    atom.key = next_force_atom_key_;
    atom.create_time = create_time;
    force_atom_rewards_.Issue(game::combat::ForceAtomRewards::Reward{
        .key = atom.key,
        .skill_id = skill_id,
        .value = value,
        .expire = now + std::chrono::milliseconds(atom.start_delay) +
                  game::constants::kForceAtomLife});
  }
  user_.socket().SendPacket(net::packets::field::CreateMobStartLocalForceAtom(
      user_.character_id(), mob_id, type, atoms));
}

void UserForceAtom::IssueUserForceAtoms(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const std::span<const uint32_t> targets,
    const std::span<game::combat::ForceAtomInfo> atoms,
    const ForceAtomReward& reward,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead() || targets.empty() ||
      atoms.empty()) {
    return;
  }
  for (game::combat::ForceAtomInfo& atom : atoms) {
    KeyRewardedForceAtom(atom, reward, now);
  }
  user_.field()->user_pool().Broadcast(
      net::packets::field::CreateUserForceAtomTargets(
          user_.character_id(), type, targets, skill_id, atoms),
      nullptr);
}

void UserForceAtom::IssueForceAtomAttacks(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const std::span<const uint32_t> targets,
    const std::span<game::combat::ForceAtomInfo> atoms,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead() || atoms.empty() ||
      targets.size() != atoms.size()) {
    return;
  }
  const auto create_time = static_cast<uint32_t>(util::NowSteadyMillis());
  for (size_t index = 0; index < atoms.size(); ++index) {
    next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
    atoms[index].key = next_force_atom_key_;
    atoms[index].create_time = create_time;
    force_atom_permits_.Issue(skill_id, targets[index],
                              now + game::constants::kForceAtomPermitTime);
  }
  user_.field()->user_pool().Broadcast(
      net::packets::field::CreateUserForceAtomTargets(
          user_.character_id(), type, targets, skill_id, atoms),
      nullptr);
}

void UserForceAtom::KeyRewardedForceAtom(
    game::combat::ForceAtomInfo& atom, const ForceAtomReward& reward,
    const std::chrono::steady_clock::time_point now) {
  next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
  atom.key = next_force_atom_key_;
  atom.create_time = static_cast<uint32_t>(util::NowSteadyMillis());
  force_atom_rewards_.Issue(game::combat::ForceAtomRewards::Reward{
      .key = atom.key,
      .skill_id = reward.skill_id,
      .value = reward.value,
      .expire = now + std::chrono::milliseconds(atom.start_delay) +
                game::constants::kForceAtomLife});
}

void UserForceAtom::IssueMobForceAtomToMob(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const uint32_t mob_id, const uint32_t target_mob_id,
    game::combat::ForceAtomInfo atom, const ForceAtomReward& reward,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead()) {
    return;
  }
  KeyRewardedForceAtom(atom, reward, now);
  user_.field()->user_pool().Broadcast(
      net::packets::field::CreateMobForceAtomToMob(
          user_.character_id(), mob_id, type, target_mob_id, skill_id, atom),
      nullptr);
}

void UserForceAtom::IssueRectForceAtom(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const uint32_t target_mob_id, game::combat::ForceAtomInfo atom,
    const game::combat::ForceAtomRect& rect, const ForceAtomReward& reward,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead()) {
    return;
  }
  KeyRewardedForceAtom(atom, reward, now);
  user_.field()->user_pool().Broadcast(
      net::packets::field::CreateRectForceAtom(
          user_.character_id(), type, target_mob_id, skill_id, atom, rect),
      nullptr);
}

void UserForceAtom::IssueMobPointForceAtom(
    const int32_t skill_id, const game::combat::ForceAtomType type,
    const uint32_t mob_id, const uint32_t target_mob_id,
    game::combat::ForceAtomInfo atom, const int32_t x, const int32_t y,
    const ForceAtomReward& reward,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead()) {
    return;
  }
  KeyRewardedForceAtom(atom, reward, now);
  user_.field()->user_pool().Broadcast(
      net::packets::field::CreateMobForceAtomToPoint(
          user_.character_id(), mob_id, type, target_mob_id, skill_id, atom, x,
          y),
      nullptr);
}

void UserForceAtom::IssueForceAtomPermit(
    const int32_t skill_id, const uint32_t target_mob_id,
    const std::chrono::steady_clock::time_point now) {
  force_atom_permits_.Issue(skill_id, target_mob_id,
                            now + game::constants::kForceAtomPermitTime);
}

bool UserForceAtom::TakeForceAtomPermit(
    const int32_t skill_id,
    const std::span<const game::combat::AttackTarget> targets,
    const std::chrono::steady_clock::time_point now) {
  return force_atom_permits_.Take(skill_id, targets, now);
}

void UserForceAtom::OnForceAtomCollision(
    const std::span<const game::combat::ForceAtomCollision> collisions,
    const std::chrono::steady_clock::time_point now) {
  struct Arrived {
    int32_t skill_id = 0;
    int32_t value = 0;
    uint32_t count = 0;
  };
  struct Entry {
    int32_t skill_id = 0;
    game::skill::SkillEventData::ForceAtomArrivedEntry entry;
  };
  std::array<Arrived, game::constants::kMaxForceAtomCollisions> arrived{};
  std::array<Entry, game::constants::kMaxForceAtomCollisions> entries{};
  size_t arrived_count = 0;
  size_t entry_count = 0;
  for (const game::combat::ForceAtomCollision& collision : collisions) {
    // CForceAtomMan::Update 0x8AFFCB drops the atom's queued CP 575s too
    non_target_atoms_.Drop(collision.key);
    const std::optional<game::combat::ForceAtomRewards::Reward> reward =
        force_atom_rewards_.Take(collision.key, now);
    if (!reward || collision.expired) {
      continue;
    }
    const std::span<Arrived> held = std::span(arrived).first(arrived_count);
    const auto found =
        std::ranges::find(held, reward->skill_id, &Arrived::skill_id);
    Arrived& skill = found != held.end()
                         ? *found
                         : (arrived[arrived_count++] =
                                Arrived{.skill_id = reward->skill_id});
    skill.value = static_cast<int32_t>(std::min<int64_t>(
        int64_t{skill.value} + reward->value, game::constants::kMaxHpMp));
    ++skill.count;
    entries[entry_count++] =
        Entry{.skill_id = reward->skill_id,
              .entry = {.key = collision.key,
                        .value = reward->value,
                        .target = collision.target,
                        .next_target = collision.next_target,
                        .point_x = collision.point_x,
                        .point_y = collision.point_y}};
  }
  std::array<game::skill::SkillEventData::ForceAtomArrivedEntry,
             game::constants::kMaxForceAtomCollisions>
      skill_entries{};
  for (const Arrived& skill : std::span(arrived).first(arrived_count)) {
    if (user_.field() == nullptr) {
      return;
    }
    size_t skill_entry_count = 0;
    for (const Entry& entry : std::span(entries).first(entry_count)) {
      if (entry.skill_id == skill.skill_id) {
        skill_entries[skill_entry_count++] = entry.entry;
      }
    }
    game::skill::SkillEventData event;
    event.subject_skill_id = skill.skill_id;
    event.force_atom_arrived = {
        .value = skill.value,
        .count = skill.count,
        .entries = std::span(skill_entries).first(skill_entry_count)};
    game::skill::RunSkillEvents(
        user_, game::skill::SkillEvent::kForceAtomArrived, event);
  }
}

bool UserForceAtom::TakeNonTargetForceAtomHit(
    const game::combat::AttackRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const std::expected<int32_t, std::string_view> reach =
      non_target_atoms_.TakeHit(request.skill_id,
                                request.force_atom_create_time,
                                request.target_list(), now);
  if (!reach) {
    util::LogWarn("[User] {} non-target atom attack {} refused: {}",
                  user_.character_id(), request.skill_id, reach.error());
    return false;
  }
  const game::field::MobPool& mobs = user_.field()->mob_pool();
  const auto out_of_reach = std::ranges::find_if(
      request.target_list(), [&](const game::combat::AttackTarget& target) {
        const game::mob::Mob* mob = mobs.Find(target.mob_id);
        if (mob == nullptr || mob->dead()) {
          return false;
        }
        const auto point = game::mob::GetMobTargetPoint(
            *mob, {.x = user_.position().x, .y = user_.position().y});
        return std::abs(point.x - user_.position().x) > *reach ||
               std::abs(point.y - user_.position().y) > *reach;
      });
  if (out_of_reach != request.target_list().end()) {
    util::LogWarn(
        "[User] {} non-target atom attack {} refused: mob {} is past {} of "
        "({}, {})",
        user_.character_id(), request.skill_id, out_of_reach->mob_id, *reach,
        user_.mutable_position().x, user_.mutable_position().y);
    return false;
  }
  return true;
}

void UserForceAtom::OnFlameOrbRequest(
    const game::combat::FlameOrbRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto drop = [&](const std::string_view reason) {
    util::LogWarn("[User] {} orb of skill {} refused: {}", user_.character_id(),
                  request.skill_id, reason);
  };
  if (user_.field() == nullptr || user_.dead()) {
    drop("not alive in a field");
    return;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(request.skill_id);
  const game::skill::RequestSkillLevel resolved =
      user_.skills().ResolveRequestSkillLevel(request.skill_id,
                                              request.skill_level, now);
  if (skill == nullptr || resolved.refused()) {
    drop("not learned");
    return;
  }
  if (const std::optional<std::string_view> refused =
          user_.skills().CheckSkillUseGates(
              *skill, resolved.level,
              game::skill::SkillUseRequest{.skill_id = request.skill_id,
                                           .level = resolved.level,
                                           .update_time = 0,
                                           .affected_member_bits = std::nullopt,
                                           .summon = std::nullopt,
                                           .target_mobs = {},
                                           .point = std::nullopt,
                                           .bullet_item_id = 0,
                                           .target_pulled = false,
                                           .facing_left = false,
                                           .called_mob = std::nullopt,
                                           .pose_auto_cast = false,
                                           .reserve_teleport = std::nullopt})) {
    drop(*refused);
    return;
  }
  game::combat::NonTargetForceAtomPlan plan;
  game::skill::SkillEventData event;
  event.subject_skill_id = request.skill_id;
  event.flame_orb_request = {
      .direction = request.direction, .plan = &plan, .accepted = false};
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kFlameOrbRequest,
                              event);
  if (!event.flame_orb_request.accepted || plan.skill_id == 0 ||
      user_.field() == nullptr) {
    drop("no class hook took the cast");
    return;
  }
  if (non_target_atoms_.CountLive(plan.skill_id, now) >= plan.max_live) {
    drop("the orbs in flight are at the cap");
    return;
  }
  const game::combat::ActiveSkillConsume consume =
      user_.skills().CheckActiveSkillConsume(request.skill_id, resolved.level,
                                             now, true);
  if (!consume.ok()) {
    drop(game::combat::ConsumeResultName(consume.result));
    return;
  }
  if (!user_.skills().TakeSkillCooltime(*skill, resolved.level, now)) {
    drop("cooltime");
    return;
  }
  if (consume.mp > 0) {
    user_.stat().IncMp(-consume.mp);
  }
  if (consume.hp > 0) {
    user_.stat().IncHp(-consume.hp);
  }
  user_.skills().PaySurplusSupply(consume.power);
  user_.skills().RunSkillCostPaid(request.skill_id, consume.force,
                                  consume.combo, false);
  if (user_.field() == nullptr || user_.dead()) {
    return;
  }
  next_force_atom_key_ = std::max(next_force_atom_key_ + 1, uint32_t{1});
  last_non_target_create_time_ =
      std::max(static_cast<uint32_t>(util::NowSteadyMillis()),
               last_non_target_create_time_ + 1);
  game::combat::ForceAtomInfo atom = plan.atom;
  atom.key = next_force_atom_key_;
  atom.create_time = last_non_target_create_time_;
  non_target_atoms_.Issue(game::combat::NonTargetForceAtomPermits::Permit{
      .key = atom.key,
      .skill_id = plan.skill_id,
      .create_time = atom.create_time,
      .hits_left = atom.max_hit_count,
      .max_mobs = plan.max_mobs,
      .max_hits_per_mob = plan.max_hits_per_mob,
      .reach = plan.reach,
      .expire = now + game::constants::kNonTargetForceAtomLife});
  // OnEffect 0x14659E0 case 1 plays the cast action CP 617 never relays
  if (user_.combat().TakeRemoteRelay(now, false)) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user::UserEffectRemoteSkillUse(
            user_.character_id(), request.skill_id,
            user_.character_data().character_stat().level, resolved.level, {}),
        &user_);
  }
  user_.field()->user_pool().Broadcast(
      net::packets::field::CreateNonTargetForceAtom(
          user_.character_id(), plan.skill_id, atom, request.direction,
          plan.arrive_distance),
      nullptr);
}

size_t UserForceAtom::CountNonTargetForceAtoms(
    const int32_t skill_id, const std::chrono::steady_clock::time_point now) {
  return non_target_atoms_.CountLive(skill_id, now);
}

void UserForceAtom::ArmExplosion(
    const int32_t skill_id, const uint32_t mob_id,
    const std::chrono::steady_clock::time_point not_before,
    const std::chrono::steady_clock::time_point expire,
    const std::chrono::steady_clock::time_point now) {
  explosion_tickets_.Arm(skill_id, mob_id, not_before, expire, now);
}

bool UserForceAtom::IssueExplosionAttack(
    const int32_t skill_id, const uint32_t mob_id,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead()) {
    return false;
  }
  const game::mob::Mob* mob = user_.field()->mob_pool().Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  const game::combat::AttackPoint point{.x = mob->x(), .y = mob->y()};
  const std::optional<uint32_t> key =
      explosion_tickets_.Issue(skill_id, mob_id, point, now,
                               now + game::constants::kExplosionTicketLife);
  if (!key) {
    return false;
  }
  user_.socket().SendPacket(net::packets::user::UserExplosionAttack(
      skill_id, point.x, point.y, mob_id, *key));
  return true;
}

std::optional<game::combat::AttackPoint>
UserForceAtom::TakeExplosionAttackKeyless(
    const int32_t skill_id,
    const std::span<const game::combat::AttackTarget> targets,
    const std::chrono::steady_clock::time_point now) {
  return explosion_tickets_.TakeOldest(skill_id, targets, now);
}

std::optional<game::combat::AttackPoint> UserForceAtom::TakeExplosionAttack(
    const int32_t skill_id, const std::optional<uint32_t> key,
    const std::chrono::steady_clock::time_point now) {
  if (!key) {
    return std::nullopt;
  }
  if (*key != game::combat::kExplosionGoneMobKey) {
    return explosion_tickets_.Take(skill_id, *key, now);
  }
  if (user_.field() == nullptr) {
    return std::nullopt;
  }
  const game::field::MobPool& mobs = user_.field()->mob_pool();
  return explosion_tickets_.TakeGone(
      skill_id,
      [&mobs](const uint32_t mob_id) {
        const game::mob::Mob* mob = mobs.Find(mob_id);
        return mob == nullptr || mob->dead();
      },
      now);
}

void UserForceAtom::OnEnterField() {
  // The new CUserLocal has no force atoms
  force_atom_permits_.Clear();
  force_atom_rewards_.Clear();
  non_target_atoms_.Clear();
  explosion_tickets_.Clear();
}

UserForceAtom::UserForceAtom(User& user) : user_(user) {}

}  // namespace lonems::user
