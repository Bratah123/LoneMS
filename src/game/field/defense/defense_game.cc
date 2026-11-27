#include "game/field/defense/defense_game.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>

#include "game/constants/instance/defense_constants.h"
#include "game/constants/instance/party_quest_constants.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_instance.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/reactor_pool.h"
#include "game/item/item_use.h"
#include "game/mob/mob.h"
#include "game/stat/character_temporary_stat.h"
#include "net/packets/field/defense_packet.h"
#include "net/packets/field/field_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/user/user_remote_packet.h"
#include "net/packets/wvs_context/defense_shop_packet.h"
#include "user/quest/user_quests.h"
#include "user/stat/user_buffs.h"
#include "user/stat/user_stat.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "util/rng.h"
#include "util/time.h"
#include "wz/item_info.h"
#include "wz/mob_info.h"
#include "wz/monster_defense_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

using net::packets::user::ChatLogType;
using net::packets::wvs_context::DefenseGameResponseShopFailed;
using net::packets::wvs_context::DefenseGameResponseShopUsed;

constexpr int32_t kPyramidExpLowLevel = 70;
constexpr int32_t kPyramidExpHighLevel = 120;
constexpr double kPyramidExpLowBase = 155'250.0;
constexpr double kPyramidExpLowRate = 1.037;
constexpr double kPyramidExpHighBase = 945'000.0;
constexpr double kPyramidExpHighRate = 1.025;
// The EXP ratio's anchors, in percent x 10,000: 10 waves and a full clear
constexpr int64_t kPyramidRatioScale = 10'000;
constexpr int64_t kPyramidRatioAtHalf = 266'666;
constexpr int64_t kPyramidRatioAtClear = 1'000'000;
constexpr int64_t kPyramidRatioFullLife = 1'100'000;
constexpr int32_t kPyramidRatioHalfWaves = 10;
constexpr int32_t kDefenseIsisPermille = 1'000;
// The Eyes' Skill.wz level
constexpr int32_t kDefenseEyeSkillLevel = 1;

std::string_view DefenseMobType(const wz::MobTemplate& mob_template) {
  return mob_template.changeable_mob_type();
}

bool IsDefenseYeti(const wz::MobTemplate& mob_template) {
  return std::ranges::contains(constants::kDefenseYetiTypes,
                               DefenseMobType(mob_template));
}

bool IsDefenseMummy(const wz::MobTemplate& mob_template) {
  return std::ranges::contains(constants::kDefenseMummyTypes,
                               DefenseMobType(mob_template));
}

bool IsDefensePharaoh(const wz::MobTemplate& mob_template) {
  return IsDefenseYeti(mob_template) || IsDefenseMummy(mob_template);
}

int32_t DefenseKillPoints(const wz::MobTemplate& mob_template) {
  if (IsDefenseMummy(mob_template)) {
    return constants::kDefenseMummyPoints;
  }
  return IsDefenseYeti(mob_template) ? constants::kDefenseYetiPoints
                                     : constants::kDefenseKillPoints;
}

uint32_t DefenseWireValue(const int32_t value) {
  return static_cast<uint32_t>(std::max(value, 0));
}

}  // namespace

int64_t PyramidBaseExp(const int32_t level) {
  const double exp =
      level < kPyramidExpHighLevel
          ? kPyramidExpLowBase *
                std::pow(kPyramidExpLowRate, level - kPyramidExpLowLevel)
          : kPyramidExpHighBase *
                std::pow(kPyramidExpHighRate, level - kPyramidExpHighLevel);
  return static_cast<int64_t>(exp);
}

int64_t PyramidExpRatio(const DefenseOutcome& outcome) {
  const int32_t waves = std::max(outcome.waves_cleared, 0);
  if (waves <= kPyramidRatioHalfWaves) {
    return kPyramidRatioAtHalf * waves / kPyramidRatioHalfWaves;
  }
  if (!outcome.cleared) {
    return kPyramidRatioAtHalf +
           ((kPyramidRatioAtClear - kPyramidRatioAtHalf) *
            (waves - kPyramidRatioHalfWaves) / kPyramidRatioHalfWaves);
  }
  return outcome.life >= constants::kDefenseObeliskLife ? kPyramidRatioFullLife
                                                        : kPyramidRatioAtClear;
}

