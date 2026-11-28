#include "game/field/encounter/hekaton/hekaton.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/constants/boss/hekaton_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/instance_lives.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_geometry.h"
#include "net/client_socket.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/field/hekaton_packet.h"
#include "net/packets/user/user_packet.h"
#include "user/quest/user_quests.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/field_skill_info.h"
#include "wz/game_data.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

namespace hekaton_packet = net::packets::hekaton;
using constants::kHekatonCore;
using constants::kHekatonField;

constexpr EncounterParamSpec kPartHpParam{
    .key = "partHp", .low = 1, .high = int64_t{1} << 53, .fallback = {}};
constexpr EncounterParamSpec kCoreHpParam{
    .key = "coreHp", .low = 1, .high = int64_t{1} << 53, .fallback = {}};
constexpr EncounterParamSpec kRewardPoolParam{
    .key = "rewardPool", .low = 0, .high = 1'000'000, .fallback = 0};
constexpr EncounterParamSpec kRewardMaxParam{
    .key = "rewardMaxPerMember", .low = 0, .high = 30'000, .fallback = 0};
constexpr EncounterParamSpec kRewardShareParam{
    .key = "rewardSharePercent", .low = 0, .high = 100, .fallback = 1};

[[nodiscard]] int64_t HpPercent(const int64_t hp, const int64_t max_hp) {
  return max_hp <= 0
             ? 0
             : std::clamp<int64_t>(hp, 0, max_hp) * util::kPercent / max_hp;
}

void BroadcastToArena(Field* field, const net::OutPacket& packet) {
  if (field != nullptr) {
    field->user_pool().Broadcast(packet);
  }
}

}  // namespace

Field* HekatonEncounter::ArenaField(const EncounterContext& context) {
  return context.instance().FindEncounterField(kHekatonField);
}

HekatonPartState* HekatonEncounter::FindPart(const ObjectId mob_id) {
  if (mob_id == 0) {
    return nullptr;
  }
  auto* const found =
      std::ranges::find(parts_, mob_id, &HekatonPartState::mob_id);
  return found == parts_.end() ? nullptr : &*found;
}

HekatonPartState* HekatonEncounter::FindPartByTemplate(
    const int32_t template_id) {
  auto* const found =
      std::ranges::find(parts_, template_id, &HekatonPartState::template_id);
  return found == parts_.end() ? nullptr : &*found;
}

HekatonRosterRow* HekatonEncounter::FindRoster(const uint32_t character_id) {
  const auto rows = std::span(roster_).first(roster_size_);
  const auto found =
      std::ranges::find(rows, character_id, &HekatonRosterRow::character_id);
  return found == rows.end() ? nullptr : &*found;
}

const wz::Portal* HekatonEncounter::RandomStartPortal(
    EncounterContext& context) {
  const Field* field = ArenaField(context);
  if (field == nullptr) {
    return nullptr;
  }
  std::array<const wz::Portal*, constants::kMaxHekatonStartPoints> points{};
  size_t count = 0;
  for (const wz::Portal& portal : field->field_template().portals()) {
    if (portal.type == wz::kStartPointPortalType && count < points.size()) {
      points[count++] = &portal;
    }
  }
  if (count == 0) {
    return nullptr;
  }
  if (context.rng() == nullptr) {
    return points[0];
  }
  return points[static_cast<size_t>(
      context.rng()->NextInt(0, static_cast<int32_t>(count) - 1))];
}

void HekatonEncounter::OnFieldCreated(Field& field) {
  field.mob_pool().set_respawn(false);
  field.field_attack_obj_pool().EnablePlaced(field.field_template(),
                                             FieldAttackObjClock::now());
}

