#include "user/combat/user_combat.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <expected>
#include <format>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/combat/active_skill_consume.h"
#include "game/combat/add_attack.h"
#include "game/combat/attack_handler.h"
#include "game/combat/calc_damage/attack_post_step.h"
#include "game/combat/calc_damage/calc_damage.h"
#include "game/combat/calc_damage/set_damaged.h"
#include "game/combat/combat.h"
#include "game/combat/damage_replay.h"
#include "game/combat/summoned_damage_replay.h"
#include "game/constants/field/field_attack_obj_constants.h"
#include "game/constants/skill/combat_constants.h"
#include "game/constants/skill/skill_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/field/side_scroll_fly_shooting/side_scroll_fly_shooting.h"
#include "game/inventory/inventory.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item_use.h"
#include "game/job/job.h"
#include "game/job/job_event.h"
#include "game/mob/mob.h"
#include "game/mob/mob_geometry.h"
#include "game/mob/mob_skill.h"
#include "game/skill/skill.h"
#include "game/skill/skill_id.h"
#include "game/skill/skill_level.h"
#include "game/skill/vehicle_only_skill.h"
#include "game/skill/voyage/voyage_skill.h"
#include "game/summoned/summoned.h"
#include "net/client_socket.h"
#include "net/opcodes.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "server/server_config.h"
#include "user/combat/user_force_atom.h"
#include "user/combat/user_skills.h"
#include "user/companion/user_companion.h"
#include "user/companion/user_summoned.h"
#include "user/inventory/user_inventory.h"
#include "user/inventory/user_item_upgrade.h"
#include "user/social/user_guild.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/scope_exit.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/skill_info.h"