DefenseGame::DefenseGame(Field& field, const wz::MonsterDefense& schedule)
    : field_(&field), schedule_(&schedule) {}

int32_t DefenseGame::wave_count() const {
  return static_cast<int32_t>(schedule_->waves.size());
}

DefenseScore* DefenseGame::FindScore(const uint32_t character_id) {
  const auto scores = std::span(scores_).first(score_count_);
  const auto found =
      std::ranges::find(scores, character_id, &DefenseScore::character_id);
  return found != scores.end() ? &*found : nullptr;
}

DefenseScore* DefenseGame::ScoreOf(const uint32_t character_id) {
  if (DefenseScore* score = FindScore(character_id)) {
    return score;
  }
  if (score_count_ == scores_.size()) {
    return nullptr;
  }
  DefenseScore& score = scores_[score_count_++];
  score = DefenseScore{};
  score.character_id = character_id;
  return &score;
}

bool DefenseGame::IsLive(const ObjectId mob_id) const {
  return std::ranges::contains(live(), mob_id);
}

bool DefenseGame::TakeLive(const ObjectId mob_id) {
  const auto ids = std::span(live_).first(live_count_);
  const auto found = std::ranges::find(ids, mob_id);
  if (found == ids.end()) {
    return false;
  }
  *found = live_[--live_count_];
  return true;
}

bool DefenseGame::Start(const FieldClock::time_point now) {
  if (phase_ != DefensePhase::kWaiting) {
    return false;
  }
  StartBreak(constants::kDefenseFirstBreak, now);
  return true;
}

void DefenseGame::StartBreak(const FieldClock::duration length,
                             const FieldClock::time_point now) {
  phase_ = DefensePhase::kBreak;
  break_end_ = now + length;
  countdown_at_.reset();
  if (length >= constants::kDefenseCountdownLength) {
    countdown_at_ = break_end_ - constants::kDefenseCountdownLength;
  }
}

void DefenseGame::StartWave(const FieldClock::time_point now) {
  ++wave_;
  phase_ = DefensePhase::kWave;
  phase_start_ = now;
  next_sweep_ = now + constants::kDefenseLeakSweep;
  cursor_ = 0;
  const UserPool& users = field_->user_pool();
  users.Broadcast(net::packets::field::DefenseWave(DefenseWireValue(wave_)));
  users.Broadcast(net::packets::field::FieldEffectScreen(
      std::format("{}{}", constants::kDefenseWaveEffect, wave_)));
}

void DefenseGame::Update(const FieldClock::time_point now) {
  if (phase_ == DefensePhase::kBreak) {
    if (countdown_at_ && now >= *countdown_at_) {
      countdown_at_.reset();
      field_->user_pool().Broadcast(net::packets::field::FieldEffectScreen(
          constants::kDefenseCountEffect));
    }
    if (now >= break_end_) {
      StartWave(now);
    }
    return;
  }
  if (phase_ != DefensePhase::kWave) {
    return;
  }
  SpawnDue(now);
  if (now >= next_sweep_) {
    next_sweep_ = now + constants::kDefenseLeakSweep;
    SweepLeaks(now);
  }
  if (phase_ != DefensePhase::kWave) {
    return;
  }
  const std::span<const wz::MonsterDefenseSpawn> spawns =
      wz::MonsterDefenseInfo::Get().Wave(*schedule_,
                                         static_cast<size_t>(wave_ - 1));
  if (cursor_ < spawns.size() || live_count_ > 0) {
    return;
  }
  waves_cleared_ = wave_;
  if (wave_ >= wave_count()) {
    End(true, now);
    return;
  }
  const UserPool& users = field_->user_pool();
  users.Broadcast(net::packets::field::FieldEffectScreen(
      constants::kPartyQuestClearScreen));
  users.Broadcast(
      net::packets::field::FieldEffectSound(constants::kPartyQuestClearSound));
  users.Broadcast(net::packets::user::UserChatMsg(
      ChatLogType::kSystem, constants::kDefenseWaveClearText));
  StartBreak(constants::kDefenseWaveBreak, now);
}