void HekatonEncounter::OnStart(EncounterContext& context) {
  if (!ReadParam(context, kPartHpParam, part_hp_) ||
      !ReadParam(context, kCoreHpParam, core_hp_) ||
      !ReadParam(context, kRewardPoolParam, reward_pool_) ||
      !ReadParam(context, kRewardMaxParam, reward_max_per_member_) ||
      !ReadParam(context, kRewardShareParam, reward_share_percent_)) {
    context.instance().Finish(FieldInstanceEndReason::kScriptError);
    return;
  }
  const Field* field =
      context.instance().GetField(kHekatonField, context.now());
  if (field == nullptr) {
    FailStart(context, "the event does not hold 924045006");
    context.instance().Finish(FieldInstanceEndReason::kScriptError);
    return;
  }
  for (size_t i = 0; i < parts_.size(); ++i) {
    parts_[i].template_id = constants::kHekatonParts[i];
  }
  for (const wz::FieldLife& life : field->field_template().lives()) {
    if (life.type != wz::LifeType::kMob ||
        !std::ranges::contains(constants::kHekatonParts, life.id)) {
      continue;
    }
    const bool core = life.id == kHekatonCore;
    static_cast<void>(context.SpawnMob(
        kHekatonField, life.id, life.x, life.y, mob::MobAppearType::kNormal,
        core ? core_hp_ : part_hp_,
        mob::MobSpawnTraits{.move_control = mob::MobMoveControl::kAnchored,
                            .seal_on_death = !core,
                            .sealed = core,
                            .flip = life.flip}));
  }
  for (size_t row = 0; row < next_cast_.size(); ++row) {
    next_cast_[row] =
        context.now() + constants::kHekatonSkillRows[row].cooldown / 2;
  }
  next_gauge_ = context.now();
  next_ranking_ = context.now();
  for (const uint32_t id : context.instance().members()) {
    if (const user::User* user = context.instance().FindUser(id);
        user != nullptr && user->field() != nullptr) {
      OnUserEnter(context, id, user->field()->field_id());
    }
  }
  util::LogInfo("[Hekaton] instance {} started: part HP {}, core HP {}",
                context.instance_id(), part_hp_, core_hp_);
  WakeAt(context.now());
}

// CWvsContext::OnLeaveGame is the only other close of UI 174
void HekatonEncounter::OnMemberLeaving(user::User& user) {
  user.socket().SendPacket(
      net::packets::user::UserCloseUI(constants::kUniverseRankingUi));
  InstanceLives::CloseDisplay(user);
}

void HekatonEncounter::OnUserEnter(EncounterContext& context,
                                   const uint32_t character_id,
                                   const int32_t field_id) {
  const user::User* user = context.instance().FindUser(character_id);
  if (user == nullptr || field_id != kHekatonField) {
    return;
  }
  if (FindRoster(character_id) == nullptr && roster_size_ < roster_.size()) {
    HekatonRosterRow& row = roster_[roster_size_++];
    row.character_id = character_id;
    row.name = user->character_data().character_stat().character_name;
    row.world = user->character_data().world_id();
  }
  user->socket().SendPacket(
      net::packets::user::UserOpenUI(constants::kUniverseRankingUi));
  int64_t current = core_hp_;
  int64_t max_hp = core_hp_;
  if (const HekatonPartState* core = FindPartByTemplate(kHekatonCore)) {
    if (const Field* field = ArenaField(context)) {
      if (const mob::Mob* mob = field->mob_pool().Find(core->mob_id)) {
        current = mob->hp();
        max_hp = mob->max_hp();
      }
    }
  }
  if (std::holds_alternative<HekatonCoreDead>(core_)) {
    current = 0;
  }
  user->socket().SendPacket(
      hekaton_packet::UniverseBossHpInfo(current, max_hp));
  std::array<size_t, constants::kMaxHekatonRoster> order{};
  const size_t count = RankingOrder(order);
  SendRankingTo(*user, count, std::span(order).first(count));
}

void HekatonEncounter::OnMobSpawn(EncounterContext&, const mob::Mob& mob,
                                  const int32_t field_id) {
  if (field_id != kHekatonField) {
    return;
  }
  if (HekatonPartState* part = FindPartByTemplate(mob.template_id());
      part != nullptr && part->mob_id == 0) {
    part->mob_id = mob.object_id();
  }
}

int64_t HekatonEncounter::AdjustMobDamage(EncounterContext&,
                                          const mob::Mob& mob, int32_t,
                                          uint32_t, const int64_t amount,
                                          mob::MobDamageSource) {
  const HekatonPartState* part = FindPart(mob.object_id());
  if (part == nullptr) {
    return amount;
  }
  if (stage_ != HekatonStage::kFighting) {
    return 0;
  }
  if (part->template_id == kHekatonCore) {
    return std::holds_alternative<HekatonCoreOpen>(core_) ? amount : 0;
  }
  return std::holds_alternative<HekatonPartAlive>(part->phase) ? amount : 0;
}

