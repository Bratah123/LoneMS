#include "game/field/pool/summoned_pool.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "game/combat/calc_damage/attack_post_step.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/calc_damage_summon.h"
#include "game/combat/combat.h"
#include "game/combat/damage_replay.h"
#include "game/combat/summoned_damage_replay.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/skill/summoned_constants.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/move_path.h"
#include "game/field/object_slots.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/channel_stats.h"
#include "game/mob/mob.h"
#include "game/mob/mob_geometry.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/stat/basic_stat.h"
#include "game/summoned/summoned.h"
#include "game/summoned/summoned_handler.h"
#include "net/client_socket.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/summoned/summoned_packet.h"
#include "server/server_settings.h"
#include "user/combat/user_combat.h"
#include "user/companion/user_summoned.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/time.h"
#include "world/party/party.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

using summoned::Summoned;
using summoned::SummonedClock;
using summoned::SummonedEnterType;
using summoned::SummonedLeaveType;

// CSummoned_TryDoingMobPull sends left << 7 | 0x7F, a CP 505 with no action
constexpr uint8_t kSummonedSkillNoAction = 0x7F;
// CSummoned::OnSkill 0xD51F60 plays the byte & 0x7F as the attack action
constexpr uint8_t kSummonedSkillActionMask = 0x7F;

// CSummoned::OnAttackDone 0xD474BD finds no mob 0, so it draws no Miss
constexpr uint32_t kNoAttackDoneMob = 0;

uint8_t OwnerLevel(const user::User& owner) {
  return owner.character_data().character_stat().level;
}

bool IsOwnedBy(const Summoned& summoned, const uint32_t owner_id,
               const int32_t skill_id) {
  return !summoned.is_donor_clone() && summoned.owner_id() == owner_id &&
         (skill_id == kAllSummonedSkills || summoned.skill_id() == skill_id);
}

// The summon of the id, or nullptr with a warning when it is not the owner's
Summoned* FindOwnedById(ObjectSlots<Summoned>& pool, const user::User& owner,
                        const ObjectId id, const std::string_view request) {
  Summoned* summoned = pool.Find(id);
  if (summoned == nullptr) {
    util::LogDebug("[Summoned] {} {} for summon {}, which is gone",
                   owner.character_id(), request, id);
    return nullptr;
  }
  if (summoned->owner_id() != owner.character_id()) {
    util::LogWarn("[Summoned] {} {} refused: summon {} belongs to {}",
                  owner.character_id(), request, id, summoned->owner_id());
    return nullptr;
  }
  return summoned;
}

// DoHealNearHealingRobot 0x155BC70 walks the party members' summons
bool IsSummonedOwnerPartyMember(const user::User& owner,
                                const user::User& requester) {
  const world::party::PartyMembers& party = owner.party().party_members();
  return party.party_id != 0 &&
         party.party_id == requester.party().party_members().party_id &&
         party.FindSlot(requester.character_id()).has_value();
}

bool IsWithin(const int32_t ax, const int32_t ay, const int32_t bx,
              const int32_t by, const int32_t range_x, const int32_t range_y) {
  return std::abs(ax - bx) <= range_x && std::abs(ay - by) <= range_y;
}

// TryDoingAttack 0xD55C80 counts, an extra skill's by its action or level
combat::SummonedAttackCount CountSummonedAttack(
    const user::User& owner, const Summoned& summoned,
    const summoned::SummonedAttackRequest& request,
    const wz::SkillLevelData& data, const summoned::SummonedAttackInfo* info,
    const summoned::SummonedAttackInfo* action,
    const combat::CalcDamageSkillSource& skills,
    const stat::TemporaryStats& temporary) {
  if (request.skill_id != summoned.skill_id()) {
    // TryDoingJaguarSkill 0xD5E630 caps both by its action's info alone
    if (action != nullptr) {
      return combat::SummonedAttackCount{
          .lines = std::max(1, action->attack_count),
          .max_targets = std::max(1, action->mob_count)};
    }
    return combat::SummonedAttackCount{
        .lines = std::max(1, data.attack_count()),
        .max_targets = std::max(
            {1, data.mob_count(), info != nullptr ? info->mob_count : 0})};
  }
  const stat::PassiveSkillData& psd = owner.stat().passive_skill_data();
  int32_t target_plus = psd.target_plus;
  if (const stat::AdditionPsd* addition =
          psd.FindAdditionPsd(summoned.skill_id())) {
    target_plus += addition->target_plus;
  }
  combat::SummonedAttackCount count =
      combat::GetSummonedAttackCount(combat::SummonedAttackCountInput{
          .skill_id = summoned.skill_id(),
          .skill_level = summoned.skill_level(),
          .level_mob_count = data.mob_count(),
          .level_attack_count = data.attack_count(),
          .info_mob_count = info != nullptr ? info->mob_count : 0,
          .info_attack_count = info != nullptr ? info->attack_count : 0,
          .target_plus = target_plus,
          .skills = &skills,
          .temporary = &temporary});
  if (summoned::IsTargetMobAttackSummonedSkill(summoned.skill_id())) {
    count.max_targets = 1;
  }
  return count;
}

bool FitsSummonedAttackCount(const summoned::SummonedAttackRequest& request,
                             const combat::SummonedAttackCount& count) {
  return std::cmp_less_equal(request.target_count, count.max_targets) &&
         std::cmp_less_equal(request.hit_count, count.lines);
}

// CSummoned::Init 0xD5FE80 runs on every LP 747 the owner's client handles
int32_t GetInitAttackDamage(const user::User& owner, const Summoned& summoned) {
  return combat::GetSummonedInitDamage(
      combat::CharacterDataSkillSource(owner.character_data()),
      summoned.skill_id(), summoned.skill_level(),
      std::to_underlying(summoned.type().assist_type));
}

