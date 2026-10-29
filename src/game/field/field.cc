#include "game/field/field.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/character/character_stat.h"
#include "game/combat/combat.h"
#include "game/constants/combat_constants.h"
#include "game/constants/reward_constants.h"
#include "game/field/field_data.h"
#include "game/field/field_state.h"
#include "game/field/move_path.h"
#include "game/field/pool/drop_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/field/quick_move.h"
#include "game/guild/guild_mark.h"
#include "game/inventory/inventory_change.h"
#include "game/item/item.h"
#include "game/item/item_slot.h"
#include "game/job/job_event.h"
#include "game/mob/mob.h"
#include "game/npc/npc.h"
#include "game/quest/quest_demand.h"
#include "game/reward/reward.h"
#include "game/skill/skill_event.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/mob_pool_packet.h"
#include "net/packets/field/npc_pool_packet.h"
#include "net/packets/field/user_pool_packet.h"
#include "net/packets/stage/stage_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "net/packets/wvs_context/message_packet.h"
#include "server/field_config.h"
#include "server/server_settings.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

// Map.wz portal type 0 is a start point (sp), where CField puts a new user
constexpr int32_t kStartPointPortalType = 0;
constexpr int64_t kMillisPerMinute = 60'000;
// CMob::OnMove 0xAE8840 flags. Their mapping from CP 641 is not traced yet
constexpr uint8_t kMobMoveRelayFlags = 0;
// CMob::OnMove 0xAE8840 last u8. Its meaning is not traced yet
constexpr bool kMobMoveRelayUnknownAfterPath = false;

user::FieldPosition PositionOf(const wz::Portal& portal) {
  return user::FieldPosition{.x = static_cast<int16_t>(portal.x),
                             .y = static_cast<int16_t>(portal.y),
                             .foothold = 0,
                             .move_action = 0};
}

// CPortalList::FindPortal (KMST 0xE52ED0) takes y within 50 of the portal
constexpr int32_t kPortalRangeY = 50;
// The widest x range HandleUpKeyDown 0x14DA37A passes to FindPortal
constexpr int32_t kPortalRangeX = 200;
// CUserLocal::CheckPortal_Collision 0x14D9D40: a portal tm of this leads
// nowhere
constexpr int32_t kNoTargetField = 999999999;

// The server position trails the client by the moves it has not sent yet
constexpr int32_t kUnsentMoveSlackX = 100;
// A fall into a portal arrived with the server position up to 284 px above
constexpr int32_t kUnsentFallSlackY = 400;

bool IsNearPortal(const int32_t x, const int32_t y, const wz::Portal& portal) {
  return std::abs(x - portal.x) <= kPortalRangeX &&
         std::abs(y - portal.y) <= kPortalRangeY;
}

bool IsServerPositionNearPortal(const user::FieldPosition& known,
                                const wz::Portal& portal) {
  return std::abs(known.x - portal.x) <= kPortalRangeX + kUnsentMoveSlackX &&
         known.y >= portal.y - kPortalRangeY - kUnsentFallSlackY &&
         known.y <= portal.y + kPortalRangeY;
}

// CUserRemote::OnHit 0x1578FA0 reads a skill id after this damage, a miss
constexpr int32_t kMissDamage = -1;

int32_t FirstStartPoint(const wz::FieldTemplate& field) {
  for (const wz::Portal& portal : field.portals()) {
    if (portal.type == kStartPointPortalType) {
      return portal.sn;
    }
  }
  return 0;
}

// The share of a mob's EXP its damage earns, at least 1 for any damage
int64_t ExpShare(const int64_t mob_exp, const int64_t damage,
                 const int64_t max_hp) {
  if (mob_exp <= 0 || damage <= 0) {
    return 0;
  }
  const auto share = static_cast<int64_t>(static_cast<double>(mob_exp) *
                                          static_cast<double>(damage) /
                                          static_cast<double>(max_hp));
  return std::clamp<int64_t>(share, 1, mob_exp);
}

}  // namespace

Field::Field(const wz::FieldTemplate& field_template,
             const FieldChannel& channel, FieldInstance* instance,
             const FieldClock::time_point now)
    : field_template_(&field_template),
      channel_(&channel),
      instance_(instance),
      empty_since_(now) {
  npc_pool_.Spawn(field_template, field_data());
  mob_pool_.BuildGens(field_template);
  reactor_pool_.Spawn(field_template);
}

const FieldData* Field::field_data() const {
  return channel_->field_data != nullptr
             ? channel_->field_data->GetField(field_id())
             : nullptr;
}

NpcReloadCount Field::ReloadFieldData() {
  return npc_pool_.Reload(*field_template_, field_data(), user_pool_);
}

user::FieldPosition Field::ResolveSpawn(const TransferTarget& target) const {
  if (target.spawn_position) {
    return user::FieldPosition{
        .x = static_cast<int16_t>(target.spawn_position->x),
        .y = static_cast<int16_t>(target.spawn_position->y),
        .foothold = 0,
        .move_action = 0};
  }
  const std::span<const wz::Portal> portals = field_template_->portals();
  for (const wz::Portal& portal : portals) {
    if (std::cmp_equal(portal.sn, target.portal)) {
      return PositionOf(portal);
    }
  }
  for (const wz::Portal& portal : portals) {
    if (portal.type == kStartPointPortalType) {
      return PositionOf(portal);
    }
  }
  return user::FieldPosition{};
}