void HekatonEncounter::OnMobDamaged(EncounterContext&, const mob::Mob& mob,
                                    int32_t,
                                    const mob::MobDamagedEvent& event) {
  const HekatonPartState* part = FindPart(mob.object_id());
  HekatonRosterRow* row = FindRoster(event.attacker);
  if (part == nullptr || row == nullptr || event.dealt <= 0) {
    return;
  }
  row->total_damage += event.dealt;
  if (part->template_id == kHekatonCore) {
    row->core_damage += event.dealt;
  }
}

void HekatonEncounter::OnMobSealed(EncounterContext& context,
                                   const mob::Mob& mob, int32_t,
                                   const uint32_t attacker) {
  HekatonPartState* part = FindPart(mob.object_id());
  if (part == nullptr || part->template_id == kHekatonCore ||
      !std::holds_alternative<HekatonPartAlive>(part->phase)) {
    return;
  }
  SealPart(context, *part);
  util::LogInfo("[Hekaton] instance {} part {} sealed by {}",
                context.instance_id(), part->template_id, attacker);
  DropDebris(context, *part);
  WakeAt(context.now());
}

void HekatonEncounter::SealPart(EncounterContext& context,
                                HekatonPartState& part) {
  part.phase = HekatonPartSealed{.revive_at = context.now() +
                                              constants::kPartReviveDelay};
  part.cast.reset();
  BroadcastToArena(ArenaField(context),
                   hekaton_packet::MobOrderSeal(part.template_id, true));
}

void HekatonEncounter::OnMobDie(EncounterContext& context, const mob::Mob& mob,
                                int32_t, const mob::MobDeathEvent&) {
  HekatonPartState* part = FindPart(mob.object_id());
  if (part == nullptr) {
    return;
  }
  part->mob_id = 0;
  part->cast.reset();
  if (part->template_id != kHekatonCore || stage_ != HekatonStage::kFighting) {
    return;
  }
  core_ = HekatonCoreDead{};
  stage_ = HekatonStage::kWon;
  WakeAt(context.now());
}

bool HekatonEncounter::AllowCallSkill(EncounterContext&, const mob::Mob& mob,
                                      int32_t, int32_t, int32_t) {
  return FindPart(mob.object_id()) == nullptr;
}

std::optional<EncounterPortalRoute> HekatonEncounter::RouteTransferRequest(
    EncounterContext& context, const uint32_t character_id,
    const int32_t field_id, const int32_t requested_field) {
  HekatonRosterRow* row = FindRoster(character_id);
  const int32_t expected =
      constants::kThrowOutFieldBase +
      static_cast<int32_t>(character_id % constants::kThrowOutFieldCount);
  if (field_id != kHekatonField || stage_ != HekatonStage::kFighting ||
      row == nullptr || requested_field != expected ||
      context.now() > row->thrown_until) {
    util::LogInfo(
        "[Hekaton] instance {} refused the transfer of {} to {}: not thrown",
        context.instance_id(), character_id, requested_field);
    return std::nullopt;
  }
  row->thrown_until = {};
  const wz::Portal* landing = RandomStartPortal(context);
  return EncounterPortalRoute{
      .field_id = kHekatonField,
      .portal = static_cast<uint8_t>(landing != nullptr ? landing->sn : 0)};
}

void HekatonEncounter::UpdateParts(EncounterContext& context) {
  Field* field = ArenaField(context);
  if (field == nullptr) {
    return;
  }
  for (HekatonPartState& part : parts_) {
    const auto* sealed = std::get_if<HekatonPartSealed>(&part.phase);
    if (sealed == nullptr || part.template_id == kHekatonCore ||
        context.now() < sealed->revive_at) {
      continue;
    }
    if (!field->UnsealMob(part.mob_id, 0)) {
      continue;
    }
    part.phase = HekatonPartAlive{};
    field->user_pool().Broadcast(
        hekaton_packet::MobOrderSeal(part.template_id, false));
    util::LogInfo("[Hekaton] instance {} part {} revived",
                  context.instance_id(), part.template_id);
  }
}