// The bound of a jaguar line: the dummy skill's percent of the base damage
int64_t GetJaguarMaxDamage(const combat::AttackerStat& attacker,
                           const int32_t skill_id) {
  // Skill.wz damage is a percent of the base damage
  constexpr int64_t kDamagePercent = 100;
  const int64_t base =
      combat::GetProvisionalMaxDamage(attacker, wz::SkillLevelData());
  const int64_t percent = std::max<int64_t>(
      kDamagePercent, combat::GetJaguarAttackDamage(skill_id, attacker.level));
  return std::clamp<int64_t>(base * percent / kDamagePercent, 1,
                             constants::kMaxDamageLine);
}

// Per kept target: the client's lines are exact, else their bounds
struct SummonedLineBounds {
  std::array<bool, summoned::kMaxSummonedAttackTargets> exact{};
  std::array<std::array<int64_t, summoned::kMaxSummonedAttackHits>,
             summoned::kMaxSummonedAttackTargets>
      bounds{};
};

// What one accepted CP 503 replays against, after its targets were kept
struct SummonedReplayContext {
  user::User* owner = nullptr;
  const Summoned* attacker = nullptr;
  const summoned::SummonedAttackRequest* request = nullptr;
  combat::SummonedAttackCount count;
  const combat::CalcDamageSkillSource* skills = nullptr;
  std::span<const combat::ReplayTarget> targets;
  int64_t max_damage = 0;
  SummonedClock::time_point now;
};

// TryDoingAttack 0xD55C80 drew the summon's lines from CalcDamage +0xA0
void BoundSummonedStreamLines(const SummonedReplayContext& context,
                              const combat::SummonedAttackDraws& draws,
                              SummonedLineBounds& out) {
  user::User& owner = *context.owner;
  const summoned::SummonedAttackRequest& request = *context.request;
  const Summoned& attacker = *context.attacker;
  combat::SummonedReplayInput input = owner.combat().MakeSummonedReplayInput(
      attacker, request, *context.skills);
  if (request.skill_id == attacker.skill_id() &&
      std::cmp_not_equal(request.hit_count, context.count.lines) &&
      input.support == combat::CalcDamageSupport::kExact) {
    input.support = combat::CalcDamageSupport::kLineCount;
  }
  const combat::SummonedAttackReplay replay =
      owner.combat().mutable_summoned_damage_replay().Resolve(
          draws, input, context.targets, context.now);
  if (const std::optional<combat::DamageMismatch>& mismatch =
          replay.first_mismatch) {
    owner.combat().NotifyDamageMismatch(
        std::format("summon {} line {}", attacker.skill_id(), mismatch->line),
        mismatch->client, mismatch->server,
        static_cast<uint32_t>(replay.mismatched_targets - 1), context.now);
  }
  if (replay.skipped != combat::CalcDamageSupport::kExact) {
    owner.combat().NotifyCombatNotice(
        combat::CombatNotice::kNotReplayed,
        std::format("summon skill {} not replayed: {}", request.skill_id,
                    combat::CalcDamageSupportName(replay.skipped)),
        context.now);
  }
  for (size_t kept = 0; kept < context.targets.size(); ++kept) {
    const combat::ReplayTarget& target = context.targets[kept];
    out.exact[kept] = replay.exact(target.index);
    if (!out.exact[kept]) {
      combat::GetSummonedFallbackLineBounds(input, target, context.max_damage,
                                            out.bounds[kept]);
    }
  }
}

// The owner stream senders drew one +0 block per target, every line at once
void BoundOwnerStreamLines(const SummonedReplayContext& context,
                           const combat::AttackDraws& draws,
                           const wz::SkillEntry& entry, const int32_t level,
                           SummonedLineBounds& out) {
  user::User& owner = *context.owner;
  const summoned::SummonedAttackRequest& request = *context.request;
  // TryDoingAttackManual 0xD5B932 calls MDamageForPvM, the jaguar PDamage
  const bool manual =
      combat::IsBMageSummonedDeathSkill(context.attacker->skill_id());
  const combat::AttackRequest attack = combat::MakeOwnerStreamAttackRequest(
      request, static_cast<uint8_t>(level),
      manual ? combat::AttackType::kMagic : combat::AttackType::kMelee);
  const combat::AttackCount count{.attack_count = context.count.lines,
                                  .lines = context.count.lines,
                                  .max_targets = context.count.max_targets};
  combat::AttackReplayInput input = owner.combat().MakeAttackReplayInput(
      attack, &entry, *context.skills, count);
  if (manual) {
    combat::SetSummonedManualCallSite(input);
  } else {
    combat::SetJaguarCallSite(input);
  }
  const combat::AttackReplay replay =
      owner.combat().mutable_damage_replay().Resolve(
          draws, input, context.targets, context.now);
  if (const std::optional<combat::DamageMismatch>& mismatch =
          replay.first_mismatch) {
    owner.combat().NotifyDamageMismatch(
        std::format("summon owner stream skill {} line {}", request.skill_id,
                    mismatch->line),
        mismatch->client, mismatch->server,
        static_cast<uint32_t>(replay.mismatched_targets - 1), context.now);
  }
  if (replay.skipped != combat::CalcDamageSupport::kExact) {
    owner.combat().NotifyCombatNotice(
        combat::CombatNotice::kNotReplayed,
        std::format("summon owner stream skill {} not replayed: {}",
                    request.skill_id,
                    combat::CalcDamageSupportName(replay.skipped)),
        context.now);
  }
  for (size_t kept = 0; kept < context.targets.size(); ++kept) {
    const combat::ReplayTarget& target = context.targets[kept];
    out.exact[kept] = replay.exact(target.index);
    if (!out.exact[kept]) {
      combat::GetFallbackLineBounds(input, target, context.max_damage,
                                    out.bounds[kept]);
    }
  }
}

}  // namespace

