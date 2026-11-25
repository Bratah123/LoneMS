#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

#include "game/constants/item/reward_constants.h"
#include "game/constants/mob/elite_mob_constants.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/field_pools.h"
#include "game/field/pool/drop_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/item/item.h"
#include "game/mob/elite_mob/elite_mob.h"
#include "game/mob/elite_mob/elite_stage.h"
#include "game/mob/mob.h"
#include "game/mob/seperate_soul.h"
#include "net/packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "script/script_engine.h"
#include "user/script/user_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/field_info.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

// OnEliteState 0x7A8EB4 a2: zero plays the warning or the bonus animation
constexpr bool kEliteStateSkipPopup = true;
constexpr bool kEliteStateShowPopup = false;
// OnWeatherEffectNotice 0x1687C8A: nonzero creates a missing status bar first
constexpr bool kWeatherNoticeForceStatusBar = true;

struct SkyBounds {
  int32_t left = 0;
  int32_t right = 0;
  int32_t top = 0;
};

// The field's VR box, else the span of its footholds
SkyBounds SkyBoundsOf(const wz::FieldTemplate& field) {
  if (field.vr_left() < field.vr_right() &&
      field.vr_top() < field.vr_bottom()) {
    return {.left = field.vr_left(),
            .right = field.vr_right(),
            .top = field.vr_top()};
  }
  SkyBounds bounds{.left = std::numeric_limits<int32_t>::max(),
                   .right = std::numeric_limits<int32_t>::min(),
                   .top = std::numeric_limits<int32_t>::max()};
  for (const wz::StaticFoothold& foothold : field.footholds()) {
    bounds.left =
        std::min({bounds.left, int32_t{foothold.x1}, int32_t{foothold.x2}});
    bounds.right =
        std::max({bounds.right, int32_t{foothold.x1}, int32_t{foothold.x2}});
    bounds.top =
        std::min({bounds.top, int32_t{foothold.y1}, int32_t{foothold.y2}});
  }
  if (bounds.left > bounds.right) {
    return {};
  }
  return bounds;
}

int32_t PickBonusStageItem(util::Rng& rng) {
  int32_t total = 0;
  for (const constants::BonusStageItem& item : constants::kBonusStageItems) {
    total += item.weight;
  }
  int32_t roll = rng.NextInt(0, total - 1);
  for (const constants::BonusStageItem& item : constants::kBonusStageItems) {
    if (roll < item.weight) {
      return item.item_id;
    }
    roll -= item.weight;
  }
  return constants::kBonusStageItems.front().item_id;
}

net::OutPacket EliteStageOf(const mob::EliteStage stage,
                            const bool skip_popup) {
  return net::packets::field::EliteState(stage, skip_popup,
                                         stage == mob::EliteStage::kBonus
                                             ? constants::kEliteBonusStageBgm
                                             : constants::kEliteBossBgm,
                                         constants::kEliteBonusStageBack);
}

bool IsNear(const int32_t x, const int32_t y, const Drop& drop) {
  return std::abs(x - drop.start_x) <= constants::kSkyDropSwayX &&
         y >= drop.start_y - constants::kSkyDropSlackY;
}

}  // namespace

void Field::InitEliteState() {
  bool enabled = mob::EliteMobsEnabled() && instance_ == nullptr &&
                 field_template_->town() == 0 &&
                 field_template_->field_type() == constants::kEliteMobFieldType;
  bool qualifying = false;
  for (const MobGen& gen : pools_->mob_pool.gens()) {
    const wz::MobTemplate* mob =
        gen.life != nullptr ? wz::MobInfo::Get().GetMobTemplate(gen.life->id)
                            : nullptr;
    if (mob == nullptr) {
      continue;
    }
    if (mob::IsBossTemplate(*mob)) {
      enabled = false;
      break;
    }
    qualifying = qualifying || (mob->level() >= constants::kEliteMobMinLevel &&
                                mob->exp() > 0);
  }
  pools_->elite_state.set_enabled(enabled && qualifying);
}