int32_t Field::NearestStartPoint(const user::FieldPosition& position,
                                 const int32_t fallback) const {
  int32_t nearest = fallback;
  int64_t nearest_distance = std::numeric_limits<int64_t>::max();
  for (const wz::Portal& portal : field_template_->portals()) {
    if (portal.type != kStartPointPortalType) {
      continue;
    }
    const int64_t dx = int64_t{portal.x} - position.x;
    const int64_t dy = int64_t{portal.y} - position.y;
    const int64_t distance = (dx * dx) + (dy * dy);
    if (distance < nearest_distance) {
      nearest_distance = distance;
      nearest = portal.sn;
    }
  }
  return nearest;
}

void Field::AddUser(user::User& user, TransferTarget target,
                    const FieldClock::time_point now) {
  target.field_id = field_id();
  const user::FieldPosition position = ResolveSpawn(target);
  user_pool_.Insert(user);
  user.OnEnterField(*this, static_cast<uint32_t>(field_id()), position);
  character::CharacterStat& stat =
      user.mutable_character_data().mutable_character_stat();
  // The saved position is never an instanced field
  const int32_t saved_field =
      instance_ != nullptr ? instance_->return_field() : field_id();
  const uint8_t saved_portal =
      instance_ != nullptr ? instance_->return_portal() : target.portal;
  if (std::cmp_not_equal(stat.pos_map, saved_field) ||
      std::cmp_not_equal(stat.portal, saved_portal)) {
    stat.pos_map = static_cast<uint32_t>(saved_field);
    stat.portal = saved_portal;
    user.MarkDirty();
  }

  const bool character_data = !user.character_data_sent();
  user.socket().SendPacket(net::packets::stage::SetField(
      user, channel_->channel_id, *channel_->notifier, stage_state_, target));
  user.set_character_data_sent();
  if (character_data) {
    // CStage::OnSetField 0xCF6E3C, after the CharacterData cooltimes
    skill::SkillEventData set_field;
    set_field.stat_changed.set_field = true;
    skill::RunSkillEvents(user, skill::SkillEvent::kStatChanged, set_field);
  }

  const guild::GuildMark no_guild;
  for (const user::User* other : user_pool_.users()) {
    if (other != &user) {
      user.socket().SendPacket(
          net::packets::user_pool::UserEnterField(*other, no_guild));
    }
  }
  npc_pool_.SendEnterField(user);
  user.socket().SendPacket(net::packets::field::SetQuickMoveInfo(
      QuickMoveInfosFor(*field_template_, util::NowUnixMillis())));
  mob_pool_.SendEnterField(user);
  drop_pool_.SendEnterField(user);
  reactor_pool_.SendEnterField(user);
  user_pool_.Broadcast(net::packets::user_pool::UserEnterField(user, no_guild),
                       &user);
  summoned_pool_.SendEnterField(user, user_pool_);
  summoned_pool_.ReregisterCarried(user, user_pool_, now);

  const bool first_user = user_pool_.users().size() == 1;
  npc_pool_.OnUserEnter(user);
  mob_pool_.OnUserEnter(user);
  if (first_user) {
    mob_pool_.SpawnInitial(now, DayTimeAt(util::NowUnixMillis()), user_pool_,
                           channel_->rng);
  }
  job::RunJobEvent(user, job::JobEvent::kEnterField, {});
  skill::SkillEventData entered;
  skill::RunSkillEvents(user, skill::SkillEvent::kEnterField, entered);
  if (instance_ != nullptr) {
    instance_->OnUserEntered(user, field_id());
  }
}

void Field::RemoveUser(user::User& user, const FieldClock::time_point now) {
  // The pool drops the pointer first, so a throw below never leaves it behind
  user_pool_.Erase(user);
  if (user_pool_.empty()) {
    empty_since_ = now;
  }
  const std::optional<script::ConversationHandle> conversation =
      user.conversation();
  user.clear_conversation();
  user.OnLeaveField();
  if (conversation && channel_->script_engine != nullptr) {
    channel_->script_engine->Cancel(*conversation);
  }
  mob_pool_.OnUserLeave(user, user_pool_);
  npc_pool_.OnUserLeave(user, user_pool_);
  summoned_pool_.TakeOwned(user.character_id(), user_pool_,
                           user.carried_summoned());
  user_pool_.Broadcast(
      net::packets::user_pool::UserLeaveField(user.character_id()));
  if (instance_ != nullptr) {
    instance_->OnUserLeft(user, field_id(), now);
  }
}