void SummonedPool::SetDonorClone(user::User& owner, const bool active) {
  auto& id = owner.donor().clone_id;
  const auto* present = id == 0 ? nullptr : summoned_.Find(id);
  if (present != nullptr && present->is_donor_clone() &&
      present->owner_id() == owner.character_id()) {
    if (!active) {
      owner.field()->user_pool().Broadcast(
          net::packets::summoned::SummonedLeaveField(
              *present, SummonedLeaveType::kDefault));
      summoned_.Erase(id);
      id = 0;
    }
    return;
  }
  id = 0;
  if (!active ||
      std::ranges::any_of(summoned_.objects(), [&](const Summoned& actor) {
        return actor.owner_id() == owner.character_id() &&
               summoned::IsUserCloneSummonedSkill(actor.skill_id());
      })) {
    return;
  }
  constexpr auto kDarkServant =
      skill::SkillIdValue(skill::SkillId::kNightWalker3DarkServant);
  const auto* skill = wz::SkillInfo::Get().GetSkill(kDarkServant);
  if (skill == nullptr || skill->max_level() < 1 ||
      std::cmp_greater(skill->max_level(),
                       std::numeric_limits<uint8_t>::max())) {
    return;
  }
  const auto& pos = owner.position();
  Summoned image(owner.character_id(), kDarkServant,
                 static_cast<uint8_t>(skill->max_level()),
                 {.x = pos.x,
                  .y = pos.y,
                  .foothold = pos.foothold,
                  .left = (pos.move_action & 1) != 0},
                 {.move_ability = summoned::MoveAbility::kWalkClone,
                  .assist_type = summoned::AssistType::kNone},
                 SummonedClock::now(), std::chrono::milliseconds::zero());
  image.set_donor_clone();
  id = summoned_.Insert(image);
  auto* created = summoned_.Find(id);
  created->set_id(id);
  owner.field()->user_pool().Broadcast(
      net::packets::summoned::SummonedEnterField(
          *created, owner.character_data(),
          SummonedEnterType::kCreateSummoned));
}

const Summoned* SummonedPool::Create(
    const Field& field, user::User& owner, const wz::SkillEntry& skill,
    const uint8_t skill_level, const summoned::SummonedPosition& position,
    const summoned::SummonedType type, const SummonedClock::time_point now,
    const std::optional<summoned::SummonedBounds>& bounds,
    const std::optional<summoned::SummonedShowMob>& show_mob) {
  const UserPool& users = field.user_pool();
  if (const size_t out = CountOwned(owner.character_id(), kAllSummonedSkills);
      out >= constants::kMaxSummonedPerUser) {
    util::LogWarn("[Summoned] {} summon {} refused: {} summons out already",
                  owner.character_id(), skill.skill_id(), out);
    return nullptr;
  }
  summoned::SummonedPosition placed = position;
  if (const std::optional<FootholdPoint> floor =
          field.foothold_index().GetFootholdUnderneath(position.x,
                                                       position.y)) {
    placed.foothold = static_cast<uint16_t>(floor->foothold);
  } else {
    placed.foothold = owner.position().foothold;
  }
  auto duration =
      summoned::GetSummonedDuration(owner.character_data(), skill, skill_level);
  if (owner.donor().Has(donor::Perk::kSummonTime)) {
    duration += duration * 21 / util::kPercent;
  }
  Summoned created(owner.character_id(), skill.skill_id(), skill_level, placed,
                   type, now, duration);
  created.set_attack_damage(GetInitAttackDamage(owner, created));
  if (summoned::IsHpDecoySkill(skill.skill_id())) {
    created.SetMaxHp(skill.GetLevelData(skill_level).x());
  }
  if (bounds) {
    created.set_bounds(*bounds);
  }
  if (show_mob) {
    created.set_show_mob(*show_mob);
  }
  if (owner.donor().clone_id != 0 &&
      summoned::IsUserCloneSummonedSkill(skill.skill_id())) {
    SetDonorClone(owner, false);
  }
  created.set_look_id(summoned::GetSummonedLook(owner, skill.skill_id()));
  const ObjectId id = summoned_.Insert(created);
  Summoned* inserted = summoned_.Find(id);
  inserted->set_id(id);
  if (inserted->expires()) {
    const auto effective_expire =
        combat::IsSelfDestructSummonedSkill(inserted->skill_id()) &&
                !inserted->die_attack_taken()
            ? inserted->expire() + constants::kSelfDestructAttackWindow
            : inserted->expire();
    next_expire_ = std::min(next_expire_, effective_expire);
  }
  users.Broadcast(net::packets::summoned::SummonedEnterField(
      *inserted, owner.character_data(), SummonedEnterType::kCreateSummoned));
  return inserted;
}

void SummonedPool::Reregister(Summoned summoned, const user::User& owner,
                              const UserPool& users) {
  summoned.Reregister(owner.position().x, owner.position().y,
                      owner.position().foothold);
  summoned.set_attack_damage(GetInitAttackDamage(owner, summoned));
  const ObjectId id = summoned_.Insert(summoned);
  Summoned* inserted = summoned_.Find(id);
  inserted->set_id(id);
  if (inserted->expires()) {
    const auto effective_expire =
        combat::IsSelfDestructSummonedSkill(inserted->skill_id()) &&
                !inserted->die_attack_taken()
            ? inserted->expire() + constants::kSelfDestructAttackWindow
            : inserted->expire();
    next_expire_ = std::min(next_expire_, effective_expire);
  }
  users.Broadcast(net::packets::summoned::SummonedEnterField(
      *inserted, owner.character_data(),
      SummonedEnterType::kReregisterSummoned));
}