bool Field::has_elite_activity() const {
  const mob::EliteStage stage = pools_->elite_state.stage();
  return stage == mob::EliteStage::kSpecialEliteSummon ||
         stage == mob::EliteStage::kBonus;
}

size_t Field::CountLiveElites() const {
  return static_cast<size_t>(
      std::ranges::count_if(pools_->mob_pool.mobs(), [](const mob::Mob& mob) {
        return mob.elite_type() == mob::EliteType::kReinforce && !mob.dead() &&
               !mob::IsSeperateSoulDummy(mob);
      }));
}

void Field::OnEliteMobDead(const DeadMob& mob,
                           const FieldClock::time_point now) {
  if (const auto* fight =
          std::get_if<mob::EliteBossFight>(&pools_->elite_state.phase());
      fight != nullptr && fight->boss_id == mob.object_id) {
    if (channel_->elite_boss_board != nullptr) {
      channel_->elite_boss_board->Remove(field_id(), true);
    }
    const bool bonus =
        channel_->rng != nullptr
            ? channel_->rng->NextInt(0, util::kPercent32 - 1) <
                  constants::kEliteBonusStageChance
            : constants::kEliteBonusStageChance >= util::kPercent32;
    util::LogInfo("[Elite] Field {}: elite boss {} killed, bonus stage {}.",
                  field_id(), mob.mob_template->template_id(),
                  bonus ? "opens" : "skipped");
    if (bonus) {
      StartEliteBonusStage(now);
    } else {
      pools_->elite_state.Reset();
      BroadcastEliteStage();
    }
    return;
  }
  if (mob.elite_type == mob::EliteType::kReinforce) {
    const mob::EliteKillResult result =
        pools_->elite_state.OnEliteKilled(mob::PendingEliteBoss{
            .base_template_id = mob.mob_template->template_id(),
            .spawn = {.x = mob.x, .y = mob.y, .foothold = mob.foothold}});
    switch (result) {
      case mob::EliteKillResult::kUncounted:
        break;
      case mob::EliteKillResult::kNotice:
      case mob::EliteKillResult::kNearNotice:
        user_pool_.Broadcast(net::packets::wvs_context::WeatherEffectNotice(
            result == mob::EliteKillResult::kNearNotice
                ? constants::kDarkEnergyNearNotice
                : constants::kDarkEnergyNotice,
            constants::kDarkEnergyNoticeType,
            constants::kDarkEnergyNoticeDuration,
            kWeatherNoticeForceStatusBar));
        break;
      case mob::EliteKillResult::kSummonBoss:
        util::LogInfo("[Elite] Field {}: the dark energy summons the boss.",
                      field_id());
        break;
    }
    return;
  }
  util::Rng* rng = channel_->rng;
  const wz::MobTemplate& dead = *mob.mob_template;
  if (!pools_->elite_state.enabled() || rng == nullptr ||
      mob.elite_type != mob::EliteType::kNone ||
      mob.gen_index >= pools_->mob_pool.gens().size() ||
      mob::IsBossTemplate(dead) ||
      dead.level() < constants::kEliteMobMinLevel || dead.exp() <= 0 ||
      rng->NextInt(0, constants::kEliteMobSpawnChanceRange - 1) >=
          constants::kEliteMobSpawnChance ||
      !pools_->elite_state.CanQueueElite(now, CountLiveElites())) {
    return;
  }
  const std::optional<mob::EliteRoll> roll = mob::RollElite(*rng, std::nullopt);
  if (!roll) {
    return;
  }
  static_cast<void>(pools_->elite_state.QueueElite(
      mob::PendingEliteSpawn{
          .template_id = dead.template_id(),
          .spawn = {.x = mob.x, .y = mob.y, .foothold = mob.foothold},
          .roll = *roll},
      now));
}