void HekatonEncounter::UpdateCore(EncounterContext& context) {
  Field* field = ArenaField(context);
  HekatonPartState* core = FindPartByTemplate(kHekatonCore);
  if (field == nullptr || core == nullptr || core->mob_id == 0) {
    return;
  }
  if (const auto* open = std::get_if<HekatonCoreOpen>(&core_)) {
    if (context.now() < open->closes_at || !field->SealMob(core->mob_id)) {
      return;
    }
    core_ = HekatonCoreShielded{};
    field->user_pool().Broadcast(
        hekaton_packet::MobOrderSeal(kHekatonCore, true));
    util::LogInfo("[Hekaton] instance {} core closed", context.instance_id());
    return;
  }
  if (!std::holds_alternative<HekatonCoreShielded>(core_)) {
    return;
  }
  const bool all_sealed = std::ranges::all_of(parts_, [](const auto& part) {
    return part.template_id == kHekatonCore ||
           std::holds_alternative<HekatonPartSealed>(part.phase);
  });
  if (!all_sealed || !field->UnsealMob(core->mob_id, 0)) {
    return;
  }
  const FieldClock::time_point closes_at =
      context.now() + constants::kCoreOpenTime;
  core_ = HekatonCoreOpen{.closes_at = closes_at};
  for (HekatonPartState& part : parts_) {
    if (auto* sealed = std::get_if<HekatonPartSealed>(&part.phase)) {
      sealed->revive_at = closes_at;
    }
  }
  field->user_pool().Broadcast(
      hekaton_packet::MobOrderSeal(kHekatonCore, false));
  util::LogInfo("[Hekaton] instance {} core open until +{} s",
                context.instance_id(), constants::kCoreOpenTime.count());
}

void HekatonEncounter::SendGauge(EncounterContext& context, const bool force) {
  Field* field = ArenaField(context);
  const HekatonPartState* core = FindPartByTemplate(kHekatonCore);
  if (field == nullptr || core == nullptr ||
      (!force && context.now() < next_gauge_)) {
    return;
  }
  next_gauge_ = context.now() + constants::kBossGaugeInterval;
  const mob::Mob* mob = field->mob_pool().Find(core->mob_id);
  const int64_t max_hp = mob != nullptr ? mob->max_hp() : core_hp_;
  const int64_t current = mob != nullptr && !mob->dead() ? mob->hp() : 0;
  const int64_t percent = HpPercent(current, max_hp);
  if (!force && percent == sent_gauge_percent_) {
    return;
  }
  sent_gauge_percent_ = percent;
  field->user_pool().Broadcast(
      hekaton_packet::UniverseBossHpInfo(current, max_hp));
}

size_t HekatonEncounter::RankingOrder(const std::span<size_t> order) const {
  const size_t count = std::min(roster_size_, order.size());
  for (size_t i = 0; i < count; ++i) {
    order[i] = i;
  }
  std::ranges::sort(order.first(count), [this](const size_t a, const size_t b) {
    if (roster_[a].total_damage != roster_[b].total_damage) {
      return roster_[a].total_damage > roster_[b].total_damage;
    }
    return a < b;
  });
  return count;
}

void HekatonEncounter::SendRankingTo(
    const user::User& user, const size_t total,
    const std::span<const size_t> order) const {
  std::array<hekaton_packet::HekatonRankingRow, constants::kMaxRankingRows>
      rows{};
  const size_t count = std::min(order.size(), rows.size());
  uint32_t my_rank = static_cast<uint32_t>(total);
  for (size_t i = 0; i < order.size(); ++i) {
    const HekatonRosterRow& row = roster_[order[i]];
    if (i < count) {
      rows[i] = {.name = row.name, .world = row.world};
    }
    if (row.character_id == user.character_id() && row.total_damage > 0) {
      my_rank = static_cast<uint32_t>(i + 1);
    }
  }
  user.socket().SendPacket(hekaton_packet::HekatonRankingInfo(
      static_cast<uint32_t>(total), my_rank, user.character_data().world_id(),
      std::span(rows).first(count)));
}