void Field::Update(const FieldClock::time_point now) {
  mob_pool_.Update(now, DayTimeAt(util::NowUnixMillis()), user_pool_,
                   channel_->rng);
  for (mob::Mob& mob : mob_pool_.mutable_mobs()) {
    if (!mob.has_temporary_stat()) {
      continue;
    }
    if (const mob::MobStatFlags reset = mob.ResetExpiredTemporaryStats(now);
        !reset.IsEmpty()) {
      user_pool_.Broadcast(net::packets::mob_pool::MobStatReset(mob, reset),
                           nullptr);
    }
  }
  drop_pool_.Update(now, user_pool_);
  reactor_pool_.Update(now, user_pool_);
  RemovedSummonedList expired;
  const size_t expired_count = summoned_pool_.Update(now, user_pool_, expired);
  for (const RemovedSummoned& left : std::span(expired).first(expired_count)) {
    if (user::User* owner = user_pool_.Find(left.summoned.owner_id())) {
      owner->OnSummonedRemoved(left.summoned, left.leave);
    }
  }
  for (user::User* user : user_pool_.users()) {
    user->UpdateTemporaryStats(now);
  }
}

void Field::OnMobDead(const DeadMob& mob,
                      const std::span<const uint32_t> killers,
                      const FieldClock::time_point now) {
  for (const uint32_t killer : killers) {
    if (user::User* user = user_pool_.Find(killer); user != nullptr) {
      user->OnMobKilled(mob.mob_template->template_id(), 1);
    }
  }
  static_cast<void>(DropRewards(*mob.mob_template, mob.x, mob.y, mob.object_id,
                                killers, now));
}

std::optional<combat::AttackResult> Field::OnUserAttack(
    user::User& user, const combat::AttackRequest& request,
    const wz::SkillLevelData& skill, const combat::AttackDraws& draws,
    const combat::AttackReplayInput& input, const FieldClock::time_point now) {
  const std::span<const combat::AttackTarget> targets = request.target_list();
  for (size_t index = 0; index < targets.size(); ++index) {
    const combat::AttackTarget& target = targets[index];
    if (std::ranges::contains(targets.first(index), target.mob_id,
                              &combat::AttackTarget::mob_id)) {
      util::LogWarn("[Field {}] {} attack refused: mob {} listed twice",
                    field_id(), user.character_id(), target.mob_id);
      return std::nullopt;
    }
    const std::span<const int32_t> lines =
        std::span(target.damage).first(request.hit_count);
    if (const auto negative = std::ranges::find_if(
            lines, [](const int32_t damage) { return damage < 0; });
        negative != lines.end()) {
      util::LogWarn(
          "[Field {}] {} attack refused: skill {} sent {} damage on mob {}",
          field_id(), user.character_id(), request.skill_id, *negative,
          target.mob_id);
      return std::nullopt;
    }
  }

  const combat::AttackerStat attacker =
      combat::MakeAttackerStat(user.character_data(), user.basic_stat(),
                               user.secondary_stat(), user.temporary_stats());
  const int64_t max_damage = combat::GetProvisionalMaxDamage(attacker, skill);
  const combat::AttackReach reach = combat::GetAttackReach(skill);
  // The live targets in reach, relayed and dealt
  combat::AttackRequest accepted = request;
  accepted.target_count = 0;
  std::array<combat::ReplayTarget, combat::kMaxAttackTargets> replay_targets{};
  for (size_t index = 0; index < targets.size(); ++index) {
    const combat::AttackTarget& target = targets[index];
    const mob::Mob* mob = mob_pool_.Find(target.mob_id);
    if (mob == nullptr || mob->dead()) {
      util::LogDebug("[Field {}] {} hit mob {} after it died", field_id(),
                     user.character_id(), target.mob_id);
      continue;
    }
    if (mob->template_id() != target.template_id) {
      util::LogWarn("[Field {}] {} attack refused: mob {} is {}, sent {}",
                    field_id(), user.character_id(), target.mob_id,
                    mob->template_id(), target.template_id);
      return std::nullopt;
    }
    if (std::abs(mob->x() - user.position().x) > reach.x ||
        std::abs(mob->y() - user.position().y) > reach.y) {
      util::LogWarn(
          "[Field {}] {} attack on mob {} skipped: mob at ({}, {}), user at "
          "({}, {}), reach ({}, {})",
          field_id(), user.character_id(), target.mob_id, mob->x(), mob->y(),
          user.position().x, user.position().y, reach.x, reach.y);
      continue;
    }
    replay_targets[accepted.target_count] = combat::ReplayTarget{
        .index = index, .mob = combat::MakeLiveCalcDamageMob(*mob)};
    accepted.targets[accepted.target_count++] = target;
  }

  // The client's own lines where the replay matched them, else the bound
  const combat::AttackReplay replay = user.mutable_damage_replay().Resolve(
      draws, input, std::span(replay_targets).first(accepted.target_count),
      now);
  for (size_t kept_index = 0; kept_index < accepted.target_count;
       ++kept_index) {
    combat::AttackTarget& kept = accepted.targets[kept_index];
    const size_t index = replay_targets[kept_index].index;
    if (replay.exact(index)) {
      kept.critical = replay.critical[index];
      continue;
    }
    int32_t highest = 0;
    int32_t clamped = 0;
    for (int32_t& damage : std::span(kept.damage).first(request.hit_count)) {
      if (damage > max_damage) {
        highest = std::max(highest, damage);
        damage = static_cast<int32_t>(max_damage);
        ++clamped;
      }
    }
    if (clamped > 0) {
      util::LogWarn(
          "[Field {}] {} skill {} on mob {}: {} of {} lines above the bound "
          "{} (highest {}), clamped",
          field_id(), user.character_id(), request.skill_id, kept.template_id,
          clamped, request.hit_count, max_damage, highest);
    }
  }

  if (user.TakeRemoteRelay(now, false)) {
    user_pool_.Broadcast(
        net::packets::user_remote::UserAttack(
            net::packets::user_remote::RemoteAttacker{
                .character_id = user.character_id(),
                .level = user.character_data().character_stat().level,
                .bullet_item_id =
                    combat::GetBulletItemId(user.character_data(), request)},
            accepted),
        &user);
  }
  combat::AttackResult result;
  for (const combat::AttackTarget& target : accepted.target_list()) {
    // A kill erases its mob and may spawn revives, which moves the others
    mob::Mob* mob = mob_pool_.Find(target.mob_id);
    if (mob == nullptr || mob->dead()) {
      continue;
    }
    const mob::DamageResult damage =
        mob->Damage(user.character_id(), accepted.TotalDamage(target));
    user.socket().SendPacket(net::packets::mob_pool::MobHpIndicator(*mob));
    result.targets[result.target_count++] =
        combat::AttackTargetResult{.mob_id = target.mob_id,
                                   .template_id = target.template_id,
                                   .damage = damage.dealt,
                                   .killed = damage.killed};
    if (damage.killed) {
      OnMobDie(target.mob_id, user.character_id(), now);
      if (user.field() != this) {
        break;
      }
    }
  }
  return result;
}