void DefenseGame::SpawnDue(const FieldClock::time_point now) {
  const std::span<const wz::MonsterDefenseSpawn> spawns =
      wz::MonsterDefenseInfo::Get().Wave(*schedule_,
                                         static_cast<size_t>(wave_ - 1));
  const auto elapsed =
      std::chrono::duration_cast<std::chrono::milliseconds>(now - phase_start_)
          .count();
  while (cursor_ < spawns.size() && spawns[cursor_].after_ms <= elapsed &&
         live_count_ < live_.size()) {
    const wz::MonsterDefenseSpawn& spawn = spawns[cursor_];
    if (wz::MobInfo::Get().GetMobTemplate(spawn.template_id) == nullptr) {
      util::LogWarn("[Defense] field {} wave {}: mob {} does not exist",
                    field_->field_id(), wave_, spawn.template_id);
      ++cursor_;
      continue;
    }
    const wz::MonsterDefenseGenPos& position =
        schedule_->gen_pos[spawn.gen_pos];
    const std::optional<ObjectId> id =
        field_->SpawnMob(spawn.template_id, position.x, position.y);
    if (!id) {
      if (field_->mob_pool().size() >= kMaxSpawnedMobsPerField) {
        return;
      }
      util::LogWarn("[Defense] field {} wave {}: mob {} has no foothold",
                    field_->field_id(), wave_, spawn.template_id);
      ++cursor_;
      continue;
    }
    live_[live_count_++] = *id;
    ++cursor_;
  }
}

void DefenseGame::SweepLeaks(const FieldClock::time_point now) {
  std::array<ObjectId, constants::kMaxDefenseLiveMobs> ids{};
  const size_t count = live_count_;
  std::ranges::copy(live(), ids.begin());
  for (const ObjectId id : std::span(ids).first(count)) {
    if (phase_ != DefensePhase::kWave) {
      return;
    }
    const mob::Mob* mob = field_->mob_pool().Find(id);
    if (mob == nullptr || mob->dead()) {
      TakeLive(id);
      continue;
    }
    if (mob->x() <= constants::kDefenseLeakX) {
      Leak(id, now);
    }
  }
}

void DefenseGame::Leak(const ObjectId mob_id,
                       const FieldClock::time_point now) {
  const mob::Mob* mob = field_->mob_pool().Find(mob_id);
  if (mob == nullptr || !TakeLive(mob_id)) {
    return;
  }
  const int32_t damage = std::max(mob->mob_template().life_point(), 1);
  field_->RemoveMob(mob_id, mob::MobLeaveType::kRemove, now);
  SetLifeAndObelisk(std::max(life_ - damage, 0));
  if (life_ == 0) {
    End(false, now);
  }
}

void DefenseGame::SetLifeAndObelisk(const int32_t life) {
  const int32_t before = constants::ObeliskState(life_);
  life_ = life;
  field_->user_pool().Broadcast(
      net::packets::field::DefenseLife(DefenseWireValue(life_)));
  const int32_t after = constants::ObeliskState(life_);
  if (before != after &&
      !field_->SetReactorStateByName(constants::kObeliskReactorName, after)) {
    util::LogWarn("[Defense] field {}: the Obelisk refused state {}",
                  field_->field_id(), after);
  }
}

void DefenseGame::SendPoints(const DefenseScore& score) const {
  if (user::User* user = field_->user_pool().Find(score.character_id)) {
    user->socket().SendPacket(
        net::packets::field::DefensePoint(DefenseWireValue(score.points)));
  }
}

void DefenseGame::OnUserEnter(const user::User& user) {
  user.socket().SendPacket(
      net::packets::field::DefenseWave(DefenseWireValue(wave_)));
  user.socket().SendPacket(
      net::packets::field::DefenseLife(DefenseWireValue(life_)));
  const DefenseScore* score = ScoreOf(user.character_id());
  user.socket().SendPacket(net::packets::field::DefensePoint(
      score != nullptr ? DefenseWireValue(score->points) : 0));
}

void DefenseGame::OnMobDie(const ObjectId mob_id,
                           const wz::MobTemplate& mob_template,
                           const uint32_t killer) {
  if (!TakeLive(mob_id) || killer == 0) {
    return;
  }
  DefenseScore* score = ScoreOf(killer);
  if (score == nullptr) {
    return;
  }
  ++score->kills;
  score->points = util::ClampToInt32(int64_t{score->points} +
                                     DefenseKillPoints(mob_template));
  SendPoints(*score);
}