void Field::UpdateElite(const FieldClock::time_point now) {
  SpawnPendingElites();
  if (const auto* calm =
          std::get_if<mob::EliteCalm>(&pools_->elite_state.phase())) {
    if (calm->pending_boss) {
      SpawnPendingEliteBoss(now);
    }
    return;
  }
  if (const auto* fight =
          std::get_if<mob::EliteBossFight>(&pools_->elite_state.phase())) {
    if (pools_->mob_pool.Find(fight->boss_id) == nullptr ||
        now >= fight->deadline) {
      util::LogInfo("[Elite] Field {}: the elite boss left.", field_id());
      EndEliteStage(now);
    }
    return;
  }
  UpdateEliteBonusStage(now);
}

void Field::SpawnPendingElites() {
  for (const mob::PendingEliteSpawn& pending :
       pools_->elite_state.pending_elites()) {
    const wz::MobTemplate* base =
        pools_->mob_pool.ChannelTemplateOf(pending.template_id);
    if (base == nullptr || pools_->mob_pool.size() >= kMaxSpawnedMobsPerField) {
      util::LogInfo("[Elite] Field {}: no room for an elite of mob {}.",
                    field_id(), pending.template_id);
      continue;
    }
    const std::shared_ptr<const wz::MobTemplate> stat =
        mob::MakeEliteMobTemplate(*base, pending.roll);
    mob::Mob elite(*stat, pending.spawn, kNoMobGen);
    elite.SetOwnedTemplate(stat);
    const std::array<int32_t, constants::kEliteMobSkillCount> ids =
        pending.roll.skill_ids();
    elite.SetElite(pending.roll.grade,
                   std::span(ids).first(pending.roll.skill_count),
                   mob::EliteType::kReinforce);
    const ObjectId id = pools_->mob_pool.SpawnPrepared(
        std::move(elite), mob::MobAppearType::kRegen, user_pool_);
    util::LogInfo(
        "[Elite] Field {}: elite {} of mob {}, grade {}, skills {} {}, HP {}.",
        field_id(), id, pending.template_id, pending.roll.grade, ids[0],
        pending.roll.skill_count > 1 ? ids[1] : 0, mob::TemplateMaxHp(*stat));
  }
  pools_->elite_state.ClearPendingElites();
}

void Field::SpawnPendingEliteBoss(const FieldClock::time_point now) {
  auto& calm = std::get<mob::EliteCalm>(pools_->elite_state.mutable_phase());
  if (!calm.pending_boss ||
      pools_->mob_pool.size() >= kMaxSpawnedMobsPerField) {
    return;
  }
  const mob::PendingEliteBoss pending = *calm.pending_boss;
  const size_t pick =
      channel_->rng != nullptr
          ? static_cast<size_t>(channel_->rng->NextInt(
                0, static_cast<int32_t>(constants::kEliteBossTemplates.size()) -
                       1))
          : 0;
  const int32_t boss_id = constants::kEliteBossTemplates[pick];
  const wz::MobTemplate* boss = wz::MobInfo::Get().GetMobTemplate(boss_id);
  const wz::MobTemplate* base =
      pools_->mob_pool.ChannelTemplateOf(pending.base_template_id);
  if (boss == nullptr || base == nullptr) {
    util::LogWarn("[Elite] Field {}: no boss {} or base mob {}.", field_id(),
                  boss_id, pending.base_template_id);
    calm.pending_boss.reset();
    return;
  }
  const std::shared_ptr<const wz::MobTemplate> stat =
      mob::MakeEliteBossTemplate(*boss, *base);
  mob::Mob mob(*stat, pending.spawn, kNoMobGen);
  mob.SetOwnedTemplate(stat);
  mob.SetElite(constants::kEliteBossGrade, {}, mob::EliteType::kSpecial);
  const ObjectId id = pools_->mob_pool.SpawnPrepared(
      std::move(mob), mob::MobAppearType::kRegen, user_pool_);
  if (id == 0) {
    return;
  }
  const FieldClock::time_point deadline = now + constants::kEliteBossLifetime;
  pools_->elite_state.set_phase(
      mob::EliteBossFight{.boss_id = id, .deadline = deadline});
  BroadcastEliteStage();
  util::LogInfo("[Elite] Field {}: elite boss {} ({}) spawned, HP {}.",
                field_id(), id, boss_id, mob::TemplateMaxHp(*stat));
  if (channel_->elite_boss_board != nullptr &&
      !channel_->elite_boss_board->Add(field_id(), boss_id, deadline, now)) {
    util::LogWarn("[Elite] Field {}: the channel's boss board is full.",
                  field_id());
  }
}