size_t SummonedPool::RemoveOwned(const uint32_t owner_id,
                                 const int32_t skill_id,
                                 const SummonedLeaveType leave,
                                 const UserPool& users,
                                 const std::span<RemovedSummoned> removed) {
  size_t count = 0;
  // Erase moves the last summon into the hole, so walk from the back
  for (size_t index = summoned_.size(); index > 0; --index) {
    const Summoned& summoned = summoned_.objects()[index - 1];
    if (summoned.is_donor_clone() && skill_id == kAllSummonedSkills &&
        summoned.owner_id() == owner_id) {
      users.Broadcast(
          net::packets::summoned::SummonedLeaveField(summoned, leave));
      summoned_.Erase(summoned.id());
      continue;
    }
    if (!IsOwnedBy(summoned, owner_id, skill_id)) {
      continue;
    }
    users.Broadcast(
        net::packets::summoned::SummonedLeaveField(summoned, leave));
    if (count < removed.size()) {
      removed[count++] = RemovedSummoned{.summoned = summoned, .leave = leave};
    }
    summoned_.Erase(summoned.id());
  }
  if (summoned_.empty()) {
    next_expire_ = SummonedClock::time_point::max();
  }
  return count;
}

std::optional<RemovedSummoned> SummonedPool::RemoveOwnedById(
    const uint32_t owner_id, const ObjectId summoned_id,
    const SummonedLeaveType leave, const UserPool& users) {
  const Summoned* summoned = summoned_.Find(summoned_id);
  if (summoned == nullptr || summoned->is_donor_clone() ||
      summoned->owner_id() != owner_id) {
    return std::nullopt;
  }
  const RemovedSummoned removed{.summoned = *summoned, .leave = leave};
  users.Broadcast(net::packets::summoned::SummonedLeaveField(*summoned, leave));
  summoned_.Erase(summoned_id);
  if (summoned_.empty()) {
    next_expire_ = SummonedClock::time_point::max();
  }
  return removed;
}

void SummonedPool::ReregisterCarried(user::User& owner, const UserPool& users,
                                     const SummonedClock::time_point now) {
  const std::vector<Summoned> carried =
      std::exchange(owner.summoned().carried_summoned(), {});
  for (const Summoned& summoned : carried) {
    if (summoned.IsExpired(now)) {
      owner.summoned().OnSummonedRemoved(summoned, SummonedLeaveType::kUpdate);
      continue;
    }
    if (summoned.type().move_ability == summoned::MoveAbility::kStop ||
        CountOwned(owner.character_id(), kAllSummonedSkills) >=
            constants::kMaxSummonedPerUser) {
      owner.summoned().OnSummonedRemoved(summoned,
                                         SummonedLeaveType::kLeaveField);
      continue;
    }
    Reregister(summoned, owner, users);
  }
}

void SummonedPool::TakeOwned(const uint32_t owner_id, const UserPool& users,
                             std::vector<Summoned>& out) {
  for (size_t index = summoned_.size(); index > 0; --index) {
    const Summoned& summoned = summoned_.objects()[index - 1];
    if (summoned.owner_id() != owner_id) {
      continue;
    }
    users.Broadcast(net::packets::summoned::SummonedLeaveField(
        summoned, SummonedLeaveType::kLeaveField));
    if (!summoned.is_donor_clone()) {
      out.push_back(summoned);
    }
    summoned_.Erase(summoned.id());
  }
  if (summoned_.empty()) {
    next_expire_ = SummonedClock::time_point::max();
  }
}

const Summoned* SummonedPool::FindOwned(const uint32_t owner_id,
                                        const int32_t skill_id) const {
  const std::span<const Summoned> all = summoned_.objects();
  const auto found = std::ranges::find_if(all, [&](const Summoned& summoned) {
    return IsOwnedBy(summoned, owner_id, skill_id);
  });
  return found != all.end() ? &*found : nullptr;
}

Summoned* SummonedPool::FindOwned(const uint32_t owner_id,
                                  const int32_t skill_id) {
  const Summoned* found = std::as_const(*this).FindOwned(owner_id, skill_id);
  if (found == nullptr) {
    return nullptr;
  }
  next_expire_ = SummonedClock::time_point{};
  return summoned_.Find(found->id());
}

size_t SummonedPool::CountOwned(const uint32_t owner_id,
                                const int32_t skill_id) const {
  return static_cast<size_t>(
      std::ranges::count_if(summoned_.objects(), [&](const Summoned& summoned) {
        return IsOwnedBy(summoned, owner_id, skill_id);
      }));
}

void SummonedPool::SendEnterField(const user::User& user,
                                  const UserPool& users) const {
  for (const Summoned& summoned : summoned_.objects()) {
    if (summoned.owner_id() == user.character_id()) {
      continue;
    }
    // CSummonedPool::OnCreated 0xD67910 drops a summon whose owner it lacks
    const user::User* owner = users.Find(summoned.owner_id());
    if (owner == nullptr) {
      continue;
    }
    user.socket().SendPacket(net::packets::summoned::SummonedEnterField(
        summoned, owner->character_data(), SummonedEnterType::kDefault));
  }
}