void DefenseGame::OnReactorRectInMob(const user::User& user,
                                     const ObjectId reactor_id,
                                     const ObjectId mob_id,
                                     const FieldClock::time_point now) {
  const Reactor* reactor = field_->reactor_pool().Find(reactor_id);
  if (reactor == nullptr) {
    return;
  }
  const int32_t template_id = reactor->reactor_template->template_id();
  if (template_id != constants::kObeliskReactor &&
      template_id != constants::kObeliskDummyReactor) {
    return;
  }
  if (phase_ == DefensePhase::kWave && IsLive(mob_id)) {
    const mob::Mob* mob = field_->mob_pool().Find(mob_id);
    if (mob != nullptr && mob->x() <= constants::kDefenseLeakX) {
      Leak(mob_id, now);
    }
  }
  field_->ResyncReactorClick(user, reactor_id, now);
}

void DefenseGame::OnBuy(user::User& user, const int32_t item_id,
                        const FieldClock::time_point now) {
  const auto refuse = [&user](const constants::DefenseShopFailCode code) {
    user.socket().SendPacket(DefenseGameResponseShopFailed(code));
  };
  DefenseScore* score = ScoreOf(user.character_id());
  if (score == nullptr) {
    refuse(constants::DefenseShopFailCode::kCannotPurchase);
    return;
  }
  if (now - score->last_buy < constants::kDefenseBuyInterval) {
    return;
  }
  score->last_buy = now;
  const wz::ItemTemplate* item = wz::ItemInfo::Get().GetItem(item_id);
  const bool open =
      phase_ == DefensePhase::kBreak || phase_ == DefensePhase::kWave;
  if (!open || !std::ranges::contains(constants::kDefenseShopItems, item_id) ||
      item == nullptr || item->spec_skill_id() == 0 ||
      (item_id == constants::kRaEye && live_count_ == 0)) {
    refuse(constants::DefenseShopFailCode::kCannotPurchase);
    return;
  }
  const int32_t cost = std::max(item->point_cost(), 0);
  if (score->points < cost) {
    refuse(constants::DefenseShopFailCode::kNotEnoughPoints);
    return;
  }
  if (item_id == constants::kAnubisEye &&
      user.buffs().temporary_stats().IsSet(
          stat::CharacterTemporaryStat::kPyramidBonusDamageBuff)) {
    refuse(constants::DefenseShopFailCode::kAlreadyPossess);
    return;
  }
  score->points -= cost;
  SendPoints(*score);
  user.socket().SendPacket(DefenseGameResponseShopUsed(item_id));
  util::LogInfo("[Defense] field {}: {} bought {} for {} points",
                field_->field_id(), user.character_id(), item_id, cost);
  ApplyEye(user, item_id, item->spec_skill_id(), now);
}

bool DefenseGame::RollBossEye() const {
  util::Rng* rng = field_->rng();
  return rng != nullptr &&
         rng->NextInt(1, util::kPercent32) <= constants::kDefenseBossEyeChance;
}