void Field::UpdateEliteBonusStage(const FieldClock::time_point now) {
  auto* bonus =
      std::get_if<mob::EliteBonusStage>(&pools_->elite_state.mutable_phase());
  if (bonus == nullptr) {
    return;
  }
  if (now >= bonus->end) {
    util::LogInfo("[Elite] Field {}: the bonus stage ended.", field_id());
    EndEliteStage(now);
    return;
  }
  if (now < bonus->next_wave || user_pool_.empty()) {
    return;
  }
  bonus->next_wave = now + constants::kSkyDropInterval;
  for (int32_t drop = 0; drop < constants::kSkyDropsPerWave; ++drop) {
    if (pools_->drop_pool.CountFlowing() >= constants::kMaxBonusStageDrops ||
        pools_->drop_pool.size() >= constants::kMaxDropsPerField) {
      return;
    }
    SpawnSkyDrop(now);
  }
}

void Field::SpawnSkyDrop(const FieldClock::time_point now) {
  util::Rng* rng = channel_->rng;
  if (rng == nullptr) {
    return;
  }
  const int32_t item_id = PickBonusStageItem(*rng);
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  if (item == nullptr) {
    return;
  }
  auto created = item::CreateItem(
      *item,
      item::ItemGrant{
          .item_id = item_id, .count = 1, .source = item::ItemSource::kMobDrop},
      util::NowUnixMillis(), *rng);
  if (!created) {
    return;
  }
  const SkyBounds bounds = SkyBoundsOf(*field_template_);
  const int32_t left = bounds.left + constants::kSkyDropEdgeMargin;
  const int32_t right =
      std::max(left, bounds.right - constants::kSkyDropEdgeMargin);
  const int16_t x = util::ClampToInt16(rng->NextInt(left, right));
  const int16_t y =
      util::ClampToInt16(bounds.top - constants::kSkyDropStartAbove);
  Drop drop;
  drop.item = std::move(*created);
  drop.own_type = DropOwnType::kFreeForAll;
  drop.source_id = kNoDropSource;
  drop.pet_may_pick_up = false;
  drop.x = x;
  drop.y = y;
  drop.start_x = x;
  drop.start_y = y;
  drop.created = now;
  drop.expires = now + constants::kSkyDropLifetime;
  drop.motion = DropMotionType::kBonusFlow;
  drop.speed = constants::kSkyDropSpeed;
  drop.rand = constants::kSkyDropRand;
  drop.collision_pickup = true;
  static_cast<void>(pools_->drop_pool.Spawn(std::move(drop), now, user_pool_));
}

const char* Field::CheckFlowingPickUp(const user::User& user, const Drop& drop,
                                      const DropPickUpRequest& request,
                                      const FieldClock::time_point now) const {
  if (!drop.collision_pickup) {
    return "the drop takes no touch";
  }
  if (now < drop.created + constants::kSkyDropAppearTime) {
    return "the drop has not appeared yet";
  }
  if (now >= drop.expires) {
    return "the drop has fallen away";
  }
  if (!drop.CanPickUp(user.character_id(), now)) {
    return "the drop belongs to another character";
  }
  // RunItemScript starts nothing while a conversation is open
  if (const auto& conversation = user.conversation().handle();
      conversation && channel_->script_engine != nullptr &&
      channel_->script_engine->IsOpen(*conversation)) {
    return "a script conversation is open";
  }
  const user::FieldPosition& known = user.position();
  if (!IsNear(request.x, request.y, drop) || !IsNear(known.x, known.y, drop)) {
    return "user is not under the drop";
  }
  return nullptr;
}