bool Field::SetMobTemporaryStat(
    const ObjectId mob_id,
    const std::span<const mob::MobTemporaryStatEntry> entries,
    const FieldClock::time_point now) {
  mob::Mob* mob = mob_pool_.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  const mob::MobStatFlags changed = mob->SetTemporaryStat(entries);
  if (changed.IsEmpty()) {
    return false;
  }
  user_pool_.Broadcast(net::packets::mob_pool::MobStatSet(*mob, changed, now),
                       nullptr);
  return true;
}

bool Field::KillMob(user::User& user, const ObjectId mob_id,
                    const FieldClock::time_point now) {
  mob::Mob* mob = mob_pool_.Find(mob_id);
  if (mob == nullptr || mob->dead()) {
    return false;
  }
  const mob::DamageResult damage = mob->Damage(user.character_id(), mob->hp());
  if (!damage.killed) {
    return false;
  }
  OnMobDie(mob_id, user.character_id(), now);
  return true;
}

void Field::OnMobDie(const ObjectId mob_id, const uint32_t last_hitter,
                     const FieldClock::time_point now) {
  const mob::Mob* mob = mob_pool_.Find(mob_id);
  if (mob == nullptr) {
    return;
  }
  // Copied out first: a revive or a level up can move the mob in the pool
  const DeadMob dead{.mob_template = &mob->mob_template(),
                     .object_id = mob_id,
                     .x = mob->x(),
                     .y = mob->y()};
  const mob::MobSpawn spawn{
      .x = mob->x(), .y = mob->y(), .foothold = mob->foothold(), .flip = false};
  std::array<mob::DamageLogEntry, constants::kMaxDamageLogEntries> log{};
  const std::span<const mob::DamageLogEntry> entries = mob->damage_log();
  std::ranges::copy(entries, log.begin());
  const std::span<mob::DamageLogEntry> attackers =
      std::span(log).first(entries.size());
  std::ranges::sort(attackers, std::ranges::greater{},
                    &mob::DamageLogEntry::damage);
  const int64_t max_hp = std::max<int64_t>(1, mob->max_hp());

  // CMob::Init links a revive to the dead mob, so it enters before the leave
  for (const int32_t revive_id : dead.mob_template->revives()) {
    if (const wz::MobTemplate* revive =
            wz::MobInfo::Get().GetMobTemplate(revive_id)) {
      static_cast<void>(
          mob_pool_.SpawnAt(*revive, spawn, mob::MobAppearType::kRevived,
                            static_cast<int32_t>(mob_id), user_pool_));
    }
  }
  mob_pool_.Remove(mob_id, mob::MobLeaveType::kDie, now, user_pool_);

  const int64_t mob_exp =
      int64_t{dead.mob_template->exp()} * server::GetServerSettings().exp_rate;
  std::array<uint32_t, constants::kMaxDamageLogEntries> killers{};
  size_t killer_count = 0;
  for (const mob::DamageLogEntry& entry : attackers) {
    user::User* attacker = user_pool_.Find(entry.character_id);
    if (attacker == nullptr) {
      continue;
    }
    killers[killer_count++] = entry.character_id;
    const int64_t share = ExpShare(mob_exp, entry.damage, max_hp);
    if (share > 0) {
      static_cast<void>(attacker->IncExp(
          share, net::packets::message::IncExpMessage{
                     .is_last_hit = entry.character_id == last_hitter,
                     .inc_exp = util::ClampToInt32(share),
                     .on_quest = false,
                     .quest_bonus_rate = 0,
                     .quest_bonus_remain_count = 0}));
    }
  }
  OnMobDead(dead, std::span(killers).first(killer_count), now);
  if (instance_ != nullptr) {
    instance_->OnMobDied({.mob_id = mob_id,
                          .template_id = dead.mob_template->template_id(),
                          .field_id = field_id(),
                          .killer = last_hitter,
                          .x = dead.x,
                          .y = dead.y});
  }
}