void DefenseGame::ApplyEye(user::User& user, const int32_t item_id,
                           const int32_t skill_id,
                           const FieldClock::time_point now) {
  const wz::SkillEntry* skill = wz::SkillInfo::Get().GetSkill(skill_id);
  const wz::SkillLevelData level =
      skill != nullptr ? skill->GetLevelData(kDefenseEyeSkillLevel)
                       : wz::SkillLevelData{};
  if (!level.valid()) {
    util::LogWarn("[Defense] Eye {} has no skill {} level data", item_id,
                  skill_id);
    return;
  }
  if (item_id == constants::kRaEye) {
    ApplyRaEye(user, skill_id, now);
    return;
  }
  const auto seconds = std::chrono::seconds(std::max(level.time(), 1));
  if (item_id == constants::kAnubisEye) {
    item::ItemBuffEffect effect;
    effect.duration_ms = static_cast<int32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(seconds).count());
    effect.stats[0] = {
        .stat = stat::CharacterTemporaryStat::kPyramidBonusDamageBuff,
        .value = level.damage()};
    effect.count = 1;
    user.buffs().ApplyItemBuff(effect, item_id, now);
    return;
  }
  std::array<ObjectId, constants::kMaxDefenseLiveMobs> ids{};
  const size_t count = live_count_;
  std::ranges::copy(live(), ids.begin());
  for (const ObjectId id : std::span(ids).first(count)) {
    const mob::Mob* mob = field_->mob_pool().Find(id);
    if (mob == nullptr || mob->dead()) {
      continue;
    }
    if (item_id == constants::kIsisEye) {
      const int32_t interval =
          std::max(level.dot_interval(), 1) * util::kMillisPerSecond32;
      const int32_t duration =
          std::max(level.dot_time(), 1) * util::kMillisPerSecond32;
      const int64_t per_tick =
          mob->max_hp() * constants::kDefenseIsisBaseHpPermille /
          kDefenseIsisPermille * level.dot() / util::kPercent;
      std::ignore = field_->SetMobBurned(
          id,
          mob::BurnedInfo{
              .character_id = user.character_id(),
              .skill_id = skill_id,
              .damage = util::ClampToInt32(std::max<int64_t>(per_tick, 1)),
              .interval = interval,
              .end = now + std::chrono::milliseconds(duration),
              .dot_animation = interval + duration,
              .dot_count = duration / interval},
          now);
      continue;
    }
    if (IsDefensePharaoh(mob->mob_template()) && !RollBossEye()) {
      continue;
    }
    const mob::MobTemporaryStatEntry entry{
        .stat = item_id == constants::kHorusEye ? mob::MobStatFlag::kSpeed
                                                : mob::MobStatFlag::kStun,
        .value = item_id == constants::kHorusEye
                     ? level.x()
                     : constants::kDefenseStunOption,
        .reason = skill_id,
        .expire = now + seconds};
    std::ignore = field_->SetMobTemporaryStat(id, std::span(&entry, 1), now);
  }
}

void DefenseGame::ApplyRaEye(user::User& user, const int32_t skill_id,
                             const FieldClock::time_point now) {
  struct Target {
    ObjectId id = 0;
    int16_t x = 0;
    bool pharaoh = false;
  };
  std::array<Target, constants::kMaxDefenseLiveMobs> targets{};
  size_t count = 0;
  for (const ObjectId id : live()) {
    const mob::Mob* mob = field_->mob_pool().Find(id);
    if (mob != nullptr && !mob->dead()) {
      targets[count++] = {.id = id,
                          .x = mob->x(),
                          .pharaoh = IsDefensePharaoh(mob->mob_template())};
    }
  }
  const auto nearest = std::span(targets).first(count);
  std::ranges::sort(nearest, {}, &Target::x);
  std::array<net::packets::user_remote::PyramidLethalHit,
             constants::kDefenseRaTargets>
      hits{};
  std::array<bool, constants::kDefenseRaTargets> kills{};
  size_t hit_count = 0;
  for (const Target& target :
       nearest.first(std::min(count, constants::kDefenseRaTargets))) {
    const mob::Mob* mob = field_->mob_pool().Find(target.id);
    if (mob == nullptr || (target.pharaoh && !RollBossEye())) {
      continue;
    }
    const int64_t damage = target.pharaoh
                               ? mob->max_hp() *
                                     constants::kDefenseRaBossDamagePercent /
                                     util::kPercent
                               : mob->hp();
    kills[hit_count] = !target.pharaoh;
    hits[hit_count++] = {
        .mob_id = target.id,
        .damage = util::ClampToInt32(std::max<int64_t>(damage, 1))};
  }
  if (hit_count == 0) {
    return;
  }
  // Sent first, so the client plays the hits on mobs it still has
  field_->user_pool().Broadcast(net::packets::user_remote::PyramidLethalAttack(
      user.character_id(), std::span(hits).first(hit_count)));
  for (size_t index = 0; index < hit_count; ++index) {
    if (kills[index]) {
      field_->KillMob(user, hits[index].mob_id, now);
      continue;
    }
    std::ignore = field_->DamageMob(
        hits[index].mob_id,
        MobDamageRequest{.attacker = user.character_id(),
                         .amount = hits[index].damage,
                         .source = mob::MobDamageSource::kInstantKill},
        now);
  }
  util::LogInfo("[Defense] field {}: Ra {} by {} hit {} mobs",
                field_->field_id(), skill_id, user.character_id(), hit_count);
}