size_t SummonedPool::Update(const SummonedClock::time_point now,
                            const UserPool& users,
                            const std::span<RemovedSummoned> removed) {
  if (!NeedsUpdate(now)) {
    return 0;
  }
  size_t count = 0;
  auto next_expire = SummonedClock::time_point::max();
  for (size_t index = summoned_.size(); index > 0; --index) {
    const Summoned& summoned = summoned_.objects()[index - 1];
    const bool expired =
        summoned.IsExpired(now) &&
        (!combat::IsSelfDestructSummonedSkill(summoned.skill_id()) ||
         summoned.die_attack_taken() ||
         now >= summoned.expire() + constants::kSelfDestructAttackWindow);
    if (!expired || count >= removed.size()) {
      if (summoned.expires()) {
        const auto effective_expire =
            combat::IsSelfDestructSummonedSkill(summoned.skill_id()) &&
                    !summoned.die_attack_taken()
                ? summoned.expire() + constants::kSelfDestructAttackWindow
                : summoned.expire();
        next_expire = std::min(next_expire, effective_expire);
      }
      continue;
    }
    removed[count++] = RemovedSummoned{.summoned = summoned,
                                       .leave = SummonedLeaveType::kUpdate};
    users.Broadcast(net::packets::summoned::SummonedLeaveField(
        summoned, SummonedLeaveType::kUpdate));
    summoned_.Erase(summoned.id());
  }
  next_expire_ = next_expire;
  return count;
}

void SummonedPool::OnMove(const user::User& owner, const ObjectId id,
                          const std::span<const uint8_t> raw_path,
                          const MovePath& path, const UserPool& users) {
  Summoned* summoned = FindOwnedById(summoned_, owner, id, "move");
  if (summoned == nullptr) {
    return;
  }
  if (const MovePathElem* last = path.LastPositioned(); last != nullptr) {
    summoned->OnMove(last->x, last->y, last->fh, last->move_action);
  }
  users.BroadcastCoalesced(
      net::packets::summoned::SummonedMove(*summoned, raw_path), &owner);
}