std::optional<ObjectId> Field::SpawnMob(const int32_t template_id,
                                        const int32_t x, const int32_t y) {
  const wz::MobTemplate* mob_template =
      wz::MobInfo::Get().GetMobTemplate(template_id);
  if (mob_template == nullptr || !std::in_range<int16_t>(x) ||
      !std::in_range<int16_t>(y)) {
    return std::nullopt;
  }
  const std::optional<FootholdPoint> floor =
      GetFootholdUnderneath(*field_template_, x, y);
  if (!floor || mob_pool_.size() >= server::kMaxSpawnedMobsPerField) {
    return std::nullopt;
  }
  const ObjectId id = mob_pool_.SpawnAt(
      *mob_template,
      mob::MobSpawn{.x = static_cast<int16_t>(x),
                    .y = static_cast<int16_t>(floor->y),
                    .foothold = static_cast<int16_t>(floor->foothold),
                    .flip = false},
      mob::MobAppearType::kRegen, 0, user_pool_);
  if (id == 0) {
    return std::nullopt;
  }
  return id;
}

size_t Field::CountMobs(const int32_t template_id) const {
  if (template_id == 0) {
    return mob_pool_.size();
  }
  return static_cast<size_t>(
      std::ranges::count_if(mob_pool_.mobs(), [template_id](const mob::Mob& m) {
        return m.template_id() == template_id && !m.dead();
      }));
}

size_t Field::RemoveMobs(const FieldClock::time_point now) {
  std::vector<ObjectId> ids;
  ids.reserve(mob_pool_.size());
  for (const mob::Mob& mob : mob_pool_.mobs()) {
    ids.push_back(mob.object_id());
  }
  for (const ObjectId id : ids) {
    mob_pool_.Remove(id, mob::MobLeaveType::kRemove, now, user_pool_);
  }
  return ids.size();
}

void Field::OnUserHitByMob(user::User& user, const combat::HitRequest& hit,
                           const FieldClock::time_point now) {
  // The client drew CalcDamage +0x40 for every CP 111 it sent
  const combat::HitReplay replay = user.ReplayMobHit(hit, now);
  if (user.dead()) {
    return;
  }
  if (hit.damage < kMissDamage) {
    util::LogWarn("[Field {}] {} hit refused: damage {} (index {})", field_id(),
                  user.character_id(), hit.damage, hit.attack_index);
    return;
  }
  if (hit.damage <= 0) {
    if (hit.attack_index != combat::kHitBySkillObject &&
        user.TakeRemoteRelay(now, false)) {
      user_pool_.Broadcast(net::packets::user_remote::UserHit(
                               user.character_id(), hit, hit.damage),
                           &user);
    }
    return;
  }
  int64_t max_damage = user.character_data().character_stat().max_hp;
  bool relay = hit.attack_index != combat::kHitBySkillObject;
  if (hit.by_mob()) {
    const wz::MobTemplate* mob_template =
        wz::MobInfo::Get().GetMobTemplate(hit.template_id);
    const mob::Mob* mob = mob_pool_.Find(hit.mob_id);
    if (mob_template == nullptr ||
        (mob != nullptr && !mob->dead() &&
         (mob->template_id() != hit.template_id ||
          std::abs(mob->x() - user.position().x) > constants::kHitRangeX ||
          std::abs(mob->y() - user.position().y) > constants::kHitRangeY))) {
      util::LogWarn(
          "[Field {}] {} hit by mob {} ({}) for {} not relayed: the mob is {} "
          "at ({}, {}), the user at ({}, {})",
          field_id(), user.character_id(), hit.mob_id, hit.template_id,
          hit.damage, mob == nullptr ? 0 : mob->template_id(),
          mob == nullptr ? 0 : mob->x(), mob == nullptr ? 0 : mob->y(),
          user.position().x, user.position().y);
      relay = false;
    }
    if (mob_template != nullptr) {
      max_damage = combat::GetMaxMobDamage(*mob_template, hit.attack_index);
    }
  }
  // Applied even above the bound, since the client already took the HP
  const bool verified =
      replay.verdict != combat::HitReplayVerdict::kNotReplayed &&
      replay.verdict != combat::HitReplayVerdict::kLost;
  if (!verified && hit.damage > max_damage) {
    util::LogWarn("[Field {}] {} hit for {} above the bound {} (index {})",
                  field_id(), user.character_id(), hit.damage, max_damage,
                  hit.attack_index);
  }
  user.OnHit(hit.damage);
  if (relay && user.TakeRemoteRelay(now, false)) {
    user_pool_.Broadcast(
        net::packets::user_remote::UserHit(user.character_id(), hit,
                                           replay.RelayDamage(hit.damage)),
        &user);
  }
}