void DefenseGame::End(const bool cleared, const FieldClock::time_point now) {
  if (phase_ == DefensePhase::kResult) {
    return;
  }
  phase_ = DefensePhase::kResult;
  const DefenseOutcome outcome{
      .cleared = cleared, .waves_cleared = waves_cleared_, .life = life_};
  outcome_ = outcome;
  std::array<ObjectId, constants::kMaxDefenseLiveMobs> ids{};
  const size_t count = live_count_;
  std::ranges::copy(live(), ids.begin());
  live_count_ = 0;
  for (const ObjectId id : std::span(ids).first(count)) {
    field_->RemoveMob(id, mob::MobLeaveType::kRemove, now);
  }
  RewardMembers(outcome);
  util::LogInfo("[Defense] field {}: {} after {} waves with {} life",
                field_->field_id(), cleared ? "cleared" : "failed",
                outcome.waves_cleared, outcome.life);
  if (FieldInstance* instance = field_->instance()) {
    instance->OnDefenseEnded({.field_id = field_->field_id(),
                              .cleared = cleared,
                              .waves_cleared = outcome.waves_cleared,
                              .life = outcome.life});
  }
}

void DefenseGame::RewardMembers(const DefenseOutcome& outcome) {
  const int64_t ratio = PyramidExpRatio(outcome);
  const std::string waves = std::to_string(outcome.waves_cleared);
  const std::string life = std::to_string(outcome.life);
  for (user::User* user : field_->user_pool().users()) {
    const int32_t level = user->character_data().character_stat().level;
    const int64_t exp =
        PyramidBaseExp(level) * ratio / (util::kPercent * kPyramidRatioScale);
    if (exp > 0) {
      static_cast<void>(user->stat().IncExp(exp, true));
    }
    const DefenseScore* score = FindScore(user->character_id());
    user->socket().SendPacket(net::packets::field::DefenseResult(
        {.cleared = outcome.cleared,
         .waves_cleared = DefenseWireValue(outcome.waves_cleared),
         .life = DefenseWireValue(outcome.life),
         .kills = score != nullptr ? DefenseWireValue(score->kills) : 0,
         .exp = static_cast<uint32_t>(std::clamp<int64_t>(
             exp, 0, std::numeric_limits<uint32_t>::max()))}));
    user->quests().SetQuestEx(constants::kDefenseResultQuest, "wave", waves);
    user->quests().SetQuestEx(constants::kDefenseLifeQuest, "life", life);
  }
}

bool DefenseGame::SetWave(const int32_t wave,
                          const FieldClock::time_point now) {
  if (phase_ == DefensePhase::kWaiting || phase_ == DefensePhase::kResult ||
      wave < 1 || wave > wave_count()) {
    return false;
  }
  std::array<ObjectId, constants::kMaxDefenseLiveMobs> ids{};
  const size_t count = live_count_;
  std::ranges::copy(live(), ids.begin());
  live_count_ = 0;
  for (const ObjectId id : std::span(ids).first(count)) {
    field_->RemoveMob(id, mob::MobLeaveType::kRemove, now);
  }
  wave_ = wave - 1;
  waves_cleared_ = wave - 1;
  StartBreak(FieldClock::duration::zero(), now);
  return true;
}

bool DefenseGame::SetLife(const int32_t life,
                          const FieldClock::time_point now) {
  if (phase_ == DefensePhase::kResult || life < 0 ||
      life > constants::kDefenseObeliskLife) {
    return false;
  }
  SetLifeAndObelisk(life);
  if (life_ == 0) {
    End(false, now);
  }
  return true;
}

bool DefenseGame::SetPoints(const user::User& user, const int32_t points) {
  DefenseScore* score = ScoreOf(user.character_id());
  if (score == nullptr || points < 0) {
    return false;
  }
  score->points = points;
  SendPoints(*score);
  return true;
}

}  // namespace lonems::game::field