void Field::BroadcastEliteStage() const {
  user_pool_.Broadcast(
      EliteStageOf(pools_->elite_state.stage(), kEliteStateShowPopup));
}

void Field::SendEliteStage(const user::User& user) const {
  const mob::EliteStage stage = pools_->elite_state.stage();
  if (stage == mob::EliteStage::kSpecialEliteSummon ||
      stage == mob::EliteStage::kBonus) {
    user.socket().SendPacket(EliteStageOf(stage, kEliteStateSkipPopup));
  }
}

bool Field::QueueElite(const int32_t template_id, const int32_t x,
                       const int32_t y, const std::optional<int32_t> grade,
                       const FieldClock::time_point now) {
  const std::optional<FootholdPoint> floor =
      GetFootholdUnderneath(*field_template_, x, y);
  if (wz::MobInfo::Get().GetMobTemplate(template_id) == nullptr || !floor ||
      channel_->rng == nullptr || !std::in_range<int16_t>(x)) {
    return false;
  }
  const std::optional<mob::EliteRoll> roll =
      mob::RollElite(*channel_->rng, grade);
  return roll &&
         pools_->elite_state.QueueElite(
             mob::PendingEliteSpawn{
                 .template_id = template_id,
                 .spawn = {.x = static_cast<int16_t>(x),
                           .y = util::ClampToInt16(floor->y),
                           .foothold = util::ClampToInt16(floor->foothold)},
                 .roll = *roll},
             now);
}

bool Field::QueueEliteBoss(const int32_t base_template_id, const int32_t x,
                           const int32_t y) {
  auto* calm =
      std::get_if<mob::EliteCalm>(&pools_->elite_state.mutable_phase());
  const std::optional<FootholdPoint> floor =
      GetFootholdUnderneath(*field_template_, x, y);
  if (calm == nullptr || !floor || !std::in_range<int16_t>(x) ||
      wz::MobInfo::Get().GetMobTemplate(base_template_id) == nullptr) {
    return false;
  }
  calm->pending_boss = mob::PendingEliteBoss{
      .base_template_id = base_template_id,
      .spawn = {.x = static_cast<int16_t>(x),
                .y = util::ClampToInt16(floor->y),
                .foothold = util::ClampToInt16(floor->foothold)}};
  return true;
}

void Field::StartEliteBonusStage(const FieldClock::time_point now) {
  if (const auto* fight =
          std::get_if<mob::EliteBossFight>(&pools_->elite_state.phase())) {
    const ObjectId boss = fight->boss_id;
    if (pools_->mob_pool.Find(boss) != nullptr) {
      pools_->mob_pool.Remove(boss, mob::MobLeaveType::kRemove, now,
                              user_pool_);
    }
    if (channel_->elite_boss_board != nullptr) {
      channel_->elite_boss_board->Remove(field_id(), true);
    }
  }
  const FieldClock::time_point start =
      now + constants::kEliteBonusStageStartDelay;
  pools_->elite_state.set_phase(
      mob::EliteBonusStage{.start = start,
                           .end = start + constants::kEliteBonusStageDuration,
                           .next_wave = start});
  BroadcastEliteStage();
}

void Field::EndEliteStage(const FieldClock::time_point now) {
  if (const auto* fight =
          std::get_if<mob::EliteBossFight>(&pools_->elite_state.phase())) {
    const ObjectId boss = fight->boss_id;
    if (pools_->mob_pool.Find(boss) != nullptr) {
      pools_->mob_pool.Remove(boss, mob::MobLeaveType::kRemove, now,
                              user_pool_);
    }
    if (channel_->elite_boss_board != nullptr) {
      // A boss leaving early takes its icon with it, else it expires there
      channel_->elite_boss_board->Remove(field_id(), now < fight->deadline);
    }
  }
  const bool shown = has_elite_activity();
  static_cast<void>(pools_->drop_pool.RemoveFlowing(user_pool_));
  pools_->elite_state.Reset();
  if (shown) {
    BroadcastEliteStage();
  }
}

}  // namespace lonems::game::field