TransferTarget Field::DeathReturnTarget(const user::User& user) const {
  // A returnMap may point into the instance or nowhere useful, so it leaves
  if (instance_ != nullptr) {
    TransferTarget exit = instance_->ExitTarget();
    exit.revive = true;
    return exit;
  }
  const int32_t return_field = field_template_->return_map();
  if (return_field > 0 && return_field != kNoTargetField &&
      return_field != field_id()) {
    if (const wz::FieldTemplate* destination =
            wz::FieldInfo::Get().GetField(return_field)) {
      return TransferTarget{
          .field_id = return_field,
          .instance = kSharedInstance,
          .portal = static_cast<uint8_t>(FirstStartPoint(*destination)),
          .spawn_position = std::nullopt,
          .revive = true,
          .white_fade_in_out = false,
          .overlap_screen = false};
    }
  }
  return TransferTarget{
      .field_id = field_id(),
      .instance = kSharedInstance,
      .portal = static_cast<uint8_t>(NearestStartPoint(user.position(), 0)),
      .spawn_position = std::nullopt,
      .revive = true,
      .white_fade_in_out = false,
      .overlap_screen = false};
}

size_t Field::DropRewards(const wz::MobTemplate& mob, const int16_t x,
                          const int16_t y, const uint32_t source_id,
                          const std::span<const uint32_t> killers,
                          const FieldClock::time_point now) {
  const std::shared_ptr<const reward::RewardInfo> rewards = channel_->rewards;
  if (rewards == nullptr || channel_->rng == nullptr) {
    return 0;
  }
  util::Rng& rng = *channel_->rng;
  std::array<uint16_t, constants::kMaxRewardsPerKill> quests{};
  size_t quest_count = 0;
  const auto add_quest = [&](const uint16_t quest_id) {
    if (quest_id == 0 || quest_count == quests.size() ||
        std::ranges::contains(std::span(quests).first(quest_count), quest_id)) {
      return;
    }
    for (const uint32_t killer : killers) {
      if (const user::User* user = user_pool_.Find(killer);
          user != nullptr &&
          quest::GetQuestState(user->character_data(), quest_id) ==
              quest::QuestState::kPerform) {
        quests[quest_count++] = quest_id;
        return;
      }
    }
  };
  if (const reward::MobReward* table = rewards->GetMob(mob.template_id())) {
    for (const reward::RewardEntry& entry : rewards->entries(*table)) {
      add_quest(entry.quest_id);
    }
  }
  for (const reward::GlobalReward& global : rewards->globals()) {
    add_quest(global.entry.quest_id);
  }

  reward::RewardRollList rolls;
  reward::Roll(
      *rewards, mob,
      reward::RewardRates{.drop_rate = server::GetServerSettings().drop_rate,
                          .meso_rate = server::GetServerSettings().meso_rate},
      std::span(quests).first(quest_count), rng, rolls);
  const uint32_t owner = killers.empty() ? 0 : killers.front();
  const int64_t now_millis = util::NowUnixMillis();
  const auto count = static_cast<int32_t>(rolls.size);
  size_t dropped = 0;
  for (int32_t i = 0; i < count; ++i) {
    const reward::RewardRoll& roll = rolls.rolls[i];
    Drop drop;
    if (roll.item_id != 0) {
      std::expected<item::ItemSlot, item::ItemCreateError> created =
          item::CreateItem(
              item::ItemGrant{.item_id = roll.item_id,
                              .count = roll.count,
                              .source = item::ItemSource::kMobDrop,
                              .period_millis = 0,
                              .variance = item::ItemVariance::kNormal},
              now_millis, rng);
      if (!created) {
        util::LogError("[Field {}] Mob {} reward {} x{} not created: {}",
                       field_id(), mob.template_id(), roll.item_id, roll.count,
                       item::ItemCreateErrorName(created.error()));
        continue;
      }
      drop.item = std::move(*created);
      drop.period_minutes = roll.period_minutes;
    } else {
      drop.meso = roll.meso;
    }
    drop.owner_id = owner;
    drop.own_type = owner != 0 ? DropOwnType::kUser : DropOwnType::kFreeForAll;
    if (roll.quest_id != 0) {
      for (const uint32_t killer : killers) {
        const user::User* user = user_pool_.Find(killer);
        if (user != nullptr && drop.visible_count < kMaxDropViewers &&
            quest::GetQuestState(user->character_data(), roll.quest_id) ==
                quest::QuestState::kPerform) {
          drop.visible_to[drop.visible_count++] = killer;
        }
      }
    }
    drop.source_id = source_id;
    drop.x = static_cast<int16_t>(
        x + ((2 * i - (count - 1)) * constants::kDropSpacing / 2));
    drop.y = y;
    drop.start_x = x;
    drop.start_y = y;
    drop.created = now;
    drop.expires = now + constants::kDropExpireTime;
    drop_pool_.Spawn(std::move(drop), std::chrono::milliseconds::zero(),
                     user_pool_);
    ++dropped;
  }
  return dropped;
}