namespace lonems::user {

namespace {

DamageSeeds MakeDamageSeeds() {
  thread_local std::mt19937 generator{std::random_device{}()};
  DamageSeeds seeds{};
  for (uint32_t& seed : seeds) {
    seed = generator();
  }
  return seeds;
}

using game::mob::IsMobSkillMorphed;

game::summoned::Summoned* DonorSkillClone(User& user, const int32_t skill_id) {
  if (user.donor().clone_id == 0 || !game::combat::IsUserCloneSkill(skill_id) ||
      game::donor::CloneDamageRate(user) <= 0) {
    return nullptr;
  }
  return user.field()->summoned_pool().Find(user.donor().clone_id);
}

void RecordDonorCloneParent(User& user, const uint32_t actor_id,
                            const int32_t skill_id, const uint32_t now) {
  if (auto* actor = DonorSkillClone(user, skill_id);
      actor != nullptr && actor->id() == actor_id) {
    actor->RecordCloneSkill({.skill_id = skill_id, .update_time = now});
  }
}

bool TakeDonorCloneParent(game::summoned::Summoned& actor,
                          const int32_t skill_id, const uint32_t now) {
  const auto* front = actor.FrontCloneSkill(now);
  if (front == nullptr || front->skill_id != skill_id) {
    return false;
  }
  constexpr uint32_t kCloneArrivalSlackMs = 100;
  const auto elapsed = game::summoned::CloneSkillElapsed(*front, now);
  if (!elapsed ||
      *elapsed + kCloneArrivalSlackMs <
          game::summoned::GetUserCloneSummonedDelayTime(actor.skill_id())) {
    return false;
  }
  actor.PopCloneSkills(now, true);
  return true;
}

}  // namespace

struct UserCombat::ReplayState {
  std::array<game::combat::FreshMobStatus,
             game::constants::kMaxFreshMobStatuses>
      fresh_mob_statuses;
  game::combat::DamageReplay damage_replay;
  game::combat::MobHitReplay mob_hit_replay;
  game::combat::SummonedDamageReplay summoned_damage_replay;
};

bool UserCombat::SetClientCalcDamageValue(const int32_t skill_id,
                                          const size_t index,
                                          const int64_t value) {
  if (index >= game::skill::kSkillValueCount) {
    return false;
  }
  std::array<int64_t, game::skill::kSkillValueCount> values{};
  for (size_t slot = 0; slot < values.size(); ++slot) {
    values[slot] = user_.skills().mutable_skill_values().Get(skill_id, slot);
  }
  values[index] = value;
  return SetClientCalcDamageValues(skill_id, values);
}

bool UserCombat::SetClientCalcDamageValues(
    const int32_t skill_id, const std::span<const int64_t> values) {
  game::skill::ClientCalcDamageValues::Values set{};
  std::copy_n(values.begin(), std::min(values.size(), set.size()), set.begin());
  game::skill::ClientCalcDamageValues::Values latest{};
  for (size_t slot = 0; slot < latest.size(); ++slot) {
    latest[slot] = user_.skills().mutable_skill_values().Get(skill_id, slot);
  }
  const bool changed = set != latest;
  if (changed) {
    if (std::ranges::all_of(set,
                            [](const int64_t value) { return value == 0; })) {
      user_.skills().ClearSkillValues(skill_id);
    } else {
      for (size_t slot = 0; slot < set.size(); ++slot) {
        if (!user_.skills().SetSkillValue(skill_id, slot, set[slot])) {
          return false;
        }
      }
    }
  }
  if (user_.buffs().mutable_in_set_field_stat_events()) {
    client_calc_damage_values_.ApplyAtSetField(skill_id, set, changed);
  } else if (changed) {
    client_calc_damage_values_.Push(skill_id, set);
  }
  return true;
}

void UserCombat::OnThrowGrenade(
    const game::combat::ThrowGrenadeRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto drop = [&](const std::string_view reason) {
    util::LogWarn("[User] {} grenade {} of skill {} refused: {}",
                  user_.character_id(), request.key, request.skill_id, reason);
  };
  if (user_.field() == nullptr || user_.dead()) {
    drop("not alive in a field");
    return;
  }
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(request.skill_id);
  if (skill == nullptr || !game::combat::IsRushBombSkill(request.skill_id)) {
    drop("not a grenade skill");
    return;
  }
  const game::skill::RequestSkillLevel resolved =
      user_.skills().ResolveRequestSkillLevel(
          request.skill_id, game::skill::kNoSentSkillLevel, now);
  if (resolved.refused()) {
    drop("not learned");
    return;
  }
  auto* soda = DonorSkillClone(user_, request.skill_id);
  const bool soda_throw =
      soda != nullptr && std::cmp_equal(soda->skill_id(), request.summoned_id);
  const auto tick = static_cast<uint32_t>(util::SteadyMillis(now));
  if (soda_throw && !TakeDonorCloneParent(*soda, request.skill_id, tick)) {
    return;
  }
  const auto soda_id = soda == nullptr ? 0 : soda->id();
  const std::optional<game::field::ObjectId> clone =
      soda_throw ? std::optional(soda_id)
                 : FindCloneSummoned(request.summoned_id);
  if (!clone) {
    drop("no clone summon of its skill");
    return;
  }
  const bool proc = game::combat::IsProcRushBombSkill(request.skill_id);
  // A throw an accepted attack paid for may land anywhere in its reach
  const std::optional<game::combat::AttackReach> paid =
      proc ? std::nullopt
           : game::combat::TakePaidGrenade(user_, request.skill_id, now);
  const int32_t offset_x =
      game::combat::GetGrenadeThrowOffsetX(request.skill_id);
  const int32_t thrown_from_x =
      user_.position().x + (request.left ? -offset_x : offset_x);
  if (std::abs(request.x - thrown_from_x) >
          game::constants::kGrenadeThrowSlack + (paid ? paid->x : 0) ||
      std::abs(request.thrower_y - user_.position().y) >
          game::constants::kGrenadeThrowSlack) {
    drop("thrown away from the user");
    return;
  }
  if (grenades_.Find(request.key) != nullptr ||
      user_.skills().IsSkillCoolingDown(request.skill_id, now)) {
    drop("a live key or the cooltime");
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
  game::combat::ActiveSkillConsume consume{
      .result = game::combat::ConsumeResult::kOk};
  // CheckConsumeForActiveSkill 0x14C1210 costs a clone's throw no MP
  if (!proc && !paid && *clone == 0) {
    consume = user_.skills().CheckActiveSkillConsume(request.skill_id,
                                                     resolved.level, now, true);
  }
  if (!consume.ok()) {
    drop(game::combat::ConsumeResultName(consume.result));
    return;
  }
  const wz::SkillLevelData data = skill->GetLevelData(resolved.level);
  const std::chrono::milliseconds time =
      game::combat::GrenadeLife(request.skill_id, data.time());
  const bool bombs =
      game::combat::GetGrenadeExplosionSkill(request.skill_id) != 0;
  const auto life = std::min<std::chrono::milliseconds>(
                        time, game::constants::kGrenadeMaxLife) +
                    game::constants::kGrenadeLifeSlack +
                    (bombs ? game::constants::kGrenadeThrowDelaySlack
                           : std::chrono::milliseconds{0});
  if (!grenades_.Add(game::combat::Grenade{
          .key = request.key,
          .donor_clone_id = soda_throw ? soda_id : 0,
          .skill_id = request.skill_id,
          .level = resolved.level,
          .expires = now + life,
          .explodes_from =
              now + time - game::constants::kGrenadeExplosionEarlySlack,
          .last_pass = std::nullopt,
          .last_chain = std::nullopt,
          .mob_hits = 0,
          .max_mob_hits = game::combat::IsReflectBombSkill(request.skill_id)
                              ? std::max(data.attack_count(), 1)
                              : 0,
          .x = request.x,
          .y = request.y,
          .travel_x = std::max(data.x(), 0),
          .speed_x = game::combat::GetGrenadeSpeedX(request.skill_id, data.t()),
          .moving_since = now})) {
    drop("no free grenade slot");
    return;
  }
  if (!user_.skills().TakeSkillCooltime(*skill, resolved.level, now)) {
    grenades_.Remove(request.key);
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
  if (soda_id != 0 && request.summoned_id == 0) {
    RecordDonorCloneParent(user_, soda_id, request.skill_id, tick);
  }
  user_.field()->user_pool().Broadcast(
      net::packets::user_remote::UserThrowGrenade(user_.character_id(), request,
                                                  resolved.level),
      &user_);
}

void UserCombat::OnShotBodyRequest(
    const game::field::B2BodyRequest& request,
    const std::chrono::steady_clock::time_point now) {
  const auto drop = [&](const std::string_view reason) {
    util::LogWarn("[User] {} body of skill {} refused: {}",
                  user_.character_id(), request.skill_id, reason);
  };
  if (user_.field() == nullptr || user_.dead()) {
    drop("not alive in a field");
    return;
  }
  // The CP 106 shot before it paid the MP and the cooltime
  const std::optional<ShotBodyPermit> permit =
      std::exchange(shot_body_permit_, std::nullopt);
  if (!permit || permit->skill_id != request.skill_id || now > permit->expire) {
    drop("no paid shot of it");
    return;
  }
  user_.field()->field_attack_obj_pool().OnB2BodyRequest(
      user_, request, user_.field()->field_id(), now,
      user_.field()->user_pool());
}

void UserCombat::OnDestroyGrenade(
    const game::combat::DestroyGrenadeRequest& request) {
  if (!grenades_.Remove(request.key) || user_.field() == nullptr) {
    return;
  }
  user_.field()->user_pool().Broadcast(
      net::packets::user_remote::UserDestroyGrenade(user_.character_id(),
                                                    request.key),
      &user_);
}

void UserCombat::ClearGrenades() {
  std::array<uint32_t, game::constants::kMaxGrenades> keys{};
  const size_t count = grenades_.TakeAll(keys);
  if (user_.field() == nullptr) {
    return;
  }
  for (const uint32_t key : std::span(keys).first(count)) {
    user_.field()->user_pool().Broadcast(
        net::packets::user_remote::UserDestroyGrenade(user_.character_id(),
                                                      key),
        &user_);
  }
}

bool UserCombat::TakeGrenadePass(
    const game::combat::AttackRequest& request, const wz::SkillLevelData& data,
    const std::chrono::steady_clock::time_point now) {
  if (!game::combat::IsRushBombSkill(request.skill_id) ||
      grenades_.Find(request.grenade) == nullptr) {
    return false;
  }
  const std::chrono::milliseconds interval =
      std::max(game::combat::GetRushBombPassInterval(request.skill_id,
                                                     data.attack_delay()) -
                   game::constants::kGrenadePassSlack,
               std::chrono::milliseconds::zero());
  return grenades_.TakePass(request.grenade, request.skill_id, interval,
                            request.target_count, now);
}

std::optional<std::string_view> UserCombat::CheckAreaDotAttack(
    const game::combat::AttackRequest& request, const wz::SkillLevelData& data,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr ||
      !game::skill::IsAreaDotSkill(request.skill_id)) {
    return "not an area skill";
  }
  if (request.target_count > game::constants::kMaxAreaDotTargets) {
    return "too many targets";
  }
  game::field::AffectedAreaPool& areas = user_.field()->affected_area_pool();
  const auto hit_interval = [&](const game::field::AffectedArea& area) {
    int32_t sub_time = data.sub_time();
    if (sub_time <= 0 && area.skill_id != request.skill_id) {
      const wz::SkillEntry* own = wz::SkillInfo::Get().GetSkill(area.skill_id);
      sub_time = own != nullptr ? own->GetLevelData(area.level).sub_time() : 0;
    }
    const std::chrono::milliseconds spacing =
        sub_time > 0 ? std::chrono::milliseconds(sub_time)
                     : game::constants::kAreaTick;
    return std::max(spacing - game::constants::kAreaDotSlack,
                    std::chrono::milliseconds::zero());
  };
  const game::field::AffectedArea* area =
      areas.Find(static_cast<game::field::ObjectId>(request.affected_area_id));
  if (area == nullptr || area->owner_id != user_.character_id() ||
      game::skill::GetAreaDotAttackSkill(area->skill_id) != request.skill_id ||
      !area->IsInAttackPhase(now, game::constants::kAreaPhaseSlack)) {
    return "not an own area in its attack phase";
  }
  const std::chrono::milliseconds interval = hit_interval(*area);
  for (const game::combat::AttackTarget& target : request.target_list()) {
    const game::field::FieldPoint point{.x = target.x, .y = target.y};
    if (!area->rect.Contains(point, game::constants::kAreaDotRectSlack)) {
      return "a target outside its area";
    }
    if (!areas.TakeDotHit(area->id, target.mob_id, interval, now)) {
      return "a target hit again before the area's subTime";
    }
  }
  return std::nullopt;
}

namespace {}  // namespace

// Combat (CUserLocal attacks, hits and keydown holds)

game::combat::AttackCount UserCombat::GetAttackCount(
    const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
    const int32_t skill_level,
    const game::combat::CalcDamageSkillSource& skills) const {
  return GetAttackCount(request, skill, skill_level, skills,
                        user_.buffs().temporary_stats());
}

game::combat::AttackCount UserCombat::GetAttackCount(
    const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
    const int32_t skill_level,
    const game::combat::CalcDamageSkillSource& skills,
    const game::stat::TemporaryStats& temporary) const {
  game::combat::AttackCountInput input = game::combat::MakeAttackCountInput(
      user_.character_data(), user_.stat().basic_stat(),
      user_.stat().passive_skill_data(), temporary, skills, request, skill,
      skill_level,
      user_.field() == nullptr ? 0
                               : user_.field()->field_template().field_type());
  input.voyage_target_up =
      game::skill::GetVoyageTargetUp(user_, request.skill_id);
  return game::combat::GetAttackCount(input);
}

std::optional<game::combat::RepeatSkill> UserCombat::FindRepeatAttack(
    const int32_t skill_id, const wz::SkillLevelData& skill,
    const std::chrono::steady_clock::time_point now) const {
  if (game::combat::IsRepeatCastSkill(skill_id)) {
    if (repeat_skill_ && repeat_skill_->skill_id == skill_id &&
        !repeat_skill_->stat && now <= repeat_skill_->end) {
      return repeat_skill_;
    }
    return std::nullopt;
  }
  if (!game::combat::IsTemporaryStatRepeatSkill(skill_id)) {
    return std::nullopt;
  }
  const game::stat::TemporaryStats* stats = &user_.buffs().temporary_stats();
  std::optional<game::stat::CharacterTemporaryStat> stat =
      game::combat::GetRepeatSkillStat(skill_id,
                                       user_.buffs().temporary_stats());
  game::stat::TemporaryStats grace;
  const auto since = now - game::constants::kAttackCountGrace;
  if (!stat && user_.buffs().temporary_stats().HasEndedSince(since)) {
    user_.buffs().temporary_stats().CopyWithEndedSince(grace, since);
    stat = game::combat::GetRepeatSkillStat(skill_id, grace);
    stats = &grace;
  }
  if (!stat) {
    return std::nullopt;
  }
  const game::stat::TemporaryStatEntry* entry = stats->Get(*stat);
  const auto started = entry != nullptr ? entry->start : now;
  if (repeat_skill_ && repeat_skill_->skill_id == skill_id &&
      repeat_skill_->stat == stat && repeat_skill_->started == started) {
    return repeat_skill_;
  }
  return game::combat::MakeTemporaryStatRepeat(skill_id, *stat, skill, started);
}

const game::combat::DamageReplay& UserCombat::damage_replay() const {
  return replay_state_->damage_replay;
}

game::combat::DamageReplay& UserCombat::mutable_damage_replay() {
  return replay_state_->damage_replay;
}

const game::combat::MobHitReplay& UserCombat::mob_hit_replay() const {
  return replay_state_->mob_hit_replay;
}

game::combat::MobHitReplay& UserCombat::mutable_mob_hit_replay() {
  return replay_state_->mob_hit_replay;
}

const game::combat::SummonedDamageReplay& UserCombat::summoned_damage_replay()
    const {
  return replay_state_->summoned_damage_replay;
}

game::combat::SummonedDamageReplay&
UserCombat::mutable_summoned_damage_replay() {
  return replay_state_->summoned_damage_replay;
}

std::span<const game::combat::FreshMobStatus> UserCombat::fresh_mob_statuses()
    const {
  return std::span(replay_state_->fresh_mob_statuses)
      .first(fresh_mob_status_count_);
}

void UserCombat::RecordFreshMobStatus(
    const game::mob::Mob& mob, const game::mob::MobStatFlag stat,
    const std::chrono::steady_clock::time_point now) {
  const auto found =
      std::ranges::find_if(fresh_mob_statuses(), [&](const auto& entry) {
        return entry.mob_id == mob.object_id() && entry.stat == stat;
      });
  if (found != fresh_mob_statuses().end() ||
      fresh_mob_status_count_ == replay_state_->fresh_mob_statuses.size()) {
    return;
  }
  auto& entry = replay_state_->fresh_mob_statuses[fresh_mob_status_count_++];
  entry = {.mob_id = mob.object_id(),
           .stat = stat,
           .stat_index = mob.calc_damage_stat_index(),
           .at = now};
  if (const auto* before = mob.GetTemporaryStat(stat)) {
    entry.before = *before;
  }
}

game::combat::AttackReplayInput UserCombat::MakeAttackReplayInput(
    const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
    const game::combat::CalcDamageSkillSource& skills,
    const game::combat::AttackCount& count) const {
  const game::field::Ar01AreaPad ar01 =
      user_.field() == nullptr ? game::field::Ar01AreaPad{}
                               : user_.field()->GetAr01AreaPad(
                                     user_, game::field::FieldClock::now());
  const game::combat::ReplaySession session{
      .character_id = user_.character_id(),
      .party_id = static_cast<int32_t>(user_.party().party_members().party_id),
      .skill_values = &client_calc_damage_values_.applied(),
      .next_attack_critical =
          replay_state_->damage_replay.next_attack_critical(),
      .field_type = user_.field() == nullptr
                        ? 0
                        : user_.field()->field_template().field_type(),
      .star_force_class = GetStarForceClass(),
      .additional = &user_.stat().additional_item_effect(),
      .final_attack_source_skill = final_attack_source_skill_,
      .ar01_pad = ar01.pad,
      .ar01_alternative = ar01.alternative};
  // CUserZeroSub 0x157E8C5 / 0x15839F2: the standby form's passives
  const bool zero_sub = request.zero_tag != 0 &&
                        user_.stat().zero_sub_passive_skill_data() != nullptr;
  game::combat::AttackReplayInput input = game::combat::MakeAttackReplayInput(
      session, user_.character_data(), user_.stat().basic_stat(),
      user_.stat().secondary_stat(),
      zero_sub ? *user_.stat().zero_sub_passive_skill_data()
               : user_.stat().passive_skill_data(),
      user_.buffs().temporary_stats(), skills, request, skill, count);
  // The Zero sub senders pass a new, empty mMicroBuffEndTime ZMap
  if (request.zero_tag == 0) {
    input.user.micro_buff_end_times =
        std::span(micro_buffs_).first(micro_buff_count_);
  }
  const game::stat::PassiveSkillData& psd =
      zero_sub ? *user_.stat().zero_sub_passive_skill_data()
               : user_.stat().passive_skill_data();
  const std::optional<size_t> counted =
      TakeEarlierAttackCount(input, session, skills, skill, psd);
  AddCalcDamageValuesVariants(input);
  game::combat::AddSkillReplayVariants(user_, input);
  AddGuidedBulletVariant(input);
  if (counted) {
    AddTemporaryVariants(
        input, session, skills, skill, psd,
        (*temporary_replay_states_)[kAttackCountReplayState].temporary,
        *counted);
  } else {
    AddTemporaryVariants(input, session, skills, skill, psd,
                         user_.buffs().temporary_stats(),
                         client_calc_damage_values_.pending_count());
  }
  if (!fresh_mob_statuses().empty()) {
    const size_t count_before = input.variant_count;
    auto variant = game::combat::MakeBaseVariant(
        input, game::combat::ReplayVariantKind::kMobStatusStepBack, 0);
    variant.previous_mob_statuses = true;
    std::ignore = game::combat::AddReplayVariant(input, variant);
    for (size_t index = 0; index < count_before; ++index) {
      variant = input.variants[index];
      variant.previous_mob_statuses = true;
      std::ignore = game::combat::AddReplayVariant(input, variant);
    }
  }
  return input;
}

bool UserCombat::FitsPendingAttackCount(
    const game::combat::AttackRequest& request, const wz::SkillEntry* skill,
    const int32_t skill_level,
    const game::combat::CalcDamageSkillSource& skills,
    const std::chrono::steady_clock::time_point now) const {
  const game::skill::ClientCalcDamageValues& pending =
      client_calc_damage_values_;
  const auto since = now - game::constants::kTemporaryBeforeLifetime;
  size_t reverted = 0;
  for (size_t depth = pending.pending_count(); depth-- > 0;) {
    if (pending.IsBareMarkerAt(depth, since) ||
        reverted == game::constants::kMaxTemporaryReplayVariants) {
      break;
    }
    if (!pending.HoldsBeforeAt(depth, since)) {
      continue;
    }
    if (temporary_replay_states_ == nullptr) {
      temporary_replay_states_ = std::make_unique<TemporaryReplayStates>();
    }
    game::stat::TemporaryStats& earlier =
        (*temporary_replay_states_)[kAttackCountReplayState].temporary;
    if (reverted++ == 0) {
      earlier = user_.buffs().temporary_stats();
    }
    earlier.Revert(pending.BeforeAt(depth));
    const game::combat::AttackCount count =
        GetAttackCount(request, skill, skill_level, skills, earlier);
    if (std::cmp_less_equal(request.target_count,
                            std::max(count.max_targets, 1)) &&
        std::cmp_less_equal(request.hit_count,
                            game::combat::GetMaxSentAttackHits(
                                count, skills, request.type, request.skill_id,
                                user_.character_data().character_stat().job))) {
      return true;
    }
  }
  return false;
}

std::optional<size_t> UserCombat::TakeEarlierAttackCount(
    game::combat::AttackReplayInput& input,
    const game::combat::ReplaySession& session,
    const game::combat::CalcDamageSkillSource& skills,
    const wz::SkillEntry* skill,
    const game::stat::PassiveSkillData& psd) const {
  if (input.support != game::combat::CalcDamageSupport::kLineCount) {
    return std::nullopt;
  }
  const game::skill::ClientCalcDamageValues& pending =
      client_calc_damage_values_;
  const game::combat::AttackRequest& request = *input.request;
  // A count the latest stats give by this rule differs for another reason
  if (std::cmp_equal(request.hit_count,
                     GetAttackCount(request, skill, request.skill_level, skills,
                                    user_.buffs().temporary_stats())
                         .lines)) {
    return std::nullopt;
  }
  const std::chrono::steady_clock::time_point since =
      std::chrono::steady_clock::now() -
      game::constants::kTemporaryBeforeLifetime;
  size_t reverted = 0;
  for (size_t depth = pending.pending_count(); depth-- > 0;) {
    if (pending.IsBareMarkerAt(depth, since) ||
        reverted == game::constants::kMaxTemporaryReplayVariants) {
      break;
    }
    if (!pending.HoldsBeforeAt(depth, since)) {
      continue;
    }
    if (temporary_replay_states_ == nullptr) {
      temporary_replay_states_ = std::make_unique<TemporaryReplayStates>();
    }
    game::stat::TemporaryStats& earlier =
        (*temporary_replay_states_)[kAttackCountReplayState].temporary;
    if (reverted++ == 0) {
      earlier = user_.buffs().temporary_stats();
    }
    earlier.Revert(pending.BeforeAt(depth));
    // The client counted its lines with the level it sent
    const game::combat::AttackCount count =
        GetAttackCount(request, skill, request.skill_level, skills, earlier);
    if (std::cmp_not_equal(request.hit_count, count.lines) ||
        std::cmp_greater(request.target_count,
                         std::max(count.max_targets, 1))) {
      continue;
    }
    game::combat::AttackReplayInput rebuilt =
        game::combat::MakeAttackReplayInput(
            session, user_.character_data(), user_.stat().basic_stat(),
            user_.stat().secondary_stat(), psd, earlier, skills, request, skill,
            count);
    if (rebuilt.support != game::combat::CalcDamageSupport::kExact) {
      continue;
    }
    rebuilt.user.micro_buff_end_times = input.user.micro_buff_end_times;
    util::LogDebug(
        "[Damage] {} skill {} sent {} lines, the count before {} "
        "unacknowledged temporary stat packets",
        user_.character_id(), request.skill_id, request.hit_count,
        pending.pending_count() - depth);
    input = rebuilt;
    return depth;
  }
  return std::nullopt;
}

int32_t UserCombat::GetGuidedBulletBefore() const {
  if (!guided_bullet_step_.moved ||
      std::chrono::steady_clock::now() - guided_bullet_step_.changed_at >
          game::constants::kGuidedBulletStepWindow) {
    return game::combat::kGuidedBulletAsLive;
  }
  return guided_bullet_step_.previous_mob_id;
}

void UserCombat::AddGuidedBulletVariant(
    game::combat::AttackReplayInput& input) const {
  const int32_t before = GetGuidedBulletBefore();
  if (input.support != game::combat::CalcDamageSupport::kExact ||
      before == game::combat::kGuidedBulletAsLive) {
    return;
  }
  game::combat::ReplayVariant variant = game::combat::MakeBaseVariant(
      input, game::combat::ReplayVariantKind::kGuidedBulletBefore, 0);
  variant.guided_bullet_before = before;
  std::ignore = game::combat::AddReplayVariant(input, variant);
}

void UserCombat::AddTemporaryVariants(
    game::combat::AttackReplayInput& input,
    const game::combat::ReplaySession& session,
    const game::combat::CalcDamageSkillSource& skills,
    const wz::SkillEntry* skill, const game::stat::PassiveSkillData& psd,
    const game::stat::TemporaryStats& from, const size_t below) const {
  if (input.support != game::combat::CalcDamageSupport::kExact) {
    return;
  }
  const game::skill::ClientCalcDamageValues& pending =
      client_calc_damage_values_;
  game::skill::SkillValues values;
  size_t built = 0;
  // A client that holds its CP 255 back loses the earlier state after this
  const std::chrono::steady_clock::time_point since =
      std::chrono::steady_clock::now() -
      game::constants::kTemporaryBeforeLifetime;
  for (size_t depth = std::min(below, pending.pending_count()); depth-- > 0;) {
    if (pending.IsBareMarkerAt(depth, since) ||
        built == game::constants::kMaxTemporaryReplayVariants) {
      break;
    }
    if (!pending.HoldsBeforeAt(depth, since)) {
      continue;
    }
    if (temporary_replay_states_ == nullptr) {
      temporary_replay_states_ = std::make_unique<TemporaryReplayStates>();
    }
    game::combat::TemporaryReplayState& state =
        (*temporary_replay_states_)[built];
    state.temporary =
        built == 0 ? from : (*temporary_replay_states_)[built - 1].temporary;
    state.temporary.Revert(pending.BeforeAt(depth));
    ++built;
    const game::combat::AttackReplayInput rebuilt =
        game::combat::MakeAttackReplayInput(
            session, user_.character_data(), user_.stat().basic_stat(),
            user_.stat().secondary_stat(), psd, state.temporary, skills,
            *input.request, skill, input.count);
    if (rebuilt.support != game::combat::CalcDamageSupport::kExact) {
      continue;
    }
    state.user = rebuilt.user;
    state.user.micro_buff_end_times = input.user.micro_buff_end_times;
    pending.AppliedAt(depth, values);
    game::combat::ReplayVariant variant =
        game::combat::MakeCalcDamageValuesVariant(
            rebuilt, user_.character_data(), user_.stat().secondary_stat(),
            state.temporary, values,
            game::combat::ReplayVariantKind::kTemporaryAcknowledged,
            static_cast<int32_t>(depth));
    variant.user = &state.user;
    std::ignore = game::combat::AddReplayVariant(input, variant);
  }
}

void UserCombat::NoteGuidedBulletStep(
    const game::stat::TemporaryStatChanges& changes) {
  using game::stat::CharacterTemporaryStat;
  const game::stat::TemporaryStatBefore* before =
      changes.Find(CharacterTemporaryStat::kGuidedBullet);
  if (before == nullptr) {
    return;
  }
  const int32_t previous =
      before->existed && before->entry.value != 0
          ? before->entry.extra[game::stat::kGuidedBulletMobExtra]
          : 0;
  const int32_t marked = user_.buffs().mutable_temporary_stats().GetValue(
                             CharacterTemporaryStat::kGuidedBullet) != 0
                             ? user_.buffs().mutable_temporary_stats().GetExtra(
                                   CharacterTemporaryStat::kGuidedBullet,
                                   game::stat::kGuidedBulletMobExtra)
                             : 0;
  if (previous == marked) {
    return;
  }
  guided_bullet_step_ = {.previous_mob_id = previous,
                         .changed_at = std::chrono::steady_clock::now(),
                         .moved = true};
}

void UserCombat::AddCalcDamageValuesVariants(
    game::combat::AttackReplayInput& input) const {
  if (input.support != game::combat::CalcDamageSupport::kExact) {
    return;
  }
  game::skill::SkillValues values;
  for (size_t depth = 1; depth <= client_calc_damage_values_.pending_count();
       ++depth) {
    if (!client_calc_damage_values_.HoldsValuesAt(depth - 1)) {
      continue;
    }
    client_calc_damage_values_.AppliedAt(depth, values);
    std::ignore = game::combat::AddReplayVariant(
        input, game::combat::MakeCalcDamageValuesVariant(
                   input, user_.character_data(), user_.stat().secondary_stat(),
                   user_.buffs().temporary_stats(), values,
                   game::combat::ReplayVariantKind::kAppliedValues,
                   static_cast<int32_t>(depth)));
  }
  if (!client_calc_damage_values_.HasUnprovenStep()) {
    return;
  }
  client_calc_damage_values_.BeforeUnprovenSteps(values);
  game::combat::ReplayVariant step_back =
      game::combat::MakeCalcDamageValuesVariant(
          input, user_.character_data(), user_.stat().secondary_stat(),
          user_.buffs().temporary_stats(), values,
          game::combat::ReplayVariantKind::kStepBack, 0);
  step_back.check_on_match = true;
  std::ignore = game::combat::AddReplayVariant(input, step_back);
}

std::optional<game::field::ObjectId> UserCombat::FindCloneSummoned(
    const uint32_t by_summoned_id) const {
  if (by_summoned_id == 0) {
    return game::field::ObjectId{0};
  }
  const auto skill_id = static_cast<int32_t>(by_summoned_id);
  if (user_.field() == nullptr ||
      !game::summoned::IsUserCloneSummonedSkill(skill_id)) {
    return std::nullopt;
  }
  for (const game::summoned::Summoned& listed :
       user_.field()->summoned_pool().summoned()) {
    if (!listed.is_donor_clone() && listed.owner_id() == user_.character_id() &&
        listed.skill_id() == skill_id) {
      return listed.id();
    }
  }
  return std::nullopt;
}

void UserCombat::ApplyCalcDamageValuesOutcome(
    const game::combat::AttackReplayInput& input,
    const game::combat::AttackResult& result) {
  if (!result.replay_matched) {
    return;
  }
  using game::combat::ReplayVariantKind;
  if (result.variant_kind == ReplayVariantKind::kTemporaryAcknowledged ||
      result.variant_kind == ReplayVariantKind::kGuidedBulletBefore) {
    util::LogDebug("[Damage] {} skill {} matched as {} {}",
                   user_.character_id(), input.request->skill_id,
                   game::combat::ReplayVariantKindName(result.variant_kind),
                   result.variant_tag);
  }
  if (result.variant_kind == game::combat::ReplayVariantKind::kAppliedValues) {
    client_calc_damage_values_.Prove(static_cast<size_t>(result.variant_tag));
    return;
  }
  if (result.variant_kind == game::combat::ReplayVariantKind::kStepBack) {
    client_calc_damage_values_.StepBack();
    return;
  }
  if (result.variant != 0) {
    return;
  }
  const std::span<const game::combat::ReplayVariant> variants =
      input.variant_list();
  for (size_t index = 0; index < variants.size(); ++index) {
    if (variants[index].proven_skill_id != 0 &&
        (result.variant_ruled_out >> index & 1U) != 0) {
      user_.skills().ClearSkillValues(variants[index].proven_skill_id);
    }
    if (variants[index].kind == game::combat::ReplayVariantKind::kStepBack &&
        (result.variant_ruled_out >> index & 1U) != 0) {
      client_calc_damage_values_.ProveSteps();
    }
  }
}

void UserCombat::FinishCloneAttack(const game::combat::AttackRequest& request,
                                   const game::field::ObjectId clone_id) {
  if (user_.field() == nullptr) {
    return;
  }
  const bool record =
      clone_id == 0 && game::combat::IsUserCloneSkill(request.skill_id);
  const game::summoned::CloneSkillRecord recorded{
      .skill_id = request.skill_id,
      .update_time = request.update_time,
      .x = request.has_user_position ? request.user_x : user_.position().x,
      .y = request.has_user_position ? request.user_y : user_.position().y};
  for (const game::summoned::Summoned& listed :
       user_.field()->summoned_pool().summoned()) {
    if (listed.is_donor_clone() || listed.owner_id() != user_.character_id() ||
        !game::summoned::IsUserCloneSummonedSkill(listed.skill_id())) {
      continue;
    }
    game::summoned::Summoned* clone =
        user_.field()->summoned_pool().Find(listed.id());
    if (clone == nullptr) {
      continue;
    }
    clone->PopCloneSkills(request.update_time, clone->id() == clone_id);
    if (record) {
      clone->RecordCloneSkill(recorded);
    }
  }
}

game::combat::SummonedReplayInput UserCombat::MakeSummonedReplayInput(
    const game::summoned::Summoned& summoned,
    const game::summoned::SummonedAttackRequest& request,
    const game::combat::CalcDamageSkillSource& skills) const {
  const game::combat::ReplaySession session{
      .character_id = user_.character_id(),
      .party_id = static_cast<int32_t>(user_.party().party_members().party_id),
      .skill_values = &client_calc_damage_values_.applied(),
      .field_type = user_.field() == nullptr
                        ? 0
                        : user_.field()->field_template().field_type(),
      .star_force_class = GetStarForceClass(),
      .additional = &user_.stat().additional_item_effect()};
  game::combat::SummonedReplayInput input =
      game::combat::MakeSummonedReplayInput(
          session, user_.character_data(), user_.stat().basic_stat(),
          user_.stat().secondary_stat(), user_.stat().passive_skill_data(),
          user_.buffs().temporary_stats(), skills, summoned, request);
  input.guided_bullet_before = GetGuidedBulletBefore();
  return input;
}

int32_t UserCombat::GetTotalChuc() const { return user_.stat().total_chuc(); }

int32_t UserCombat::GetStarForceClass() const {
  if (user_.field() == nullptr) {
    return game::combat::CalcDamageAttack::kMaxStarForceClass;
  }
  return game::combat::GetStarForceClassByParam(
      GetTotalChuc(), user_.field()->field_template().barrier());
}

void UserCombat::NotifyDamageMismatch(
    const std::string_view what, const int32_t client, const int32_t server,
    const uint32_t more, const std::chrono::steady_clock::time_point now) {
  if (!server::kNotifyDamageMismatch) {
    return;
  }
  if (damage_notice_.last.time_since_epoch().count() != 0 &&
      now - damage_notice_.last <
          game::constants::kDamageMismatchNoticeInterval) {
    damage_notice_.suppressed += 1 + more;
    return;
  }
  std::string text =
      std::format("[Damage] {}: client {}, server {}", what, client, server);
  if (damage_notice_.suppressed > 0) {
    text += std::format(" (+{} more)", damage_notice_.suppressed);
  }
  damage_notice_.last = now;
  damage_notice_.suppressed = more;
  user_.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

void UserCombat::NotifyCombatNotice(
    const game::combat::CombatNotice kind, const std::string_view what,
    const std::chrono::steady_clock::time_point now) {
  if (!server::kNotifyCombatNotices) {
    return;
  }
  game::combat::ReplayLogLimit& limit =
      combat_notices_[static_cast<size_t>(std::to_underlying(kind))];
  if (limit.last.time_since_epoch().count() != 0 &&
      now - limit.last < game::constants::kCombatNoticeInterval) {
    ++limit.suppressed;
    return;
  }
  std::string text = std::format("[Combat] {}", what);
  if (limit.suppressed > 0) {
    text += std::format(" (+{} more)", limit.suppressed);
  }
  limit.last = now;
  limit.suppressed = 0;
  user_.socket().SendPacket(net::packets::user::UserChatMsg(
      net::packets::user::ChatLogType::kSystem, text));
}

namespace {

net::opcode::Client AttackRequestOpcode(
    const game::combat::AttackRequest& request) {
  if (request.area_dot) {
    return net::opcode::Client::kUserAreaDotAttack;
  }
  switch (request.type) {
    case game::combat::AttackType::kShoot:
      return net::opcode::Client::kUserShootAttack;
    case game::combat::AttackType::kMagic:
      return net::opcode::Client::kUserMagicAttack;
    case game::combat::AttackType::kBody:
      return net::opcode::Client::kUserBodyAttack;
    case game::combat::AttackType::kMelee:
      break;
  }
  return net::opcode::Client::kUserMeleeAttack;
}

}  // namespace

// A teleport or rush attack sends where it ends before the move packet does
void UserCombat::TakeAttackPosition(const int16_t x, const int16_t y) {
  if (user_.field() == nullptr ||
      (x == user_.position().x && y == user_.position().y)) {
    return;
  }
  // A point read off a sloped foothold can sit 1 off its integer line
  constexpr int32_t kOnFootholdSlack = 1;
  const wz::StaticFoothold* standing =
      user_.field()->field_template().GetFoothold(
          user_.mutable_position().foothold);
  bool on_standing = standing != nullptr && standing->x1 != standing->x2 &&
                     x >= std::min(standing->x1, standing->x2) &&
                     x <= std::max(standing->x1, standing->x2);
  if (on_standing) {
    const int64_t ground =
        standing->y1 + ((int64_t{standing->y2} - standing->y1) *
                        (x - standing->x1) / (standing->x2 - standing->x1));
    on_standing = std::abs(ground - y) <= kOnFootholdSlack;
  }
  if (!on_standing) {
    user_.mutable_position().foothold = 0;
  }
  user_.mutable_position().x = x;
  user_.mutable_position().y = y;
}

void UserCombat::OnAttack(const game::combat::AttackRequest& request,
                          const game::combat::AttackDraws& draws,
                          const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || request.field_key != user_.field_key()) {
    return;
  }
  const bool spark =
      request.skill_id ==
          game::skill::SkillIdValue(
              game::skill::SkillId::kNightWalker3ShadowSpark1022) ||
      request.skill_id ==
          game::skill::SkillIdValue(
              game::skill::SkillId::kNightWalker3ShadowSpark1023);
  const auto* grenade = spark ? grenades_.Find(request.grenade) : nullptr;
  auto* soda = DonorSkillClone(user_, request.skill_id);
  const auto soda_id = soda != nullptr ? soda->id() : 0;
  const bool soda_repeat =
      soda != nullptr &&
      std::cmp_equal(soda->skill_id(), request.by_summoned_id);
  const auto tick = static_cast<uint32_t>(util::SteadyMillis(now));
  if (spark && (grenade == nullptr ||
                grenade->donor_clone_id != (soda_repeat ? soda_id : 0))) {
    return;
  }
  if (soda_repeat && !spark &&
      !TakeDonorCloneParent(*soda, request.skill_id, tick)) {
    return;
  }
  bool field_took = false;
  const auto mob_status_capture = user_.field()->CaptureMobStatuses(user_);
  const util::ScopeExit notice_refusal([this, &request, &field_took, now] {
    if (!field_took) {
      NotifyCombatNotice(
          game::combat::CombatNotice::kRefused,
          std::format("skill {} refused ({} targets x {} lines), see the log",
                      request.skill_id, request.target_count,
                      request.hit_count),
          now);
    }
  });
  last_skill_attack_.reset();
  attack_origin_.reset();
  if (moving_shoot_prepare_skill_) {
    util::LogDebug(
        "[User] {} first attack after CP 110 skill {}: CP {} skill {} option "
        "{:#x} option2 {:#x}",
        user_.character_id(), *moving_shoot_prepare_skill_,
        std::to_underlying(AttackRequestOpcode(request)), request.skill_id,
        request.option, request.option2);
    moving_shoot_prepare_skill_.reset();
  }
  // TryDoingShootAttack 0x14FAB6E clears +0xD40C after any jablin shot
  bool ex_jablin = false;
  if (request.jablin != 0) {
    ex_jablin =
        ex_jablin_granted_ && game::combat::CheckApplyExJablin(
                                  user_.character_data(), request.skill_id);
    ex_jablin_granted_ = false;
    if (!ex_jablin) {
      util::LogWarn(
          "[User] {} shoot with skill {} sent jablin without a grant, taken "
          "as 0",
          user_.character_id(), request.skill_id);
    }
  }
  // 0x14FAAF6 arms the next critical even when the server refuses the shot
  const util::ScopeExit arm_next_critical([this, ex_jablin] {
    if (ex_jablin) {
      replay_state_->damage_replay.set_next_attack_critical(true);
    }
  });
  if (user_.dead()) {
    util::LogWarn("[User] {} attack refused: the character is dead",
                  user_.character_id());
    return;
  }
  if (game::mob::IsMobDiseaseActive(user_.buffs().mutable_temporary_stats(),
                                    game::stat::CharacterTemporaryStat::kFrozen,
                                    now)) {
    util::LogDebug("[User] {} attack refused: frozen by a mob skill",
                   user_.character_id());
    return;
  }
  if (user_.stat().IsVampDeath(now)) {
    util::LogDebug("[User] {} attack refused: trapped by VampDeath",
                   user_.character_id());
    return;
  }
  if (IsMobSkillMorphed(user_.buffs().mutable_temporary_stats(), now)) {
    util::LogDebug("[User] {} attack refused: morphed by a mob skill",
                   user_.character_id());
    return;
  }
  const std::optional<game::field::ObjectId> clone =
      soda_repeat ? std::optional(soda_id)
                  : FindCloneSummoned(request.by_summoned_id);
  if (!clone) {
    util::LogWarn(
        "[User] {} attack with skill {} refused: no clone summon of skill {}",
        user_.character_id(), request.skill_id, request.by_summoned_id);
    return;
  }
  const game::field::ObjectId clone_id = *clone;
  // A clone repeat's trailing x / y is the clone's spot, not the user's
  if (request.has_user_position && !request.area_dot && clone_id == 0 &&
      !game::combat::IsRemoteAttackPointSkill(request.skill_id)) {
    TakeAttackPosition(request.user_x, request.user_y);
  }
  std::optional<game::combat::BonusAttackTicket> bonus;
  if (game::combat::IsBonusAttackSkill(request.skill_id)) {
    const std::expected<game::combat::BonusAttackTicket, std::string_view>
        taken = TakeBonusAttack(request, now);
    if (!taken) {
      util::LogWarn("[User] {} bonus attack {} refused: {}",
                    user_.character_id(), request.skill_id, taken.error());
      return;
    }
    bonus = *taken;
  }
  wz::SkillLevelData skill;
  const wz::SkillEntry* entry = nullptr;
  int32_t skill_level = 0;
  // A final attack or a server force atom follows a cast that paid already
  bool triggered = false;
  bool final_attack = false;
  const game::combat::CharacterDataSkillSource skills(user_.character_data());
  if (request.skill_id != 0) {
    game::skill::RequestSkillLevel resolved =
        user_.skills().ResolveRequestSkillLevel(request.skill_id,
                                                request.skill_level, now);
    if (bonus) {
      resolved.level = game::combat::GetBonusAttackSkillLevel(
          user_.character_data(), request.skill_id);
    }
    entry = resolved.server.entry != nullptr
                ? resolved.server.entry
                : wz::SkillInfo::Get().GetSkill(request.skill_id);
    if (resolved.refused() || entry == nullptr) {
      util::LogWarn(
          "[User] {} attack with skill {} level {} refused: not "
          "learned (level {}, {})",
          user_.character_id(), request.skill_id, request.skill_level,
          resolved.server.level,
          game::skill::SkillLevelSourceName(resolved.server.source));
      return;
    }
    skill_level = resolved.level;
    final_attack =
        wz::SkillInfo::Get().IsFinalAttackSkill(request.skill_id) ||
        game::skill::IsFinalAttackUpgrade(request.skill_id) ||
        game::skill::IsFinalAttackDuringCooltimeSkill(request.skill_id);
    if (final_attack) {
      const bool permitted =
          final_attack_permit_ &&
          final_attack_permit_->skill_id == request.skill_id &&
          now <= final_attack_permit_->expire;
      final_attack_permit_.reset();
      if (!permitted) {
        util::LogWarn("[User] {} final attack {} refused: no LP 672 granted it",
                      user_.character_id(), request.skill_id);
        return;
      }
    }
    if (game::combat::IsServerForceAtomSkill(request.skill_id)) {
      const int32_t atoms = game::combat::GetForceAtomBatchAtoms(
          GetAttackCount(request, entry, skill_level, skills),
          request.hit_count);
      bool taken = atoms > 0;
      for (int32_t atom = 0; taken && atom < atoms; ++atom) {
        taken = user_.force_atom().mutable_force_atom_permits().Take(
            request.skill_id, request.target_list(), now);
      }
      if (!taken) {
        util::LogWarn(
            "[User] {} force atom attack {} refused: {} lines, no LP 411 "
            "issued that many atoms",
            user_.character_id(), request.skill_id, request.hit_count);
        return;
      }
    }
    if (request.non_target_force_atom &&
        !user_.force_atom().TakeNonTargetForceAtomHit(request, now)) {
      return;
    }
    // A final attack has its own weapon list, a force atom fires on its own
    if (!final_attack && request.type != game::combat::AttackType::kBody &&
        !game::combat::IsForceAtomAttackSkill(request.skill_id) &&
        !game::skill::IsEquippedCorrectWeaponForSkill(user_.character_data(),
                                                      *entry)) {
      util::LogWarn(
          "[User] {} attack with skill {} refused: the worn weapon does not "
          "fit the skill",
          user_.character_id(), request.skill_id);
      return;
    }
    skill = entry->GetLevelData(skill_level);
    triggered = final_attack || bonus || request.non_target_force_atom ||
                game::combat::IsServerForceAtomSkill(request.skill_id);
  }
  // TryDoingMeleeAttack 0x14DED69 and TryDoingShootAttack 0x14F1F70 refuse
  if ((request.type == game::combat::AttackType::kMelee ||
       request.type == game::combat::AttackType::kShoot) &&
      !request.box_attack && !triggered &&
      !game::combat::IsForceAtomAttackSkill(request.skill_id) &&
      user_.buffs().mutable_temporary_stats().GetValue(
          game::stat::CharacterTemporaryStat::kNewFlying) != 0 &&
      !game::combat::IsNewFlyingAttackSkill(request.skill_id, request.type)) {
    util::LogWarn("[User] {} attack with skill {} refused: flying (NewFlying)",
                  user_.character_id(), request.skill_id);
    return;
  }
  if (game::field::IsSsfShootingSkill(request.skill_id) &&
      !game::field::IsLiveShooter(user_)) {
    util::LogWarn(
        "[User] {} attack with skill {} refused: not a live shooter on the "
        "airship",
        user_.character_id(), request.skill_id);
    return;
  }
  if (request.skill_id == game::field::kSsfShieldAttackSkill &&
      !game::field::HasShooterShieldAttack(user_)) {
    util::LogWarn(
        "[User] {} attack with skill {} refused: no Shield Attack battery",
        user_.character_id(), request.skill_id);
    return;
  }
  if (const int32_t vehicle =
          game::skill::RequiredVehicleOf(request.skill_id);
      vehicle != game::skill::kNoRequiredVehicle &&
      user_.buffs().temporary_stats().GetValue(
          game::stat::CharacterTemporaryStat::kRideVehicle) != vehicle) {
    util::LogWarn(
        "[User] {} attack with skill {} refused: not riding vehicle {}",
        user_.character_id(), request.skill_id, vehicle);
    return;
  }
  const bool field_attack_obj =
      game::field::IsPlacedFieldAttackObjSkill(request.skill_id);
  if (field_attack_obj &&
      user_.field()->field_attack_obj_pool().FindOwned(
          user_.character_id(), request.skill_id) == nullptr) {
    util::LogWarn(
        "[User] {} attack with skill {} refused: no field attack object of "
        "its own casts it",
        user_.character_id(), request.skill_id);
    return;
  }
  // A body's attack is checked against the body, not the keydown that fired it
  const bool box = request.box_attack;
  if (!box && game::field::IsShotBodyEndSkill(request.skill_id)) {
    util::LogWarn("[User] {} attack {} refused: not a body's box attack",
                  user_.character_id(), request.skill_id);
    return;
  }
  if (box && game::field::IsTrackedB2BodySkill(request.skill_id) &&
      !user_.field()->field_attack_obj_pool().TakeB2BodyAttack(
          user_.character_id(), request.box_body_id, request.skill_id,
          request.box_x, request.box_y, now)) {
    util::LogWarn(
        "[User] {} box attack {} refused: body {} at ({}, {}) is not a live "
        "body of its own in reach",
        user_.character_id(), request.skill_id, request.box_body_id,
        request.box_x, request.box_y);
    return;
  }
  game::combat::AttackCount count =
      GetAttackCount(request, entry, skill_level, skills);
  // TryDoingBonusAttack 0x1513D20 takes LP 723's count, min 15, and its mobs
  if (bonus) {
    count = game::combat::AttackCount{
        .attack_count = bonus->attack_count,
        .copies = 1,
        .inc_attack_count = 0,
        .shadow_partner = false,
        .lines = std::clamp(bonus->attack_count, 1,
                            static_cast<int32_t>(game::combat::kMaxAttackHits)),
        .max_targets = static_cast<int32_t>(bonus->mob_count)};
  }
  const int32_t job = user_.character_data().character_stat().job;
  // A server force atom's batch lines were paid for with one permit per atom
  const bool atom_batch =
      game::combat::IsServerForceAtomSkill(request.skill_id);
  const auto fits = [&](const game::combat::AttackCount& allowed) {
    return std::cmp_less_equal(request.target_count,
                               std::max(allowed.max_targets, 1)) &&
           (atom_batch ||
            std::cmp_less_equal(
                request.hit_count,
                game::combat::GetMaxSentAttackHits(
                    allowed, skills, request.type, request.skill_id, job)));
  };
  if (!fits(count)) {
    // The client sent it before the LP 46 that ended a line raising stat
    const auto since = now - game::constants::kAttackCountGrace;
    std::optional<game::combat::AttackCount> grace;
    if (user_.buffs().mutable_temporary_stats().HasEndedSince(since)) {
      if (temporary_replay_states_ == nullptr) {
        temporary_replay_states_ = std::make_unique<TemporaryReplayStates>();
      }
      game::stat::TemporaryStats& grace_stats =
          (*temporary_replay_states_)[kAttackCountReplayState].temporary;
      user_.buffs().temporary_stats().CopyWithEndedSince(grace_stats, since);
      grace = GetAttackCount(request, entry, skill_level, skills, grace_stats);
    }
    if ((!grace || !fits(*grace)) &&
        !FitsPendingAttackCount(request, entry, skill_level, skills, now)) {
      util::LogWarn(
          "[User] {} attack with skill {} refused: {} targets x {} "
          "lines, at most {} x {}",
          user_.character_id(), request.skill_id, request.target_count,
          request.hit_count, std::max(count.max_targets, 1),
          game::combat::GetMaxSentAttackHits(count, skills, request.type,
                                             request.skill_id, job));
      return;
    }
    if (grace && fits(*grace)) {
      util::LogDebug(
          "[User] {} attack with skill {} counted with a stat that just ended: "
          "{} targets x {} lines",
          user_.character_id(), request.skill_id, request.target_count,
          request.hit_count);
      count = *grace;
    }
  }
  // KMST TryDoingBodyAttack 0x19371D0 takes no MP and starts no cooltime
  const bool body = request.type == game::combat::AttackType::kBody;
  // TryDoingRepeatSkill 0x15565A0 repeats a skill its cast already paid
  std::optional<game::combat::RepeatSkill> repeat =
      request.skill_id == 0 ? std::nullopt
                            : FindRepeatAttack(request.skill_id, skill, now);
  if (repeat &&
      repeat->attacks >= game::combat::MaxRepeatAttacks(*repeat, now)) {
    util::LogWarn(
        "[User] {} repeat attack {} refused: {} attacks in a repeat that "
        "allows {}",
        user_.character_id(), request.skill_id, repeat->attacks,
        game::combat::MaxRepeatAttacks(*repeat, now));
    return;
  }
  if (entry != nullptr && !triggered && !request.area_dot) {
    if (const std::optional<std::string_view> refused =
            game::job::CheckJobSkillGates(user_, request.skill_id)) {
      util::LogWarn("[User] {} attack with skill {} refused: {}",
                    user_.character_id(), request.skill_id, *refused);
      return;
    }
    if (const std::optional<std::string_view> refused =
            user_.skills().CheckHeldSkillUseGates(
                *entry, skill_level,
                game::skill::SkillUseRequest{
                    .skill_id = request.skill_id,
                    .level = skill_level,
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
      util::LogWarn("[User] {} attack with skill {} refused: {}",
                    user_.character_id(), request.skill_id, *refused);
      return;
    }
  }
  bool gated_free = false;
  if (const game::combat::AttackGateFunction gate =
          game::combat::FindAttackGate(request.skill_id)) {
    const game::combat::AttackGate verdict = gate(user_, request, skill, now);
    if (verdict.result == game::combat::AttackGateResult::kRefuse) {
      util::LogWarn("[User] {} attack with skill {} refused: {}",
                    user_.character_id(), request.skill_id, verdict.reason);
      return;
    }
    gated_free = verdict.result == game::combat::AttackGateResult::kAllowFree;
  }
  if (request.area_dot) {
    if (const std::optional<std::string_view> refused =
            CheckAreaDotAttack(request, skill, now)) {
      util::LogWarn("[User] {} area attack with skill {} refused: {}",
                    user_.character_id(), request.skill_id, *refused);
      return;
    }
  }
  // A grenade's Bomb attack comes once per grenade, the throw paid already
  const bool explosion =
      game::combat::IsGrenadeExplosionSkill(request.skill_id);
  if (explosion) {
    const std::optional<game::combat::Grenade> exploded =
        grenades_.TakeExplosion(request.skill_id, request.grenade, now);
    if (!exploded) {
      util::LogWarn(
          "[User] {} grenade explosion {} refused: no live grenade at its time",
          user_.character_id(), request.skill_id);
      return;
    }
    // CGrenade::Bomb hits around the grenade, the way its passes do
    SetAttackOrigin(request.skill_id,
                    {.x = static_cast<int16_t>(exploded->x),
                     .y = static_cast<int16_t>(exploded->y)},
                    game::combat::GetGrenadeReachX(*exploded, now));
    user_.field()->user_pool().Broadcast(
        net::packets::user_remote::UserDestroyGrenade(user_.character_id(),
                                                      exploded->key),
        &user_);
  }
  if (!request.area_dot && game::combat::IsRushBombSkill(request.skill_id) &&
      grenades_.IsSpent(request.grenade)) {
    util::LogWarn("[User] {} grenade pass {} refused: its mob hits are spent",
                  user_.character_id(), request.skill_id);
    return;
  }
  // Every hit of a thrown grenade carries its key, the throw paid already
  const bool grenade_pass =
      explosion || (!request.area_dot && TakeGrenadePass(request, skill, now));
  if (!request.area_dot && game::combat::IsRushBombSkill(request.skill_id) &&
      !grenade_pass) {
    util::LogWarn(
        "[User] {} grenade pass {} refused: no live key at its pass interval",
        user_.character_id(), request.skill_id);
    return;
  }
  const bool free_pass = gated_free || request.area_dot || grenade_pass;
  // DoActiveSkill 0x1554040 gives back an exceed skill's cost when it hit none
  const bool exceed_miss = request.target_count == 0 &&
                           wz::SkillInfo::Get().IsExceedSkill(request.skill_id);
  // TryDoingBox2DAttack 0x1549670 sends a body's attack with no MP check
  const bool costless = request.skill_id == 0 || triggered || body || repeat ||
                        field_attack_obj || box || free_pass || ex_jablin ||
                        exceed_miss;
  const bool keydown = game::skill::IsKeydownSkill(request.skill_id) && !box;
  if (keydown) {
    const bool expired =
        user_.skills().mutable_keydown_hold() &&
        (user_.skills().mutable_keydown_hold()->released
             ? now - *user_.skills().mutable_keydown_hold()->released >
                   game::constants::kKeydownEndAttackWindow
             : now - user_.skills().mutable_keydown_hold()->last_request >
                   game::constants::kKeydownHoldTimeout);
    if (!user_.skills().keydown_hold() ||
        (user_.skills().mutable_keydown_hold()->skill_id != request.skill_id &&
         !game::combat::IsFullGaugeRelease(*user_.skills().keydown_hold(),
                                           request, now)) ||
        expired) {
      util::LogWarn("[User] {} keydown attack {} refused: no active hold",
                    user_.character_id(), request.skill_id);
      return;
    }
    if (!user_.skills().mutable_keydown_hold()->released &&
        user_.skills().mutable_keydown_hold()->attacks >=
            game::combat::MaxKeydownAttacks(*user_.skills().keydown_hold(),
                                            now)) {
      util::LogWarn(
          "[User] {} keydown attack {} refused: {} attacks in a "
          "hold that allows {}",
          user_.character_id(), request.skill_id,
          user_.skills().mutable_keydown_hold()->attacks,
          game::combat::MaxKeydownAttacks(*user_.skills().keydown_hold(), now));
      return;
    }
  }
  // The client computed its lines before the attack's MP was taken
  const game::combat::AttackReplayInput input =
      MakeAttackReplayInput(request, entry, skills, count);
  // CheckConsumeForActiveSkill 0x14C1210 costs a clone's repeat no MP
  const bool clone_repeat = clone_id != 0;
  int32_t mp_cost = 0;
  int32_t hp_cost = 0;
  int32_t force_cost = 0;
  int32_t combo_cost = 0;
  int32_t soul_cost = 0;
  int32_t power_cost = 0;
  if (!costless) {
    // A keydown attack pays its MP on every packet, its powerCon at CP 231
    const game::combat::ActiveSkillConsume consume =
        user_.skills().CheckActiveSkillConsume(request.skill_id, skill_level,
                                               now, false, keydown);
    if (!consume.ok() && !clone_repeat) {
      util::LogWarn(
          "[User] {} attack with skill {} refused: cost check code {}: {} "
          "({} HP, {} MP)",
          user_.character_id(), request.skill_id,
          static_cast<int32_t>(std::to_underlying(consume.result)),
          game::combat::ConsumeResultName(consume.result),
          user_.character_data().character_stat().hp,
          user_.character_data().character_stat().mp);
      return;
    }
    mp_cost = consume.mp;
    hp_cost = consume.hp;
    force_cost = consume.force;
    combo_cost = consume.combo;
    soul_cost = consume.soul_mp;
    power_cost = consume.power;
  }
  // The client never lowers its bullet stack, the server spends it (LP 42)
  std::optional<game::inventory::InventoryChange> bullet_change;
  const std::expected<std::optional<game::combat::BulletConsume>,
                      game::combat::BulletError>
      bullets = ex_jablin ? std::nullopt
                          : game::combat::PlanBulletConsume(
                                user_.character_data(),
                                user_.buffs().mutable_temporary_stats(),
                                request, skill);
  if (!bullets) {
    util::LogWarn("[User] {} bullet attack with skill {} refused: {} (slot {})",
                  user_.character_id(), request.skill_id,
                  game::combat::BulletErrorName(bullets.error()),
                  request.bullet_position);
    return;
  }
  if (bullets->has_value()) {
    const game::combat::BulletConsume& consume = bullets->value();
    const std::expected<game::inventory::InventoryChange,
                        game::inventory::InventoryError>
        change = game::inventory::PlanUse(
            user_.character_data(), game::inventory::InventoryType::kConsume,
            consume.position, consume.item_id, consume.count,
            util::NowUnixMillis());
    if (!change) {
      util::LogWarn(
          "[User] {} bullet attack with skill {} refused: {} bullets in "
          "slot {} cannot be used",
          user_.character_id(), request.skill_id, consume.count,
          request.bullet_position);
      return;
    }
    bullet_change = *change;
  }
  // TryDoingForceAtomAttack 0x1516350 never reads the atom skill's cooltime
  if (entry != nullptr && !keydown && !body && !repeat && !box && !free_pass &&
      !final_attack &&
      !game::combat::IsForceAtomAttackSkill(request.skill_id) &&
      !user_.skills().TakeSkillCooltime(*entry, skill_level, now)) {
    util::LogWarn("[User] {} attack with skill {} refused: cooltime",
                  user_.character_id(), request.skill_id);
    return;
  }
  if (keydown && user_.skills().mutable_keydown_hold()->released) {
    user_.skills().mutable_keydown_hold().reset();
  } else if (keydown) {
    ++user_.skills().mutable_keydown_hold()->attacks;
    user_.skills().mutable_keydown_hold()->last_request = now;
  }
  if (repeat) {
    ++repeat->attacks;
    repeat_skill_ = repeat;
  } else if (game::combat::IsSuperNovaSkill(request.skill_id)) {
    repeat_skill_ =
        game::combat::MakeRepeatSkill(request.skill_id, skill, now, false);
  }
  // TryDoingRepeatSkill hits around a point fixed at the cast (+48172)
  if (repeat_skill_ && repeat_skill_->skill_id == request.skill_id &&
      game::combat::IsSuperNovaSkill(request.skill_id) &&
      !repeat_skill_->has_point && request.has_attack_point) {
    const game::combat::AttackReach reach = game::combat::GetAttackReach(skill);
    if (std::abs(request.point_x - user_.position().x) <= reach.x &&
        std::abs(request.point_y - user_.position().y) <= reach.y) {
      repeat_skill_->has_point = true;
      repeat_skill_->point_x = request.point_x;
      repeat_skill_->point_y = request.point_y;
    }
  }
  if (!clone_repeat && mp_cost > 0) {
    user_.stat().IncMp(-mp_cost);
  }
  if (!clone_repeat && hp_cost > 0) {
    user_.stat().IncHp(-hp_cost);
  }
  if (!clone_repeat) {
    user_.item_upgrade().SpendSoulMp(soul_cost);
    user_.skills().PaySurplusSupply(power_cost);
  }
  if (!box && game::field::IsShotBodySkill(request.skill_id)) {
    shot_body_permit_ = ShotBodyPermit{
        .skill_id = request.skill_id,
        .expire = now + game::constants::kShotBodyAfterShotWindow};
  }
  const game::field::Field* const attack_field = user_.field();
  const std::optional<game::combat::AttackResult> result =
      user_.field()->OnUserAttack(
          user_, request, skill, draws, input, now,
          soda_id == 0 && !triggered && !body && !box && !request.area_dot &&
              !repeat && !field_attack_obj && !grenade_pass && !clone_repeat &&
              !game::combat::IsForceAtomAttackSkill(request.skill_id));
  if (!result) {
    FinishCloneAttack(request, clone_id);
    return;
  }
  field_took = true;
  if (soda_id != 0 && !spark && !clone_repeat &&
      user_.field() == attack_field) {
    RecordDonorCloneParent(user_, soda_id, request.skill_id, tick);
  }
  if (bullet_change) {
    user_.inventory().ApplyInventoryChange(*bullet_change, false);
  }
  ApplyCalcDamageValuesOutcome(input, *result);
  FinishCloneAttack(request, clone_id);
  // The replay ran on the gauge the client attacked with, so it drains after
  user_.skills().RunSkillCostPaid(request.skill_id, force_cost, combo_cost,
                                  true);
  const auto moved = [&] {
    if (user_.field() == attack_field) {
      return false;
    }
    util::LogDebug(
        "[User] {} attack with skill {} moved the user, its hooks skipped",
        user_.character_id(), request.skill_id);
    return true;
  };
  if (moved()) {
    return;
  }
  game::skill::SkillEventData resolved;
  resolved.attack_resolved = {.result = &*result,
                              .skill_id = request.skill_id,
                              .request = &request,
                              .ex_jablin = ex_jablin};
  game::skill::RunSkillEvents(user_, game::skill::SkillEvent::kAttackResolved,
                              resolved);
  if (moved()) {
    return;
  }
  game::skill::OnAffectedAreaAttack(*user_.field(), user_,
                                    result->target_list(), now);
  if (moved()) {
    return;
  }
  if (request.skill_id == 0) {
    return;
  }
  last_skill_attack_ = AcceptedAttack{.skill_id = request.skill_id,
                                      .hit = !result->target_list().empty(),
                                      .at = now};
  if (const game::combat::AttackHandlerFunction handler =
          game::combat::FindAttackHandler(request.skill_id)) {
    handler(user_, request, skill, *result);
  }
}

// CUser::SendFinalAttackRequestPacket 0x141A7F0 sends it right after the attack
void UserCombat::OnFinalAttackRequest(
    const game::skill::FinalAttackRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead()) {
    return;
  }
  const std::optional<AcceptedAttack> source = last_skill_attack_;
  last_skill_attack_.reset();
  if (!source || source->skill_id != request.skill_id ||
      now - source->at > game::constants::kFinalAttackRequestWindow) {
    util::LogWarn(
        "[User] {} final attack request for skill {} refused: it follows no "
        "accepted attack with that skill",
        user_.character_id(), request.skill_id);
    return;
  }
  util::Rng* rng = user_.field()->rng();
  if (rng == nullptr) {
    return;
  }
  const bool cooltime_form = request.cooltime_skill_id != 0;
  if (cooltime_form &&
      !user_.skills().IsSkillCoolingDown(request.cooltime_skill_id, now)) {
    util::LogWarn(
        "[User] {} final attack request for skill {} refused: {} is not "
        "cooling down",
        user_.character_id(), request.skill_id, request.cooltime_skill_id);
    return;
  }
  const std::expected<game::skill::FinalAttackGrant,
                      game::skill::FinalAttackError>
      grant = cooltime_form
                  ? game::skill::PlanCooltimeFinalAttack(
                        user_.character_data(), request, source->hit, *rng)
                  : game::skill::PlanFinalAttack(
                        user_.character_data(),
                        user_.buffs().mutable_temporary_stats(), request,
                        source->hit, util::NowUnixMillis(), *rng);
  if (!grant) {
    const game::skill::FinalAttackError error = grant.error();
    if (error == game::skill::FinalAttackError::kNoProc ||
        error == game::skill::FinalAttackError::kWrongWeapon ||
        error == game::skill::FinalAttackError::kSourceMissed ||
        error == game::skill::FinalAttackError::kAutoAddAttack) {
      util::LogDebug("[User] {} final attack after skill {}: {}",
                     user_.character_id(), request.skill_id,
                     game::skill::FinalAttackErrorName(error));
    } else {
      util::LogWarn("[User] {} final attack request for skill {} refused: {}",
                    user_.character_id(), request.skill_id,
                    game::skill::FinalAttackErrorName(error));
    }
    return;
  }
  const wz::SkillEntry* final_entry =
      wz::SkillInfo::Get().GetSkill(grant->skill_id);
  if (const int32_t period =
          final_entry != nullptr ? final_entry->periodic_attack_count() : 0;
      period > 0) {
    // The final attack's SkillValues slot counting grants toward its period
    constexpr size_t kPeriodicFinalAttackValue = 0;
    const int64_t counted = (user_.skills().mutable_skill_values().Get(
                                 grant->skill_id, kPeriodicFinalAttackValue) +
                             1) %
                            period;
    if (user_.skills().SetSkillValue(grant->skill_id, kPeriodicFinalAttackValue,
                                     counted) &&
        counted != 0) {
      util::LogDebug("[User] {} final attack {} after skill {}: grant {} of {}",
                     user_.character_id(), grant->skill_id, request.skill_id,
                     counted, period);
      return;
    }
  }
  final_attack_permit_ = FinalAttackPermit{
      .skill_id = grant->skill_id,
      .expire = now + std::chrono::milliseconds(grant->delay) +
                game::constants::kFinalAttackGrantSlack};
  // TryRegisterFinalAttackBySvrRequest 0x1493990 keeps it at +0xBC38
  final_attack_source_skill_ = grant->source_skill_id;
  user_.socket().SendPacket(net::packets::user::UserFinalAttackRequest(*grant));
}

void UserCombat::SetAttackOrigin(const int32_t skill_id,
                                 const game::combat::AttackPoint point,
                                 const int32_t extra_reach_x) {
  attack_origin_ = AttackOrigin{
      .skill_id = skill_id, .point = point, .extra_reach_x = extra_reach_x};
}

std::optional<game::combat::Grenade> UserCombat::TakeGrenadeChain(
    const int32_t chain_skill_id, const std::optional<int32_t> near_x,
    const std::chrono::steady_clock::time_point now) {
  return grenades_.TakeChain(chain_skill_id, near_x, now);
}

void UserCombat::SetFlashfireTrail(const int32_t level, const int16_t x,
                                   const int16_t y) {
  user_.mutable_remote_state().flashfire = Flashfire{
      .position = FlashfirePosition{
          .skill_level = level, .unknown_ignored = 0, .x = x, .y = y}};
  if (user_.field() != nullptr) {
    user_.field()->user_pool().Broadcast(
        net::packets::user_remote::FlameWizardFlareBlink(
            user_.character_id(),
            net::packets::user_remote::FlareBlinkChange::kSet, level, x, y),
        &user_);
  }
}

void UserCombat::ClearFlashfireTrail(const bool teleported) {
  const std::optional<Flashfire> trail =
      std::exchange(user_.mutable_remote_state().flashfire, std::nullopt);
  if (!trail || !trail->position || user_.field() == nullptr) {
    return;
  }
  const FlashfirePosition& position = *trail->position;
  user_.field()->user_pool().Broadcast(
      net::packets::user_remote::FlameWizardFlareBlink(
          user_.character_id(),
          teleported ? net::packets::user_remote::FlareBlinkChange::kTeleport
                     : net::packets::user_remote::FlareBlinkChange::kClear,
          position.skill_level, position.x, position.y),
      &user_);
}

void UserCombat::GrantExJablin() {
  if (user_.field() == nullptr || user_.dead() || ex_jablin_granted_) {
    return;
  }
  ex_jablin_granted_ = true;
  user_.socket().SendPacket(net::packets::user::UserRequestExJablin());
}

void UserCombat::SendDodgeSkillReady(
    const int32_t skill_id, const uint32_t update_time,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead() ||
      now - last_dodge_ready_ < game::constants::kMinDodgeReadyInterval) {
    return;
  }
  last_dodge_ready_ = now;
  pending_dodge_ready_ = PendingDodgeReady{
      .skill_id = skill_id, .update_time = update_time, .sent = now};
  user_.socket().SendPacket(net::packets::user::DodgeSkillReady());
}

// The client's CP 392 end is its update time plus 1000 * time at the LP 642
void UserCombat::OnMicroBuffEndTime(
    const int32_t skill_id, const uint32_t end_time,
    const std::chrono::steady_clock::time_point now) {
  const std::optional<PendingDodgeReady> pending = pending_dodge_ready_;
  pending_dodge_ready_.reset();
  const game::stat::LearnedSkill dodge =
      user_.skills().GetLearnedSkill(skill_id);
  if (!pending || pending->skill_id != skill_id || !dodge.learned()) {
    util::LogWarn("[User] {} micro buff {} end {} dropped: no LP 642 for it",
                  user_.character_id(), skill_id, end_time);
    return;
  }
  const int64_t elapsed =
      std::chrono::duration_cast<std::chrono::milliseconds>(now - pending->sent)
          .count();
  const auto duration = static_cast<uint32_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(
          std::chrono::seconds(std::max(dodge.data().time(), 0)))
          .count());
  // The client's update times are 32-bit, so the difference wraps
  const int64_t start =
      static_cast<int32_t>(end_time - duration - pending->update_time);
  if (start < 0 ||
      start > elapsed + game::constants::kMicroBuffEndSlack.count()) {
    util::LogWarn(
        "[User] {} micro buff {} end {} dropped: starts {} ms after the hit "
        "of {}",
        user_.character_id(), skill_id, end_time, start, pending->update_time);
    return;
  }
  size_t index = 0;
  while (index < micro_buff_count_ &&
         micro_buffs_[index].skill_id != skill_id) {
    ++index;
  }
  if (index == micro_buffs_.size()) {
    return;
  }
  micro_buff_count_ = std::max(micro_buff_count_, index + 1);
  micro_buffs_[index] = game::combat::MicroBuffEndTime{
      .skill_id = skill_id, .end_time = int64_t{end_time}};
}

namespace {

// CUserPool::OnUserRemotePacket 0x155B050 ignores a user past 50 a second
constexpr int64_t kRemoteFloodGuardLimit = 50;

static_assert(game::constants::kRemoteRelayBurst +
                  game::constants::kRemoteRelaysPerSecond <
              kRemoteFloodGuardLimit);

static_assert(game::constants::kMinRemoteRelayBurst > 0 &&
              game::constants::kMinRemoteRelayBurst <=
                  game::constants::kRemoteRelayBurst);

static_assert(game::constants::kMinRemoteRelaysPerSecond > 0 &&
              game::constants::kMinRemoteRelaysPerSecond <=
                  game::constants::kRemoteRelaysPerSecond);

static_assert(game::constants::EffectiveRemoteRelaysPerSecond(1) ==
              game::constants::kRemoteRelaysPerSecond);

static_assert(game::constants::EffectiveRemoteRelaysPerSecond(
                  game::constants::kRemoteRelayDensityPivot) ==
              game::constants::kRemoteRelaysPerSecond);

static_assert(game::constants::EffectiveRemoteRelaysPerSecond(50) <
              game::constants::EffectiveRemoteRelaysPerSecond(
                  game::constants::kRemoteRelayDensityPivot));

static_assert(game::constants::EffectiveRemoteRelaysPerSecond(100) <
              game::constants::EffectiveRemoteRelaysPerSecond(50));

static_assert(game::constants::EffectiveRemoteRelaysPerSecond(1000) ==
              game::constants::kMinRemoteRelaysPerSecond);

static_assert(game::constants::EffectiveRemoteRelayBurst(1) ==
              game::constants::kRemoteRelayBurst);

static_assert(game::constants::EffectiveRemoteRelayBurst(
                  game::constants::kRemoteRelayDensityPivot) ==
              game::constants::kRemoteRelayBurst);

static_assert(game::constants::EffectiveRemoteRelayBurst(50) <
              game::constants::EffectiveRemoteRelayBurst(
                  game::constants::kRemoteRelayDensityPivot));

static_assert(game::constants::EffectiveRemoteRelayBurst(100) <
              game::constants::EffectiveRemoteRelayBurst(50));

static_assert(game::constants::EffectiveRemoteRelayBurst(1000) ==
              game::constants::kMinRemoteRelayBurst);

// The budget counts thousandths of a packet, so a millisecond refills rate
constexpr int64_t kRelayCost = 1000;

// Bounds idle refill duration so multi-hour gaps never overflow int64_t
constexpr int64_t kMaxRelayRefillElapsedMs = 60'000;

int64_t CappedRelayRefillMs(
    const std::chrono::steady_clock::time_point last,
    const std::chrono::steady_clock::time_point now) noexcept {
  if (now <= last) {
    return 0;
  }
  constexpr auto kMaxWindow =
      std::chrono::duration_cast<std::chrono::steady_clock::duration>(
          std::chrono::milliseconds{kMaxRelayRefillElapsedMs});
  if (last <= std::chrono::steady_clock::time_point::max() - kMaxWindow &&
      now >= last + kMaxWindow) {
    return kMaxRelayRefillElapsedMs;
  }
  return std::chrono::duration_cast<std::chrono::milliseconds>(now - last)
      .count();
}

}  // namespace

bool UserCombat::TakeRemoteRelay(
    const std::chrono::steady_clock::time_point now, const bool essential) {
  const size_t field_users =
      user_.field() != nullptr ? user_.field()->user_pool().users().size() : 0;
  return TakeRemoteRelay(now, essential, field_users);
}

bool UserCombat::TakeRemoteRelay(
    const std::chrono::steady_clock::time_point now, const bool essential,
    const size_t field_users) {
  const int64_t capped_elapsed =
      CappedRelayRefillMs(remote_relay_refilled_, now);
  remote_relay_refilled_ = now;
  const int64_t rate =
      game::constants::EffectiveRemoteRelaysPerSecond(field_users);
  const int64_t full =
      int64_t{game::constants::EffectiveRemoteRelayBurst(field_users)} *
      kRelayCost;
  remote_relay_budget_ = std::min(
      full, std::max(-full, remote_relay_budget_) + capped_elapsed * rate);
  if (remote_relay_budget_ < kRelayCost && !essential) {
    return false;
  }
  remote_relay_budget_ = std::max(-full, remote_relay_budget_ - kRelayCost);
  return true;
}

void UserCombat::OnMovingShootAttackPrepare(
    const game::combat::MovingShootAttackPrepareRequest& request,
    const std::chrono::steady_clock::time_point now) {
  if (user_.field() == nullptr || user_.dead()) {
    return;
  }
  using game::stat::CharacterTemporaryStat;
  // Jaguar Rider is the RideVehicle reason of every jaguar mount
  const bool on_jaguar = user_.buffs().mutable_temporary_stats().GetValue(
                             CharacterTemporaryStat::kRideVehicle) != 0 &&
                         user_.buffs().mutable_temporary_stats().GetReason(
                             CharacterTemporaryStat::kRideVehicle) ==
                             game::skill::SkillIdValue(
                                 game::skill::SkillId::kWildHunterJaguarRider);
  // is_smoothing_movingshoot 0xC726C0 also takes a 33xx basic shot
  const bool basic_shot =
      request.skill_id == 0 &&
      game::job::IsJobBranch(user_.character_data().character_stat().job,
                             game::job::Job::kWildHunter);
  const game::stat::LearnedSkill learned =
      request.skill_id == 0 ? game::stat::LearnedSkill{}
                            : user_.skills().GetLearnedSkill(request.skill_id);
  const bool rider_shot =
      game::combat::IsWildhunterRidingShotSkill(request.skill_id) &&
      learned.learned();
  if (!on_jaguar || (!basic_shot && !rider_shot)) {
    util::LogWarn(
        "[User] {} moving shoot prepare {} refused: not a learned rider shot "
        "on the jaguar",
        user_.character_id(), request.skill_id);
    return;
  }
  // 0x14C7A10 sends its CP 145 right after CP 110, before the shot it follows
  if (rider_shot && !moving_shoot_prepare_skill_) {
    last_skill_attack_ =
        AcceptedAttack{.skill_id = request.skill_id, .hit = true, .at = now};
  }
  moving_shoot_prepare_skill_ = request.skill_id;
  if (TakeRemoteRelay(now, false)) {
    user_.field()->user_pool().BroadcastCoalesced(
        net::packets::user_remote::UserMovingShootAttackPrepare(
            user_.character_id(), user_.character_data().character_stat().level,
            util::ClampToUint8(learned.level), request),
        &user_);
  }
}

bool UserCombat::RequestBonusAttack(
    const int32_t skill_id, const std::span<const uint32_t> mob_ids,
    const int32_t attack_count, const std::chrono::steady_clock::time_point now,
    const std::chrono::milliseconds mob_delay) {
  if (user_.field() == nullptr || mob_ids.empty() || attack_count <= 0 ||
      !game::combat::IsBonusAttackSkill(skill_id)) {
    return false;
  }
  game::combat::BonusAttackTicket ticket;
  ticket.skill_id = skill_id;
  ticket.mob_count = std::min(mob_ids.size(), ticket.mob_ids.size());
  std::ranges::copy(mob_ids.first(ticket.mob_count), ticket.mob_ids.begin());
  ticket.attack_count = std::min(
      attack_count, static_cast<int32_t>(game::combat::kMaxAttackHits));
  ticket.expires = now + game::constants::kBonusAttackTicketWindow;
  user_.socket().SendPacket(net::packets::user::UserBonusAttackRequest(
      skill_id, ticket.attack_count, ticket.mob_list(), mob_delay));
  const auto expired = std::ranges::remove_if(
      std::span(bonus_attacks_).first(bonus_attack_count_),
      [now](const game::combat::BonusAttackTicket& held) {
        return now > held.expires;
      });
  bonus_attack_count_ -= expired.size();
  if (bonus_attack_count_ == bonus_attacks_.size()) {
    std::ranges::copy(std::span(bonus_attacks_).subspan(1),
                      bonus_attacks_.begin());
    --bonus_attack_count_;
  }
  bonus_attacks_[bonus_attack_count_++] = ticket;
  return true;
}

bool UserCombat::HasBonusAttackOn(
    const int32_t skill_id, const uint32_t mob_id,
    const std::chrono::steady_clock::time_point now) const {
  return std::ranges::any_of(
      std::span(bonus_attacks_).first(bonus_attack_count_),
      [skill_id, mob_id, now](const game::combat::BonusAttackTicket& ticket) {
        return ticket.skill_id == skill_id && now <= ticket.expires &&
               std::ranges::contains(ticket.mob_list(), mob_id);
      });
}

std::expected<game::combat::BonusAttackTicket, std::string_view>
UserCombat::TakeBonusAttack(const game::combat::AttackRequest& request,
                            const std::chrono::steady_clock::time_point now) {
  if (bonus_attack_count_ == 0) {
    return std::unexpected("no LP 723 asked for it");
  }
  const std::span held = std::span(bonus_attacks_).first(bonus_attack_count_);
  const auto fits = [&request,
                     now](const game::combat::BonusAttackTicket& ticket) {
    if (ticket.skill_id != request.skill_id || now > ticket.expires ||
        std::cmp_greater(request.hit_count, ticket.attack_count) ||
        request.target_count > ticket.mob_count) {
      return false;
    }
    return std::ranges::all_of(
        request.target_list(),
        [&ticket](const game::combat::AttackTarget& target) {
          return target.mob_id == 0 ||
                 std::ranges::contains(ticket.mob_list(), target.mob_id);
        });
  };
  const auto found = std::ranges::find_if(held, fits);
  if (found == held.end()) {
    return std::unexpected("no open LP 723 names these targets and lines");
  }
  const game::combat::BonusAttackTicket ticket = *found;
  std::ranges::copy(std::next(found), held.end(), found);
  --bonus_attack_count_;
  return ticket;
}

void UserCombat::SeedDamageReplays() {
  replay_state_->damage_replay.Seed(damage_seeds_);
  replay_state_->mob_hit_replay.Seed(damage_seeds_);
  replay_state_->summoned_damage_replay.Seed(damage_seeds_);
}

void UserCombat::OnEnterField() {
  death_count_ui_ = {};
  // The CUserLocal ctor 0x152FB97 clears +0xBC38
  final_attack_source_skill_ = 0;
  // The new CUserLocal has an empty CMicroBuff
  micro_buff_count_ = 0;
  pending_dodge_ready_.reset();
  held_area_dots_.Clear();
  attack_origin_.reset();
  // The new CUserLocal starts with +0xD40C and +0xD408 clear
  ex_jablin_granted_ = false;
  replay_state_->damage_replay.set_next_attack_critical(false);
}

void UserCombat::OnLeaveField() {
  pending_onekill_.reset();
  mob_ban_ready_at_ = {};
  repeat_skill_.reset();
  serial_attack_.reset();
  bonus_attack_count_ = 0;
  moving_shoot_prepare_skill_.reset();
  shot_body_permit_.reset();
}

UserCombat::UserCombat(User& user)
    : user_(user),
      damage_seeds_(MakeDamageSeeds()),
      replay_state_(std::make_unique<ReplayState>()) {}

UserCombat::~UserCombat() = default;

}  // namespace lonems::user