void SummonedPool::OnAttack(Field& field, user::User& owner,
                            summoned::SummonedAttackRequest& request,
                            const SummonedClock::time_point now) {
  const Summoned* answer_to = nullptr;
  const auto mob_status_capture = field.CaptureMobStatuses(owner);
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[Summoned] {} summon {} attack (skill {}) refused: {}",
                  owner.character_id(), request.summoned_id, request.skill_id,
                  reason);
    owner.combat().NotifyCombatNotice(
        combat::CombatNotice::kRefused,
        std::format("summon skill {} refused: {}", request.skill_id, reason),
        now);
    if (answer_to != nullptr &&
        summoned::IsSummonedAttackDoneSkill(answer_to->skill_id())) {
      owner.socket().SendPacket(net::packets::summoned::SummonedAttackDone(
          *answer_to, false, kNoAttackDoneMob));
    }
  };
  // The client drew CalcDamage +0xA0, or +0 for a jaguar, before it sent it
  combat::SummonedAttackDraws draws;
  combat::AttackDraws owner_draws;
  bool owner_stream = false;
  {
    const Summoned* drawn = summoned_.Find(request.summoned_id);
    if (drawn != nullptr && drawn->is_donor_clone()) {
      return;
    }
    owner_stream = drawn != nullptr &&
                   drawn->owner_id() == owner.character_id() &&
                   combat::DrawsOwnerCalcDamage(drawn->skill_id());
    owner.combat().mutable_summoned_damage_replay().Draw(
        request,
        drawn == nullptr || combat::DrawsSummonedCalcDamage(
                                drawn->skill_id(), drawn->type().assist_type),
        draws);
    if (owner_stream) {
      owner_draws = owner.combat().mutable_damage_replay().DrawTargets(
          static_cast<size_t>(request.target_count));
    }
  }
  if (owner.dead()) {
    refuse("the owner is dead");
    return;
  }
  Summoned* summoned =
      FindOwnedById(summoned_, owner, request.summoned_id, "attack");
  if (summoned == nullptr) {
    return;
  }
  answer_to = summoned;
  const bool die_attack =
      combat::IsSelfDestructSummonedSkill(summoned->skill_id()) &&
      request.action == constants::kDieAttackAction &&
      (summoned->IsExpired(now) ||
       combat::IsEarlyDieAttackSummonedSkill(summoned->skill_id()));
  if (die_attack && summoned->die_attack_taken()) {
    refuse("its die attack came already");
    return;
  }
  if (request.skill_id == summoned::kOwnAttackSkillId) {
    request.skill_id = summoned::ResolveSummonedOwnAttack(owner, *summoned);
  }
  if (!summoned::IsSummonedAttackSkill(summoned->skill_id(),
                                       request.skill_id)) {
    refuse("not an attack of this summon");
    return;
  }
  const summoned::SummonedAttackGateFunction gate =
      summoned::FindSummonedAttackGate(summoned->skill_id(), request.skill_id);
  if (gate != nullptr) {
    const ObjectId id = summoned->id();
    const std::optional<std::string_view> reason =
        gate(owner, *summoned, request, now);
    // The gate may have changed the pool
    summoned = summoned_.Find(id);
    answer_to = summoned;
    if (reason) {
      refuse(*reason);
      return;
    }
    if (summoned == nullptr) {
      return;
    }
  }
  const wz::SkillEntry* entry = wz::SkillInfo::Get().GetSkill(request.skill_id);
  int32_t level = summoned->skill_level();
  if (request.skill_id != summoned->skill_id()) {
    level = skill::ResolveRequestSkillLevel(
                owner.character_data(), request.skill_id,
                skill::kNoSentSkillLevel, util::NowUnixMillis())
                .level;
  }
  if (entry == nullptr || level <= 0) {
    refuse("the attack skill is not learned");
    return;
  }
  const wz::SkillLevelData data = entry->GetLevelData(level);
  const summoned::SummonedAttackInfo* info =
      summoned::GetSummonedAttackInfo(summoned->skill_id());
  const summoned::SummonedAttackInfo* action =
      request.skill_id != summoned->skill_id()
          ? summoned::GetSummonedActionAttackInfo(summoned->skill_id(),
                                                  request.action)
          : nullptr;
  const combat::CharacterDataSkillSource skills(owner.character_data());
  combat::SummonedAttackCount count =
      CountSummonedAttack(owner, *summoned, request, data, info, action, skills,
                          owner.buffs().temporary_stats());
  if (!FitsSummonedAttackCount(request, count)) {
    // The client sent it before the LP 46 that ended a line raising stat
    const auto since = now - constants::kAttackCountGrace;
    std::optional<combat::SummonedAttackCount> grace;
    if (owner.buffs().temporary_stats().HasEndedSince(since)) {
      grace = CountSummonedAttack(
          owner, *summoned, request, data, info, action, skills,
          owner.buffs().temporary_stats().WithEndedSince(since));
    }
    if (!grace || !FitsSummonedAttackCount(request, *grace)) {
      refuse(std::format("{} targets x {} lines, at most {} x {}",
                         request.target_count, request.hit_count,
                         count.max_targets, count.lines));
      return;
    }
    count = *grace;
  }
  // A moving summon's last path can end away from where it attacked
  if (!IsWithin(request.summoned_x, request.summoned_y, summoned->x(),
                summoned->y(), constants::kSummonedPositionSlackX,
                constants::kSummonedPositionSlackY)) {
    const bool moves =
        summoned->type().move_ability != summoned::MoveAbility::kStop;
    if (!moves ||
        !IsWithin(request.summoned_x, request.summoned_y, owner.position().x,
                  owner.position().y, constants::kMovingSummonedOwnerRangeX,
                  constants::kMovingSummonedOwnerRangeY)) {
      refuse("summon away from the server position");
      return;
    }
    summoned->OnMove(request.summoned_x, request.summoned_y,
                     summoned->foothold(), summoned->move_action());
  }
  // TryDoingAttackManual 0xD5AC24 aims a death summon from its owner
  const bool from_owner =
      combat::IsBMageSummonedDeathSkill(summoned->skill_id());
  if (from_owner &&
      !IsWithin(request.user_x, request.user_y, summoned->x(), summoned->y(),
                constants::kSummonedPositionSlackX,
                constants::kSummonedPositionSlackY) &&
      !IsWithin(request.user_x, request.user_y, owner.position().x,
                owner.position().y, constants::kMovingSummonedOwnerRangeX,
                constants::kMovingSummonedOwnerRangeY)) {
    refuse("owner away from the server position");
    return;
  }
  const std::span<const summoned::SummonedAttackTarget> targets =
      request.target_list();
  for (size_t index = 0; index < targets.size(); ++index) {
    const summoned::SummonedAttackTarget& target = targets[index];
    if (target.mob_id == 0 ||
        std::ranges::contains(targets.first(index), target.mob_id,
                              &summoned::SummonedAttackTarget::mob_id)) {
      refuse("a mob listed twice or with id 0");
      return;
    }
    if (std::ranges::any_of(std::span(target.damage).first(request.hit_count),
                            [](const int32_t damage) { return damage < 0; })) {
      refuse("negative damage");
      return;
    }
    const mob::Mob* mob = field.mob_pool().Find(target.mob_id);
    if (mob != nullptr && !mob->IsRefImgMobId(target.template_id)) {
      refuse("a mob of another template");
      return;
    }
  }
  if (die_attack) {
    util::LogInfo("[Summoned] {} summon {} die attack", owner.character_id(),
                  summoned->id());
    summoned->TakeDieAttack();
    if (summoned->expires()) {
      next_expire_ = std::min(next_expire_, summoned->expire());
    }
  } else if (!summoned->TryAttack(now) && gate == nullptr) {
    // A gated attack is paced by its gate, a jaguar skill by its LP 720
    refuse("sooner than the attack interval");
    return;
  }

  const summoned::SummonedAttackInfo* range = action != nullptr ? action : info;
  combat::AttackReach reach = combat::GetAttackReach(data);
  if (range != nullptr && range->has_range) {
    reach.x = std::max({reach.x, std::abs(range->lt_x), std::abs(range->rb_x)});
    reach.y = std::max({reach.y, std::abs(range->lt_y), std::abs(range->rb_y)});
  }
  reach.x += constants::kSummonedPositionSlackX;
  reach.y += constants::kSummonedPositionSlackY;
  const combat::AttackerStat attacker_stat = combat::MakeAttackerStat(
      owner.character_data(), owner.stat().basic_stat(),
      owner.stat().secondary_stat(), owner.buffs().temporary_stats());
  int64_t max_damage =
      summoned::IsWildHunterSummonJaguar(summoned->skill_id())
          ? GetJaguarMaxDamage(attacker_stat, request.skill_id)
          : combat::GetProvisionalMaxDamage(attacker_stat, data);
  // get_summoned_attack_damage 0xCDE9D0: a die attack deals selfDestruction%
  if (die_attack && data.damage() > 0 && data.self_destruction() > 0) {
    max_damage = max_damage * data.self_destruction() / data.damage();
  }
  // Copied out: a kill may level the owner up, and nothing then holds the slot
  const Summoned attacker = *summoned;
  const int32_t origin_x = from_owner ? request.user_x : attacker.x();
  const int32_t origin_y = from_owner ? request.user_y : attacker.y();
  const auto* bounds =
      attacker.bounds() && !die_attack ? &*attacker.bounds() : nullptr;
  const FieldPoint center =
      bounds != nullptr ? FieldPoint{.x = (bounds->left + bounds->right) / 2,
                                     .y = (bounds->top + bounds->bottom) / 2}
                        : FieldPoint{.x = origin_x, .y = origin_y};
  const int32_t job = owner.character_data().character_stat().job;
  summoned::SummonedAttackRequest accepted = request;
  accepted.target_count = 0;
  std::array<combat::ReplayTarget, summoned::kMaxSummonedAttackTargets>
      replay_targets{};
  for (size_t index = 0; index < targets.size(); ++index) {
    const summoned::SummonedAttackTarget& target = targets[index];
    const mob::Mob* mob = field.mob_pool().Find(target.mob_id);
    if (mob == nullptr || mob->dead()) {
      util::LogDebug("[Summoned] {} summon hit mob {} after it died",
                     owner.character_id(), target.mob_id);
      continue;
    }
    const auto point = mob::GetMobTargetPoint(*mob, center);
    // TryDoingAttack 0xD55C80 uses the bounded summon's placement rectangle
    const bool in_reach =
        bounds != nullptr
            ? bounds->Contains(point.x, point.y,
                               constants::kSummonedPositionSlackY)
            : IsWithin(point.x, point.y, origin_x, origin_y, reach.x, reach.y);
    if (!in_reach) {
      util::LogWarn(
          "[Summoned] {} summon {} attack on mob {} skipped: mob at ({}, {}), "
          "aimed from ({}, {})",
          owner.character_id(), attacker.id(), target.mob_id, mob->x(),
          mob->y(), origin_x, origin_y);
      owner.combat().NotifyCombatNotice(
          combat::CombatNotice::kSkipped,
          std::format("summon skill {} on mob {} skipped: out of reach",
                      request.skill_id, mob->template_id()),
          now);
      continue;
    }
    combat::FillReplayTarget(replay_targets[accepted.target_count], index, *mob,
                             owner.buffs().temporary_stats(), job,
                             owner.character_id());
    accepted.targets[accepted.target_count++] = target;
  }

  // The client's own lines where the replay matched them, else the bound
  const SummonedReplayContext context{
      .owner = &owner,
      .attacker = &attacker,
      .request = &request,
      .count = count,
      .skills = &skills,
      .targets = std::span(replay_targets).first(accepted.target_count),
      .max_damage = max_damage,
      .now = now};
  SummonedLineBounds lines;
  if (owner_stream) {
    BoundOwnerStreamLines(context, owner_draws, *entry, level, lines);
  } else {
    BoundSummonedStreamLines(context, draws, lines);
  }
  for (size_t kept_index = 0; kept_index < accepted.target_count;
       ++kept_index) {
    if (lines.exact[kept_index]) {
      continue;
    }
    const std::array<int64_t, summoned::kMaxSummonedAttackHits>& bounds =
        lines.bounds[kept_index];
    summoned::SummonedAttackTarget& kept = accepted.targets[kept_index];
    for (size_t line = 0; line < request.hit_count; ++line) {
      int32_t& damage = kept.damage[line];
      if (damage > bounds[line]) {
        util::LogWarn(
            "[Summoned] {} summon skill {} line {} above the bound {}, "
            "clamped",
            owner.character_id(), request.skill_id, damage, bounds[line]);
        owner.combat().NotifyCombatNotice(
            combat::CombatNotice::kClamped,
            std::format("summon skill {}: line {} cut to {}", request.skill_id,
                        damage, bounds[line]),
            now);
        damage = static_cast<int32_t>(bounds[line]);
      }
    }
  }

  field.user_pool().BroadcastCoalesced(
      net::packets::summoned::SummonedAttack(attacker, OwnerLevel(owner),
                                             accepted),
      &owner);
  combat::AttackResult result;
  for (size_t kept = 0; kept < accepted.target_count; ++kept) {
    const auto& target = accepted.targets[kept];
    const mob::Mob* hit = field.mob_pool().Find(target.mob_id);
    const int16_t hit_x = hit == nullptr ? target.mob_x : hit->x();
    const int16_t hit_y = hit == nullptr ? target.mob_y : hit->y();
    // The sent id may be a changeImg image of the mob's own template
    const int32_t hit_template_id =
        hit == nullptr ? target.template_id : hit->template_id();
    const MobDamageOutcome damage = field.DamageMob(
        target.mob_id,
        MobDamageRequest{.attacker = owner.character_id(),
                         .amount = accepted.TotalDamage(target),
                         .source = mob::MobDamageSource::kSummonAttack,
                         .show_hp_to = &owner},
        now);
    if (!damage.applied) {
      continue;
    }
    result.targets[result.target_count++] =
        combat::AttackTargetResult{.mob_id = target.mob_id,
                                   .template_id = hit_template_id,
                                   .damage = damage.dealt,
                                   .killed = damage.killed,
                                   .critical = false,
                                   .x = hit_x,
                                   .y = hit_y};
    if (damage.killed && owner.field() != &field) {
      return;
    }
  }
  if (const summoned::SummonedAttackHandlerFunction handler =
          summoned::FindSummonedAttackHandler(attacker.skill_id(),
                                              request.skill_id)) {
    handler(owner, attacker, accepted, data, result);
  }
  // 0xD48B60 sends no CP 506 after it: the client waits for LP 748
  if (die_attack && owner.field() == &field) {
    std::ignore = owner.summoned().RemoveSummonedById(
        attacker.id(), SummonedLeaveType::kSelfDestruct);
  }
}