void HekatonEncounter::SendRanking(EncounterContext& context,
                                   const bool force) {
  const Field* field = ArenaField(context);
  if (field == nullptr || (!force && context.now() < next_ranking_)) {
    return;
  }
  next_ranking_ = context.now() + constants::kRankingInterval;
  std::array<size_t, constants::kMaxHekatonRoster> order{};
  const size_t count = RankingOrder(order);
  const bool same = count == sent_order_size_ &&
                    std::ranges::equal(std::span(order).first(count),
                                       std::span(sent_order_).first(count), {},
                                       [this](const size_t index) {
                                         return roster_[index].character_id;
                                       });
  if (same && !force) {
    return;
  }
  sent_order_size_ = count;
  for (size_t i = 0; i < count; ++i) {
    sent_order_[i] = roster_[order[i]].character_id;
  }
  for (const user::User* user : field->user_pool().users()) {
    SendRankingTo(*user, count, std::span(order).first(count));
  }
}

void HekatonEncounter::DropDebris(EncounterContext& context,
                                  const HekatonPartState& part) {
  Field* field = ArenaField(context);
  const mob::Mob* mob =
      field != nullptr ? field->mob_pool().Find(part.mob_id) : nullptr;
  if (mob == nullptr) {
    return;
  }
  std::array<net::packets::field::B2FootHoldBody,
             constants::kDebrisPerDestroyedPart>
      bodies;
  const auto first_offset =
      static_cast<int32_t>(-constants::kDebrisSpread *
                           (static_cast<int32_t>(bodies.size()) - 1) / 2);
  for (size_t i = 0; i < bodies.size(); ++i) {
    bodies[i] = {
        .body_type = net::packets::field::B2FootHoldBodyType::kWreckageDebris,
        .x = static_cast<int16_t>(mob->x() + first_offset +
                                  constants::kDebrisSpread *
                                      static_cast<int32_t>(i)),
        .y = static_cast<int16_t>(mob->y() - constants::kDebrisDropHeight),
        .life_seconds = constants::kDebrisLifeSeconds,
        .density = constants::kDebrisDensity,
        .friction = constants::kDebrisFriction,
        .restitution = constants::kDebrisRestitution,
        .velocity_y = constants::kDebrisVelocityY};
  }
  field->user_pool().Broadcast(
      net::packets::field::B2FootHoldCreate(kHekatonField, bodies));
  debris_until_ = std::max(
      debris_until_, context.now() +
                         std::chrono::seconds(constants::kDebrisLifeSeconds) +
                         constants::kFieldSkillHitSlack);
}

void HekatonEncounter::PayReward(EncounterContext& context) const {
  int64_t total = 0;
  for (const HekatonRosterRow& row : std::span(roster_).first(roster_size_)) {
    total += row.core_damage;
  }
  const auto eligible = [&](const HekatonRosterRow& row) {
    return row.core_damage > 0 &&
           row.core_damage * util::kPercent >= total * reward_share_percent_;
  };
  const auto rows = std::span(roster_).first(roster_size_);
  const auto eligible_count = std::ranges::count_if(rows, eligible);
  if (total <= 0 || eligible_count == 0) {
    util::LogInfo("[Hekaton] instance {} cleared with no eligible member",
                  context.instance_id());
    return;
  }
  const int64_t tokens =
      std::min(reward_max_per_member_, reward_pool_ / eligible_count);
  for (const HekatonRosterRow& row : rows) {
    if (!eligible(row) || tokens <= 0) {
      util::LogInfo(
          "[Hekaton] instance {} {} dealt {} of {} core damage: no "
          "reward",
          context.instance_id(), row.character_id, row.core_damage, total);
      continue;
    }
    user::User* user = context.instance().FindUser(row.character_id);
    if (user == nullptr) {
      user = context.instance().manager().FindChannelUser(row.character_id);
    }
    if (user == nullptr) {
      util::LogInfo(
          "[Hekaton] instance {} {} is not on the channel: its {} "
          "tokens are lost",
          context.instance_id(), row.character_id, tokens);
      continue;
    }
    const int64_t unclaimed =
        util::ParseInt64(user->character_data().GetQuestEx(
                             constants::kHekatonRewardQuestEx,
                             constants::kHekatonRewardSuccessKey))
            .value_or(0);
    user->quests().SetQuestEx(
        constants::kHekatonRewardQuestEx, constants::kHekatonRewardSuccessKey,
        std::to_string(std::min(std::max<int64_t>(unclaimed, 0) + tokens,
                                constants::kMaxHekatonUnclaimedTokens)));
    user->quests().SetQuestEx(constants::kHekatonRewardQuestEx,
                              constants::kHekatonRewardStartKey,
                              constants::kHekatonRewardUnclaimed);
    util::LogInfo(
        "[Hekaton] instance {} {} dealt {} of {} core damage: {} "
        "tokens",
        context.instance_id(), row.character_id, row.core_damage, total,
        tokens);
  }
}