std::optional<ObjectId> Field::DropReactorItem(
    const int32_t item_id, const int32_t count, const int16_t x,
    const int16_t y, const uint32_t reactor_id, const uint32_t owner_id,
    const FieldClock::time_point now) {
  if (channel_->rng == nullptr) {
    return std::nullopt;
  }
  std::expected<item::ItemSlot, item::ItemCreateError> created =
      item::CreateItem(item::ItemGrant{.item_id = item_id,
                                       .count = count,
                                       .source = item::ItemSource::kReactorDrop,
                                       .period_millis = 0,
                                       .variance = item::ItemVariance::kNormal},
                       util::NowUnixMillis(), *channel_->rng);
  if (!created) {
    util::LogWarn("[Field {}] Reactor {} item {} x{} not created: {}",
                  field_id(), reactor_id, item_id, count,
                  item::ItemCreateErrorName(created.error()));
    return std::nullopt;
  }
  Drop drop;
  drop.item = std::move(*created);
  drop.owner_id = owner_id;
  drop.own_type = owner_id != 0 ? DropOwnType::kUser : DropOwnType::kFreeForAll;
  drop.source_id = reactor_id;
  drop.x = x;
  drop.y = y;
  drop.start_x = x;
  drop.start_y = y;
  drop.created = now;
  drop.expires = now + constants::kDropExpireTime;
  return drop_pool_.Spawn(std::move(drop), std::chrono::milliseconds::zero(),
                          user_pool_);
}

std::optional<ReactorHitResult> Field::OnReactorHit(
    const user::User& user, const ReactorHitRequest& request,
    const FieldClock::time_point now) {
  return reactor_pool_.OnHit(user, request, now, user_pool_);
}

std::optional<ReactorHitResult> Field::OnReactorClick(
    const user::User& user, const ObjectId object_id,
    const FieldClock::time_point now) {
  return reactor_pool_.OnClick(user, object_id, now, user_pool_);
}

void Field::OnDropPickUp(user::User& user, const DropPickUpRequest& request,
                         const FieldClock::time_point now) {
  using net::packets::message::DropPickUpMessageType;
  const Drop* drop = drop_pool_.Find(request.drop_id);
  const user::FieldPosition& known = user.position();
  std::optional<DropPickUpMessageType> message;
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (drop == nullptr || !drop->IsVisibleTo(user.character_id())) {
    refusal = "no such drop";
    message = DropPickUpMessageType::kUnavailable;
  } else if (!drop->CanPickUp(user.character_id(), now)) {
    refusal = "the drop belongs to another character";
    message = DropPickUpMessageType::kCannotPickUp;
  } else if (std::abs(request.x - drop->x) > constants::kDropPickUpRangeX ||
             std::abs(request.y - drop->y) > constants::kDropPickUpRangeY ||
             std::abs(known.x - drop->x) > constants::kDropPickUpRangeX ||
             std::abs(known.y - drop->y) > constants::kDropPickUpRangeY) {
    refusal = "user is not at the drop";
  } else if (drop->dropper_character_id != 0 &&
             drop->dropper_character_id != user.character_id()) {
    refusal = "picking up another character's drop is not built yet";
    message = DropPickUpMessageType::kUnavailable;
  }
  if (refusal != nullptr) {
    util::LogWarn(
        "[Field {}] Refused pickup of drop {} by character {} at ({}, {}), "
        "server position ({}, {}): {}.",
        field_id(), request.drop_id, user.character_id(), request.x, request.y,
        known.x, known.y, refusal);
    user.RefusePickUp(message);
    return;
  }
  const ObjectId id = drop->id;
  if (!drop->item.has_value()) {
    if (!user.PickUpMoney(drop->meso)) {
      user.RefusePickUp(std::nullopt);
      return;
    }
    drop_pool_.Remove(id, DropLeaveType::kPickedUpByUser, user.character_id(),
                      user_pool_);
    return;
  }
  item::ItemSlot item = *drop->item;
  if (drop->period_minutes != 0) {
    std::visit(
        [&](auto& slot) {
          slot.base.date_expire =
              util::NowUnixMillis() +
              (int64_t{drop->period_minutes} * kMillisPerMinute);
        },
        item);
  }
  std::expected<inventory::InventoryChange, inventory::InventoryError> plan =
      user.PlanPickUp(item);
  if (!plan) {
    user.RefusePickUp(DropPickUpMessageType::kInventoryFull);
    return;
  }
  drop_pool_.Remove(id, DropLeaveType::kPickedUpByUser, user.character_id(),
                    user_pool_);
  user.ApplyPickUp(*plan, item);
}

void Field::OnUserMove(user::User& user,
                       const std::span<const uint8_t> raw_path,
                       const MovePath& path) const {
  if (const MovePathElem* last = path.LastPositioned(); last != nullptr) {
    user.OnMove(user::FieldPosition{.x = last->x,
                                    .y = last->y,
                                    .foothold = last->fh,
                                    .move_action = last->move_action});
  }
  static_cast<void>(user.TakeRemoteRelay(FieldClock::now(), true));
  user_pool_.Broadcast(
      net::packets::user_pool::UserMove(user.character_id(), raw_path), &user);
}