std::optional<SummonedDecoyHit> SummonedPool::OnHit(
    const Field& field, const user::User& owner,
    const summoned::SummonedHitRequest& hit, const int32_t relay_damage) {
  Summoned* summoned = FindOwnedById(summoned_, owner, hit.summoned_id, "hit");
  if (summoned == nullptr || summoned->is_donor_clone()) {
    return std::nullopt;
  }
  const bool names_mob = summoned::IsSummonedHitWithMobId(summoned->skill_id());
  int64_t max_damage = 0;
  if (hit.attack_index > summoned::kSummonedHitNoMob) {
    const mob::MobSpawnStats stats = mob::GetMobSpawnStats(
        field.field_id(), hit.mob_template_id,
        server::GetServerSettings().IsBuffedChannel(field.channel_id()));
    const wz::MobTemplate* mob =
        stats.forced_stat != nullptr
            ? stats.forced_stat
            : wz::MobInfo::Get().GetMobTemplate(hit.mob_template_id);
    if (mob == nullptr) {
      util::LogWarn("[Summoned] {} summon {} hit refused: unknown mob {}",
                    owner.character_id(), summoned->id(), hit.mob_template_id);
      return std::nullopt;
    }
    max_damage = combat::GetMaxMobDamage(*mob, hit.attack_index);
  }
  if (hit.has_mob_id != names_mob || hit.damage < 0 ||
      (hit.attack_index > summoned::kSummonedHitNoMob &&
       hit.damage > max_damage)) {
    util::LogWarn("[Summoned] {} summon {} hit refused: damage {} index {}",
                  owner.character_id(), summoned->id(), hit.damage,
                  hit.attack_index);
    return std::nullopt;
  }
  std::optional<SummonedDecoyHit> decoy;
  if (summoned->max_hp() > 0) {
    const mob::Mob* attacker =
        hit.has_mob_id ? field.mob_pool().Find(hit.mob_id) : nullptr;
    const bool attacker_near = attacker != nullptr && !attacker->dead() &&
                               attacker->template_id() == hit.mob_template_id &&
                               std::abs(attacker->x() - summoned->x()) <=
                                   constants::kDecoyHitMobRangeX &&
                               std::abs(attacker->y() - summoned->y()) <=
                                   constants::kDecoyHitMobRangeY;
    if (hit.has_mob_id && !attacker_near) {
      util::LogDebug(
          "[Summoned] {} summon {} hit names mob {} that is gone, far or not "
          "template {}",
          owner.character_id(), summoned->id(), hit.mob_id,
          hit.mob_template_id);
    }
    const int32_t taken = summoned->TakeDamage(hit.damage);
    decoy = SummonedDecoyHit{.summoned_id = summoned->id(),
                             .skill_id = summoned->skill_id(),
                             .mob_id = attacker_near ? hit.mob_id : 0,
                             .taken = taken,
                             .dead = summoned->hp() <= 0};
    if (taken > 0) {
      field.user_pool().BroadcastCoalesced(
          net::packets::summoned::SummonedHPTagUpdate(*summoned), nullptr);
    }
  }
  if (summoned->TryHit(SummonedClock::now())) {
    summoned::SummonedHitRequest relayed = hit;
    relayed.damage = relay_damage;
    field.user_pool().BroadcastCoalesced(
        net::packets::summoned::SummonedHit(*summoned, relayed), &owner);
  }
  return decoy;
}