void HekatonEncounter::Win(EncounterContext& context) {
  stage_ = HekatonStage::kCleared;
  for (HekatonPartState& part : parts_) {
    part.cast.reset();
  }
  Field* field = ArenaField(context);
  if (field != nullptr) {
    field->field_attack_obj_pool().DisablePlaced(field->user_pool());
  }
  for (const int32_t template_id : constants::kHekatonParts) {
    if (template_id != kHekatonCore) {
      static_cast<void>(context.RemoveMobs(kHekatonField, template_id,
                                           mob::MobLeaveType::kRemove));
    }
  }
  BroadcastToArena(field, hekaton_packet::HekatonResultPacket(
                              hekaton_packet::HekatonResult::kPlayVoice));
  SendGauge(context, true);
  SendRanking(context, true);
  if (!reward_paid_) {
    reward_paid_ = true;
    PayReward(context);
  }
  context.instance().SetTimeLimit(constants::kHekatonExitTime, context.now());
  BroadcastToArena(field, net::packets::field::Clock(static_cast<int32_t>(
                              constants::kHekatonExitTime.count())));
  util::LogInfo("[Hekaton] instance {} cleared by {} members",
                context.instance_id(), roster_size_);
  context.End(EncounterResult::kCleared);
}

void HekatonEncounter::OnUpdate(EncounterContext& context) {
  if (stage_ == HekatonStage::kCleared) {
    return;
  }
  if (stage_ == HekatonStage::kWon) {
    Win(context);
    return;
  }
  UpdateParts(context);
  UpdateCore(context);
  UpdateSkills(context);
  SendGauge(context, false);
  SendRanking(context, false);
  WakeAt(std::min({context.now() + constants::kFieldSkillScheduleTick,
                   NextSkillWake(), next_gauge_, next_ranking_}));
}

void HekatonEncounter::OnEnd(EncounterContext& context,
                             const FieldInstanceEndReason reason) {
  const bool cleared = stage_ != HekatonStage::kFighting;
  util::LogInfo("[Hekaton] instance {} ends ({}), {}", context.instance_id(),
                FieldInstanceEndReasonName(reason),
                cleared ? "cleared" : "failed");
  if (stage_ == HekatonStage::kWon) {
    PayReward(context);
  }
  stage_ = HekatonStage::kCleared;
  if (cleared) {
    context.End(EncounterResult::kCleared);
  }
}

bool LoadHekaton(const wz::GameData& data) {
  const wz::FieldTemplate* field = data.field_info().GetField(kHekatonField);
  if (field == nullptr) {
    util::LogError("[Hekaton] field {} is missing", kHekatonField);
    return false;
  }
  for (const int32_t template_id : constants::kHekatonParts) {
    const bool placed =
        std::ranges::any_of(field->lives(), [&](const wz::FieldLife& life) {
          return life.type == wz::LifeType::kMob && life.id == template_id;
        });
    if (data.mob_info().GetMobTemplate(template_id) == nullptr || !placed) {
      util::LogError("[Hekaton] part {} has no template or life row",
                     template_id);
      return false;
    }
    if (!mob::LoadMobBody(template_id)) {
      return false;
    }
  }
  return std::ranges::all_of(
      constants::kHekatonSkillRows,
      [&data](const constants::HekatonSkillRow& row) {
        if (data.field_skill_info().Find(row.skill) != nullptr) {
          return true;
        }
        util::LogError("[Hekaton] FieldSkill.img has no skill {}", row.skill);
        return false;
      });
}

LONEMS_ENCOUNTER(HekatonEncounter, constants::kHekatonField);
LONEMS_ENCOUNTER_DATA(LoadHekaton);

}  // namespace lonems::game::field