void Field::OnMobMove(const user::User& controller,
                      const MobMoveRequest& request,
                      const bool next_attack_possible) {
  mob::Mob* mob = mob_pool_.Find(request.object_id);
  if (mob == nullptr || mob->controller() != controller.character_id() ||
      request.path == nullptr) {
    return;
  }
  controller.socket().SendPacket(net::packets::mob_pool::MobCtrlAck(
      *mob,
      net::packets::mob_pool::MobCtrlAckInfo{
          .ctrl_sn = request.ctrl_sn,
          .next_attack_possible = next_attack_possible,
          .skill_command = net::packets::mob_pool::kNoMobSkillCommand,
          .skill_level = net::packets::mob_pool::kNoMobSkillLevel,
          .forced_attack_index = net::packets::mob_pool::kNoForcedAttack}));
  if (const MovePathElem* last = request.path->LastPositioned();
      last != nullptr) {
    mob->OnMove(last->x, last->y, last->move_action,
                static_cast<int16_t>(last->fh));
  }
  user_pool_.Broadcast(
      net::packets::mob_pool::MobMove(
          request.object_id,
          net::packets::mob_pool::MobMoveInfo{
              .flags = kMobMoveRelayFlags,
              .action = request.action,
              .target_info = request.target_info,
              .multi_target = request.multi_target,
              .rand_times = request.rand_times,
              .unknown_after_path = kMobMoveRelayUnknownAfterPath},
          *request.path),
      &controller);
}

void Field::OnNpcMove(const user::User& controller,
                      const NpcMoveRequest& request) {
  npc::Npc* npc = npc_pool_.Find(request.object_id);
  if (npc == nullptr || npc->controller() != controller.character_id() ||
      (npc->moves() && request.path == nullptr)) {
    return;
  }
  const MovePath* path = npc->moves() ? request.path : nullptr;
  if (const MovePathElem* last =
          path == nullptr ? nullptr : path->LastPositioned();
      last != nullptr) {
    npc->OnMove(last->x, last->y, last->move_action,
                static_cast<int16_t>(last->fh));
  }
  const net::OutPacket packet = net::packets::npc_pool::NpcMove(
      *npc, request.action, request.chat, request.duration, path);
  user_pool_.Broadcast(packet);
}

void Field::OnUserEmotion(const user::User& user, const int32_t emotion,
                          const int32_t duration,
                          const bool by_item_option) const {
  user_pool_.Broadcast(
      net::packets::user_pool::UserEmotion(user.character_id(), emotion,
                                           duration, by_item_option),
      &user);
}

bool Field::OnUserPortalTeleport(user::User& user,
                                 const PortalTeleportRequest& request) {
  const wz::Portal* portal =
      field_template_->GetPortalByName(request.portal_name);
  const wz::Portal* target =
      portal == nullptr ? nullptr
                        : field_template_->GetPortalByName(portal->target_name);
  const user::FieldPosition& known = user.position();
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (portal == nullptr) {
    refusal = "no such portal";
  } else if (portal->target_field != field_id() || target == nullptr) {
    refusal = "portal does not lead into this field";
  } else if (request.target_position.x != target->x ||
             request.target_position.y != target->y) {
    refusal = "target position is not the target portal";
  } else if (!IsNearPortal(request.position.x, request.position.y, *portal) ||
             !IsServerPositionNearPortal(known, *portal)) {
    refusal = "user is not at the portal";
  }
  if (refusal != nullptr) {
    util::LogWarn(
        "[Field {}] Refused portal teleport of character {} through '{}' at "
        "({}, {}), server position ({}, {}): {}.",
        field_id(), user.character_id(), request.portal_name,
        request.position.x, request.position.y, known.x, known.y, refusal);
    return false;
  }
  user.OnMove(user::FieldPosition{.x = static_cast<int16_t>(target->x),
                                  .y = static_cast<int16_t>(target->y),
                                  .foothold = 0,
                                  .move_action = known.move_action});
  return true;
}

std::optional<TransferTarget> Field::OnUserTransferFieldRequest(
    const user::User& user, const TransferFieldRequest& request) const {
  const wz::Portal* portal =
      field_template_->GetPortalByName(request.portal_name);
  const wz::FieldTemplate* destination =
      portal == nullptr ? nullptr
                        : wz::FieldInfo::Get().GetField(portal->target_field);
  const user::FieldPosition& known = user.position();
  const char* refusal = nullptr;
  if (request.field_key != user.field_key()) {
    refusal = "stale field key";
  } else if (portal == nullptr) {
    refusal = "no such portal";
  } else if (portal->target_field == kNoTargetField ||
             portal->target_field == field_id()) {
    refusal = "portal does not lead to another field";
  } else if (destination == nullptr) {
    refusal = "target field does not exist";
  } else if (!IsNearPortal(request.position.x, request.position.y, *portal) ||
             !IsServerPositionNearPortal(known, *portal)) {
    refusal = "user is not at the portal";
  }
  if (refusal != nullptr) {
    util::LogWarn(
        "[Field {}] Refused transfer of character {} through '{}' at "
        "({}, {}), server position ({}, {}): {}.",
        field_id(), user.character_id(), request.portal_name,
        request.position.x, request.position.y, known.x, known.y, refusal);
    return std::nullopt;
  }
  TransferTarget target;
  target.field_id = portal->target_field;
  if (instance_ != nullptr && instance_->Contains(portal->target_field)) {
    target.instance = instance_->id();
  }
  if (const wz::Portal* arrival =
          destination->GetPortalByName(portal->target_name);
      arrival != nullptr) {
    target.portal = static_cast<uint8_t>(arrival->sn);
  } else {
    util::LogWarn(
        "[Field {}] Portal '{}' leads to missing portal '{}' of field {}, "
        "using a start point.",
        field_id(), portal->name, portal->target_name, portal->target_field);
  }
  return target;
}

}  // namespace lonems::game::field