void SummonedPool::OnSkill(const Field& field, user::User& requester,
                           const summoned::SummonedSkillRequest& request,
                           const SummonedClock::time_point now) {
  const auto refuse = [&](const std::string_view reason) {
    util::LogWarn("[Summoned] {} summon {} skill {} refused: {}",
                  requester.character_id(), request.summoned_id,
                  request.skill_id, reason);
  };
  if (requester.dead()) {
    refuse("the requester is dead");
    return;
  }
  Summoned* summoned = summoned_.Find(request.summoned_id);
  if (summoned != nullptr && summoned->is_donor_clone()) {
    return;
  }
  if (summoned == nullptr) {
    util::LogDebug("[Summoned] {} skill for summon {}, which is gone",
                   requester.character_id(), request.summoned_id);
    return;
  }
  const user::User* owner = &requester;
  if (summoned->owner_id() != requester.character_id()) {
    owner = summoned::IsSummonedPartySkill(summoned->skill_id())
                ? field.user_pool().Find(summoned->owner_id())
                : nullptr;
    if (owner == nullptr || !IsSummonedOwnerPartyMember(*owner, requester)) {
      refuse(std::format("summon {} belongs to {}, not a party member's",
                         summoned->id(), summoned->owner_id()));
      return;
    }
  }
  if (request.tail.size() > constants::kMaxSummonedSkillTailBytes) {
    refuse("malformed");
    return;
  }
  const summoned::SummonedSkillHandlerFunction handler =
      summoned::FindSummonedSkillHandler(summoned->skill_id(),
                                         request.skill_id);
  if (handler == nullptr) {
    refuse("no summon skill handler");
    return;
  }
  const skill::RequestSkillLevel resolved = skill::ResolveRequestSkillLevel(
      owner->character_data(), request.skill_id, skill::kNoSentSkillLevel,
      util::NowUnixMillis());
  const wz::SkillEntry* entry = resolved.server.entry;
  const int32_t level = resolved.level;
  if (entry == nullptr || resolved.refused()) {
    refuse("the owner has not learned the skill");
    return;
  }
  const ObjectId id = summoned->id();
  if (!handler(requester, *summoned, *entry, level, request, now) ||
      (request.action & kSummonedSkillActionMask) == kSummonedSkillNoAction) {
    return;
  }
  // The handler may have changed the pool, so find the summon again
  if (const Summoned* after = summoned_.Find(id); after != nullptr) {
    field.user_pool().BroadcastCoalesced(
        net::packets::summoned::SummonedSkill(*after, request.action),
        &requester);
  }
}

void SummonedPool::OnAction(const user::User& owner,
                            const summoned::SummonedActionRequest& request,
                            const UserPool& users) {
  const Summoned* summoned =
      FindOwnedById(summoned_, owner, request.summoned_id, "action");
  if (summoned == nullptr) {
    return;
  }
  users.BroadcastCoalesced(net::packets::summoned::SummonedActionChange(
                               *summoned, request.left, request.action),
                           &owner);
}

}  // namespace lonems::game::field
