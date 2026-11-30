#include "game/field/voyage/voyage.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/commerce/commerce.h"
#include "game/constants/instance/commerce_constants.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/field_manager.h"
#include "game/field/field_state.h"
#include "game/field/instance_lives.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/voyage/voyage_data.h"
#include "game/mob/changeable_mob.h"
#include "game/mob/mob.h"
#include "game/skill/skill_id.h"
#include "net/packet.h"
#include "net/packets/field/voyage_packet.h"
#include "net/packets/wvs_context/commerce_packet.h"
#include "user/social/user_party.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "util/time.h"
#include "world/party/party.h"
#include "wz/commerce_info.h"

namespace lonems::game::field {

namespace {

namespace voyage_packets = net::packets::field;
using net::packets::wvs_context::ActionBarResult;
using net::packets::wvs_context::ActionBarResultType;

constexpr std::string_view kVoyageRunName = "voyage";
constexpr std::string_view kVoyageStepTimer = "step";
constexpr std::string_view kVoyageStreamTimer = "stream";
constexpr std::string_view kVoyageRankTimer = "rank";
constexpr std::string_view kVoyageReadyTimer = "ready";
// The clock starts without CP 808 ready when the client never sends one
constexpr std::chrono::seconds kVoyageReadyGrace{15};
// The instance outlives the nominal route by this much before it fails
constexpr std::chrono::minutes kVoyageOverrun{5};
// How long the result window stays before the deck closes
constexpr std::chrono::seconds kVoyageResultStay{60};

enum class VoyageKind : uint8_t {
  kSolo,
  kMerchantUnion,
};

enum class VoyagePhase : uint8_t {
  kBoarding,
  kSailing,
  kWave,
  kCompleted,
  kFailed,
};

struct VoyageParticipant {
  uint32_t character_id = 0;
  std::string name;
  int32_t action_bar = 0;
  int64_t damage = 0;
  // Its outcome is recorded, so leaving or closing settles nothing more
  bool settled = false;
};

using VoyageRoster =
    std::array<VoyageParticipant, constants::kMerchantUnionMembers>;

int64_t VoyageMillis(const FieldClock::duration duration) {
  return std::chrono::duration_cast<std::chrono::milliseconds>(duration)
      .count();
}

uint32_t VoyageWireMillis(const FieldClock::duration duration) {
  return static_cast<uint32_t>(std::clamp<int64_t>(
      VoyageMillis(duration), 0, std::numeric_limits<uint32_t>::max()));
}

class VoyageRun final : public FieldInstanceOwner {
 public:
  VoyageRun(const VoyageKind kind, const VoyageData& data,
            const VoyageRouteData* solo_route,
            const SoloVoyageDeparture& departure, const int32_t sea_field,
            VoyageRoster roster, const size_t roster_size,
            const int32_t scale_level)
      : kind_(kind),
        data_(&data),
        route_(solo_route),
        departure_(departure),
        sea_field_(sea_field),
        participants_(std::move(roster)),
        participant_count_(roster_size),
        scaler_(scale_level, mob::BuffedRowModifiers()) {}

  [[nodiscard]] VoyageKind kind() const { return kind_; }
  [[nodiscard]] VoyagePhase phase() const { return phase_; }
  [[nodiscard]] bool terminal() const {
    return phase_ == VoyagePhase::kCompleted || phase_ == VoyagePhase::kFailed;
  }
  [[nodiscard]] const SoloVoyageDeparture& departure() const {
    return departure_;
  }
  [[nodiscard]] mob::ChangeableMobScaler& scaler() { return scaler_; }
  void set_boarded() { boarded_ = true; }

  VoyageParticipant* Participant(const uint32_t character_id) {
    const std::span<VoyageParticipant> list = participants();
    const auto found =
        std::ranges::find(list, character_id, &VoyageParticipant::character_id);
    return found == list.end() ? nullptr : &*found;
  }

  void OnStart(FieldInstance& instance) override {
    util::Rng* rng = instance.rng();
    if (kind_ == VoyageKind::kMerchantUnion) {
      const std::span<const VoyageRouteData> routes =
          data_->merchant_union_routes();
      const auto pick = rng != nullptr
                            ? static_cast<size_t>(rng->NextInt(
                                  0, static_cast<int32_t>(routes.size()) - 1))
                            : 0;
      route_ = &routes[pick];
      std::array<int32_t, constants::kMerchantUnionMembers> bars =
          constants::kMerchantUnionActionBars;
      VoyageShuffle(std::span<int32_t>(bars), rng);
      for (size_t i = 0; i < participant_count_; ++i) {
        participants_[i].action_bar = bars[i];
      }
      freight_ = route_->freight;
    }
    local_ = wz::CommerceInfo::Get().FindLocal(route_->destination);
    order_.resize(route_->waves.size());
    std::ranges::iota(order_, size_t{0});
    if (kind_ == VoyageKind::kSolo) {
      VoyageShuffle(std::span<size_t>(order_), rng);
    }
    if (local_ == nullptr) {
      util::LogWarn("[Voyage] instance {}: destination {} has no local",
                    instance.id(), route_->destination);
      instance.Finish(FieldInstanceEndReason::kFailed);
      return;
    }
    static_cast<void>(instance.SetTimer(kVoyageReadyTimer, kVoyageReadyGrace,
                                        FieldClock::now()));
  }

  void OnEnter(FieldInstance& instance, user::User& user,
               const int32_t) override {
    if (Participant(user.character_id()) == nullptr) {
      InstanceWarp exit;
      exit.character_id = user.character_id();
      exit.field_id = instance.return_field();
      exit.inside = false;
      instance.QueueWarp(exit);
    }
  }

  void OnLeave(FieldInstance&, const uint32_t, const int32_t) override {}

  void OnMemberLeaving(FieldInstance& instance, user::User& user) override {
    VoyageParticipant* participant = Participant(user.character_id());
    if (participant != nullptr) {
      if (!participant->settled && !terminal() && boarded_) {
        util::LogInfo("[Voyage] instance {}: {} left before arrival",
                      instance.id(), user.character_id());
        if (kind_ == VoyageKind::kSolo) {
          SettleFailure(instance, *participant, &user);
        }
        Fail(instance, "a crew member left");
      }
      user.socket().SendPacket(ActionBarResult(ActionBarResultType::kRemove,
                                               participant->action_bar));
      user.buffs().ResetTemporaryStat(
          std::to_underlying(skill::SkillId::kCommon2EmboldeningHornFlute));
    }
    instance.RemoveMember(user.character_id());
    if (instance.members().empty()) {
      instance.Finish(terminal() && phase_ == VoyagePhase::kCompleted
                          ? FieldInstanceEndReason::kFinished
                          : FieldInstanceEndReason::kEmpty);
    }
  }

  void OnMobDie(FieldInstance& instance, const InstanceMobDied& mob) override {
    if (phase_ != VoyagePhase::kWave || mob.field_id != sea_field_) {
      return;
    }
    const std::span<ObjectId> live = std::span(live_).first(live_count_);
    const auto found = std::ranges::find(live, mob.mob_id);
    if (found == live.end()) {
      return;
    }
    *found = live.back();
    --live_count_;
    ++kills_;
    Broadcast(instance, voyage_packets::VoyageKills(kills_));
    if (live_count_ == 0 && !CurrentWave().stream) {
      EndWave(instance, true, FieldClock::now());
    }
  }

  void OnMobDamaged(FieldInstance& instance, const uint32_t attacker,
                    const int64_t dealt) override {
    if (VoyageParticipant* participant = Participant(attacker)) {
      CountDamage(instance, *participant, dealt);
    }
  }

  void OnTimer(FieldInstance& instance, const std::string_view name) override {
    const FieldClock::time_point now = FieldClock::now();
    if (name == kVoyageReadyTimer) {
      if (phase_ == VoyagePhase::kBoarding && boarded_) {
        util::LogInfo("[Voyage] instance {}: no ready came, the clock starts",
                      instance.id());
        StartClock(instance, now);
      }
    } else if (name == kVoyageStepTimer) {
      OnStep(instance, now);
    } else if (name == kVoyageStreamTimer) {
      OnStream(instance, now);
    } else if (name == kVoyageRankTimer) {
      rank_timer_armed_ = false;
      if (rank_dirty_) {
        SendRanking(instance, now);
      }
    }
  }

  void OnLivesGone(FieldInstance& instance) override {
    util::LogInfo("[Voyage] instance {}: knocked out too often", instance.id());
    Fail(instance, "knocked out");
  }

  void OnEnd(FieldInstance& instance,
             const FieldInstanceEndReason reason) override {
    if (!terminal()) {
      Fail(instance, FieldInstanceEndReasonName(reason));
    }
    util::LogInfo("[Voyage] instance {} to {} ended: {}, {} kills",
                  instance.id(), route_ != nullptr ? route_->destination : 0,
                  FieldInstanceEndReasonName(reason), kills_);
  }

  void OnReady(FieldInstance& instance, user::User& user,
               const VoyageParticipant& participant,
               const FieldClock::time_point now) {
    if (phase_ == VoyagePhase::kFailed || local_ == nullptr) {
      return;
    }
    const bool fresh = phase_ == VoyagePhase::kBoarding;
    if (kind_ == VoyageKind::kSolo) {
      voyage_packets::SoloVoyageInit init{
          .power_up = static_cast<uint32_t>(departure_.loadout.power_up),
          .target_up =
              static_cast<uint32_t>(departure_.loadout.attack_count_up),
          .unknown_value6464 =
              static_cast<uint32_t>(departure_.loadout.cooltime_down),
          .destination = route_->destination,
          .progress = std::nullopt,
          .result = std::nullopt};
      if (!fresh) {
        init.progress = Progress(now);
        init.result = result_;
      }
      user.socket().SendPacket(voyage_packets::SoloVoyageInitPacket(init));
    } else {
      voyage_packets::MerchantUnionInit init{
          .destination = route_->destination,
          .cargo = static_cast<uint32_t>(freight_),
          .progress = std::nullopt,
          .completed = phase_ == VoyagePhase::kCompleted};
      if (!fresh) {
        init.progress = Progress(now);
      }
      user.socket().SendPacket(voyage_packets::MerchantUnionInitPacket(init));
      user.socket().SendPacket(RankingPacket());
    }
    if (phase_ != VoyagePhase::kCompleted) {
      user.socket().SendPacket(ActionBarResult(ActionBarResultType::kCreate,
                                               participant.action_bar));
    }
    if (fresh) {
      user.socket().SendPacket(voyage_packets::VoyageClockStart());
      StartClock(instance, now);
    }
  }

  void OnWaveTimeout(FieldInstance& instance, const uint32_t character_id,
                     const FieldClock::time_point now) {
    if (phase_ != VoyagePhase::kWave || now < step_due_) {
      util::LogDebug("[Voyage] instance {}: wave timeout from {} ignored",
                     instance.id(), character_id);
      return;
    }
    EndWave(instance, false, now);
  }

  void Retreat(FieldInstance& instance, user::User& user,
               VoyageParticipant& participant) {
    if (terminal()) {
      return;
    }
    util::LogInfo("[Voyage] instance {}: {} retreated", instance.id(),
                  user.character_id());
    if (kind_ == VoyageKind::kSolo) {
      SettleFailure(instance, participant, &user);
    }
    Fail(instance, "retreat");
  }

  [[nodiscard]] VoyageSkillContext SkillContext(
      const user::User& user, const VoyageParticipant& participant) const {
    const character::VoyageVessel& vessel =
        user.character_data().ex().voyage_vessel;
    const uint8_t rank =
        kind_ == VoyageKind::kSolo ? departure_.vessel_rank : vessel.rank;
    const wz::CommerceVessel* vessel_data =
        wz::CommerceInfo::Get().FindVessel(rank);
    VoyageSkillContext context{
        .field_type = kind_ == VoyageKind::kSolo
                          ? constants::kVoyageFieldType
                          : constants::kMerchantUnionFieldType,
        .action_bar = participant.action_bar,
        .skill_level = kind_ == VoyageKind::kSolo
                           ? static_cast<int32_t>(vessel.level)
                           : constants::kMerchantUnionSkillLevel,
        .vessel_pad = vessel_data != nullptr ? vessel_data->pad : 0};
    if (kind_ == VoyageKind::kSolo) {
      context.power_up = departure_.loadout.power_up;
      context.target_up = departure_.loadout.attack_count_up;
      context.cooltime_down = departure_.loadout.cooltime_down;
    }
    return context;
  }

  void CountDamage(FieldInstance& instance, VoyageParticipant& participant,
                   const int64_t damage) {
    if (damage <= 0 || terminal()) {
      return;
    }
    participant.damage =
        participant.damage > std::numeric_limits<int64_t>::max() - damage
            ? std::numeric_limits<int64_t>::max()
            : participant.damage + damage;
    if (kind_ != VoyageKind::kMerchantUnion) {
      return;
    }
    rank_dirty_ = true;
    if (rank_timer_armed_) {
      return;
    }
    const FieldClock::time_point now = FieldClock::now();
    const auto wait =
        std::max(FieldClock::duration::zero(),
                 last_rank_sent_ + constants::kMerchantUnionRankInterval - now);
    rank_timer_armed_ = instance.SetTimer(
        kVoyageRankTimer, std::chrono::ceil<std::chrono::milliseconds>(wait),
        now);
  }

 private:
  [[nodiscard]] std::span<VoyageParticipant> participants() {
    return std::span(participants_).first(participant_count_);
  }

  [[nodiscard]] const VoyageWave& CurrentWave() const {
    return route_->waves[order_[next_wave_ - 1]];
  }

  template <typename T>
  static void VoyageShuffle(const std::span<T> values, util::Rng* rng) {
    if (rng == nullptr) {
      return;
    }
    for (size_t i = values.size(); i > 1; --i) {
      const auto j =
          static_cast<size_t>(rng->NextInt(0, static_cast<int32_t>(i) - 1));
      std::swap(values[i - 1], values[j]);
    }
  }

  void Broadcast(FieldInstance& instance, const net::OutPacket& packet) const {
    if (Field* field = instance.FindField(sea_field_)) {
      field->user_pool().Broadcast(packet);
    }
  }

  [[nodiscard]] voyage_packets::VoyageProgress Progress(
      const FieldClock::time_point now) const {
    const FieldClock::time_point end =
        terminal() ? finished_at_.value_or(now) : now;
    voyage_packets::VoyageProgress progress{
        .elapsed_ms = VoyageWireMillis(end - clock_started_),
        .shortened_ms = VoyageWireMillis(shortened_),
        .kills = kills_,
        .clock_running = clock_running_ && !terminal(),
        .wave = std::nullopt};
    if (phase_ == VoyagePhase::kWave) {
      progress.wave = voyage_packets::VoyageWaveClock{
          .elapsed_ms = VoyageWireMillis(now - wave_started_),
          .limit_ms = VoyageWireMillis(CurrentWave().limit),
          .kind = CurrentWave().halt ? voyage_packets::VoyageWaveKind::kHalted
                                     : voyage_packets::VoyageWaveKind::kSlowed};
    }
    return progress;
  }

  void Arm(FieldInstance& instance, const FieldClock::time_point now,
           const FieldClock::time_point due) {
    step_due_ = due;
    if (!instance.SetTimer(
            kVoyageStepTimer,
            std::chrono::ceil<std::chrono::milliseconds>(due - now), now)) {
      Fail(instance, "no timer is free");
    }
  }

  void StartClock(FieldInstance& instance, const FieldClock::time_point now) {
    if (phase_ != VoyagePhase::kBoarding) {
      return;
    }
    static_cast<void>(instance.CancelTimer(kVoyageReadyTimer));
    clock_started_ = now;
    clock_running_ = true;
    util::LogInfo("[Voyage] instance {}: sailing to {}, {} waves",
                  instance.id(), route_->destination, route_->waves.size());
    StartSail(instance, now);
  }

  void StartSail(FieldInstance& instance, const FieldClock::time_point now) {
    phase_ = VoyagePhase::kSailing;
    Arm(instance, now,
        now + (next_wave_ == order_.size() ? route_->last_sail_gap
                                           : route_->sail_gap));
  }

  void OnStep(FieldInstance& instance, const FieldClock::time_point now) {
    if (phase_ != VoyagePhase::kSailing && phase_ != VoyagePhase::kWave) {
      return;
    }
    if (now < step_due_) {
      Arm(instance, now, step_due_);
      return;
    }
    if (phase_ == VoyagePhase::kWave) {
      EndWave(instance, false, now);
    } else if (next_wave_ < order_.size()) {
      StartWave(instance, now);
    } else {
      Complete(instance, now);
    }
  }

  void StartWave(FieldInstance& instance, const FieldClock::time_point now) {
    ++next_wave_;
    const VoyageWave& wave = CurrentWave();
    phase_ = VoyagePhase::kWave;
    wave_started_ = now;
    live_count_ = 0;
    const size_t spawned = SpawnWave(instance, wave);
    if (spawned == 0) {
      util::LogWarn("[Voyage] instance {}: no mob of wave {} spawned",
                    instance.id(), next_wave_);
      Fail(instance, "a wave did not spawn");
      return;
    }
    Broadcast(instance,
              voyage_packets::VoyageWaveStart(
                  VoyageWireMillis(wave.limit),
                  wave.halt ? voyage_packets::VoyageWaveKind::kHalted
                            : voyage_packets::VoyageWaveKind::kSlowed));
    util::LogDebug("[Voyage] instance {}: wave {} of {}, {} mobs",
                   instance.id(), next_wave_, order_.size(), spawned);
    Arm(instance, now, now + wave.limit);
    if (wave.stream) {
      static_cast<void>(
          instance.SetTimer(kVoyageStreamTimer, data_->stream_interval(), now));
    }
  }

  void OnStream(FieldInstance& instance, const FieldClock::time_point now) {
    if (phase_ != VoyagePhase::kWave || !CurrentWave().stream ||
        now + data_->stream_interval() > step_due_) {
      return;
    }
    static_cast<void>(SpawnWave(instance, CurrentWave()));
    static_cast<void>(
        instance.SetTimer(kVoyageStreamTimer, data_->stream_interval(), now));
  }

  size_t SpawnWave(FieldInstance& instance, const VoyageWave& wave) {
    Field* field = instance.FindField(sea_field_);
    if (field == nullptr) {
      return 0;
    }
    size_t spawned = 0;
    for (const VoyageMobGroup& group : wave.groups) {
      for (int32_t i = 0; i < group.count; ++i) {
        if (live_count_ >= std::min(live_.size(), data_->max_live_mobs())) {
          return spawned;
        }
        if (const std::optional<ObjectId> id =
                SpawnVoyageMob(instance, *field, group)) {
          live_[live_count_++] = *id;
          ++spawned;
        }
      }
    }
    return spawned;
  }

  std::optional<ObjectId> SpawnVoyageMob(const FieldInstance& instance,
                                         Field& field,
                                         const VoyageMobGroup& group) const {
    const VoyageSpawnArea& area = data_->spawn_area();
    util::Rng* rng = instance.rng();
    int32_t x = rng != nullptr ? rng->NextInt(area.left, area.right)
                               : (area.left + area.right) / 2;
    int32_t y = area.top;
    if (group.spawn_point) {
      x = group.spawn_point->x;
      y = group.spawn_point->y;
    }
    if (group.hp_override == nullptr) {
      return field.SpawnMob(group.template_id, x, y);
    }
    const std::optional<FootholdPoint> floor =
        GetFootholdUnderneath(field.field_template(), x, y);
    if (!floor || field.mob_pool().size() >= kMaxSpawnedMobsPerField ||
        !std::in_range<int16_t>(x) || !std::in_range<int16_t>(floor->y) ||
        !std::in_range<int16_t>(floor->foothold)) {
      return std::nullopt;
    }
    mob::Mob mob(
        *group.hp_override,
        mob::MobSpawn{.x = static_cast<int16_t>(x),
                      .y = static_cast<int16_t>(floor->y),
                      .foothold = static_cast<int16_t>(floor->foothold),
                      .flip = false},
        kNoMobGen);
    mob.SetOwnedTemplate(group.hp_override);
    const ObjectId id = field.mob_pool().SpawnPrepared(
        std::move(mob), mob::MobAppearType::kRegen, field.user_pool());
    return id != 0 ? std::optional(id) : std::nullopt;
  }

  void ClearWave(FieldInstance& instance, const FieldClock::time_point now) {
    static_cast<void>(instance.CancelTimer(kVoyageStreamTimer));
    live_count_ = 0;
    if (Field* field = instance.FindField(sea_field_)) {
      static_cast<void>(field->RemoveMobs(0, mob::MobLeaveType::kRemove, now));
    }
  }

  void EndWave(FieldInstance& instance, const bool cleared,
               const FieldClock::time_point now) {
    const VoyageWave& wave = CurrentWave();
    if (cleared && !wave.stream && now < step_due_) {
      shortened_ += std::chrono::duration_cast<std::chrono::milliseconds>(
          step_due_ - now);
    }
    ClearWave(instance, now);
    const bool cargo_preserved = cleared || wave.stream;
    if (kind_ == VoyageKind::kMerchantUnion) {
      if (!cargo_preserved && freight_ > 0) {
        --freight_;
      }
      Broadcast(instance, voyage_packets::MerchantUnionWaveEnd(
                              VoyageWireMillis(shortened_), cargo_preserved));
    } else {
      Broadcast(instance, voyage_packets::SoloVoyageWaveEnd(
                              VoyageWireMillis(shortened_)));
    }
    util::LogDebug("[Voyage] instance {}: wave {} {}, {} ms saved, {} freight",
                   instance.id(), next_wave_, cleared ? "cleared" : "timed out",
                   shortened_.count(), freight_);
    StartSail(instance, now);
  }

  void Complete(FieldInstance& instance, const FieldClock::time_point now) {
    phase_ = VoyagePhase::kCompleted;
    finished_at_ = now;
    static_cast<void>(instance.CancelTimer(kVoyageStepTimer));
    if (kind_ == VoyageKind::kSolo) {
      CompleteSolo(instance);
    } else {
      CompleteMerchantUnion(instance, now);
    }
    instance.SetTimeLimit(kVoyageResultStay, now);
  }

  void CompleteSolo(FieldInstance& instance) {
    VoyageParticipant& participant = participants_.front();
    const int32_t shortened_percent =
        commerce::ShortenedPercent(shortened_.count(), route_->nominal.count());
    const commerce::VoyagePayout payout = commerce::ComputeVoyagePayout(
        *local_, departure_.cargo, shortened_percent);
    result_ = voyage_packets::VoyageResultOperands{
        .offset = payout.principal,
        .basic = payout.principal + payout.earned,
        .bonus = payout.principal + payout.time_bonus};
    user::User* user = instance.FindUser(participant.character_id);
    if (user == nullptr) {
      return;
    }
    participant.settled = true;
    const uint32_t voyage_count = commerce::SettleVoyage(
        *user,
        commerce::VoyageOutcome{.kind = commerce::VoyageOutcomeKind::kCompleted,
                                .destination = route_->destination,
                                .solo = true,
                                .denaro_due = payout.total(),
                                .meso_due = 0,
                                .character_exp_due = 0,
                                .vessel_exp = local_->time_sec,
                                .items = {}});
    user->socket().SendPacket(voyage_packets::SoloVoyageCompletePacket(
        voyage_packets::SoloVoyageComplete{
            .time_ms = std::nullopt,
            .shortened_ms = VoyageWireMillis(shortened_),
            .kills = kills_,
            .result = *result_,
            .destination = route_->destination,
            .voyage_count = voyage_count}));
    util::LogInfo(
        "[Voyage] instance {}: {} reached {} ({}% shortened): {} principal, "
        "{} earned, {} bonus, voyage {}",
        instance.id(), participant.character_id, route_->destination,
        shortened_percent, payout.principal, payout.earned, payout.time_bonus,
        voyage_count);
  }

  [[nodiscard]] std::array<size_t, constants::kMerchantUnionMembers> Ranked()
      const {
    std::array<size_t, constants::kMerchantUnionMembers> order{};
    std::ranges::iota(order, size_t{0});
    const auto ranks_above = [this](const size_t a, const size_t b) {
      const VoyageParticipant& left = participants_[a];
      const VoyageParticipant& right = participants_[b];
      return left.damage != right.damage
                 ? left.damage > right.damage
                 : left.character_id < right.character_id;
    };
    const size_t count = std::min(participant_count_, order.size());
    for (size_t i = 1; i < count; ++i) {
      for (size_t j = i; j > 0 && ranks_above(order[j], order[j - 1]); --j) {
        std::swap(order[j], order[j - 1]);
      }
    }
    return order;
  }

  [[nodiscard]] net::OutPacket RankingPacket() const {
    const std::array<size_t, constants::kMerchantUnionMembers> order = Ranked();
    std::array<voyage_packets::MerchantUnionRankRow,
               constants::kMerchantUnionRankRows>
        rows{};
    const size_t count = std::min(participant_count_, rows.size());
    for (size_t i = 0; i < count; ++i) {
      const VoyageParticipant& participant = participants_[order[i]];
      rows[i] = voyage_packets::MerchantUnionRankRow{
          .unknown_value0 = static_cast<uint32_t>(std::clamp<int64_t>(
              participant.damage, 0, std::numeric_limits<uint32_t>::max())),
          .name = participant.name};
    }
    return voyage_packets::MerchantUnionRanking(std::span(rows).first(count));
  }

  void SendRanking(FieldInstance& instance, const FieldClock::time_point now) {
    Broadcast(instance, RankingPacket());
    rank_dirty_ = false;
    last_rank_sent_ = now;
  }

  void CompleteMerchantUnion(FieldInstance& instance,
                             const FieldClock::time_point now) {
    SendRanking(instance, now);
    const std::array<size_t, constants::kMerchantUnionMembers> order = Ranked();
    const size_t count = std::min(participant_count_, order.size());
    for (size_t rank = 0; rank < count; ++rank) {
      VoyageParticipant& participant = participants_[order[rank]];
      user::User* user = instance.FindUser(participant.character_id);
      if (user == nullptr || participant.settled) {
        continue;
      }
      participant.settled = true;
      const auto denaros = static_cast<uint32_t>(
          freight_ + constants::kMerchantUnionRankBonus[rank]);
      static_cast<void>(commerce::SettleVoyage(
          *user, commerce::VoyageOutcome{
                     .kind = commerce::VoyageOutcomeKind::kCompleted,
                     .destination = route_->destination,
                     .solo = false,
                     .denaro_due = denaros,
                     .meso_due = 0,
                     .character_exp_due = 0,
                     .vessel_exp = local_->time_sec,
                     .items = {}}));
      util::LogInfo(
          "[Voyage] instance {}: {} finished {} ranked {} with {} damage: {} "
          "Denaros",
          instance.id(), participant.character_id, route_->destination,
          rank + 1, participant.damage, denaros);
    }
    Broadcast(instance, voyage_packets::MerchantUnionCompletePacket());
  }

  void SettleFailure(FieldInstance& instance, VoyageParticipant& participant,
                     user::User* user) {
    if (participant.settled) {
      return;
    }
    participant.settled = true;
    if (!boarded_) {
      return;
    }
    if (kind_ != VoyageKind::kSolo) {
      util::LogInfo("[Voyage] instance {}: {} forfeits the voyage",
                    instance.id(), participant.character_id);
      return;
    }
    if (user == nullptr) {
      util::LogWarn(
          "[Voyage] instance {}: {} is gone, its receipt refunds at the next "
          "field entry",
          instance.id(), participant.character_id);
      return;
    }
    static_cast<void>(commerce::SettleVoyage(
        *user,
        commerce::VoyageOutcome{.kind = commerce::VoyageOutcomeKind::kFailed,
                                .destination = departure_.destination,
                                .solo = true,
                                .denaro_due = departure_.paid_principal,
                                .meso_due = 0,
                                .character_exp_due = 0,
                                .vessel_exp = 0,
                                .items = {}}));
    util::LogInfo("[Voyage] instance {}: {} failed, {} Denaros refundable",
                  instance.id(), participant.character_id,
                  departure_.paid_principal);
  }

  void Fail(FieldInstance& instance, const std::string_view reason) {
    if (terminal()) {
      return;
    }
    const FieldClock::time_point now = FieldClock::now();
    phase_ = VoyagePhase::kFailed;
    finished_at_ = now;
    ClearWave(instance, now);
    for (const std::string_view timer :
         {kVoyageStepTimer, kVoyageRankTimer, kVoyageReadyTimer}) {
      static_cast<void>(instance.CancelTimer(timer));
    }
    for (VoyageParticipant& participant : participants()) {
      SettleFailure(instance, participant,
                    instance.FindUser(participant.character_id));
    }
    util::LogInfo("[Voyage] instance {}: the voyage failed: {}", instance.id(),
                  reason);
    instance.Finish(FieldInstanceEndReason::kFailed);
  }

  VoyageKind kind_;
  const VoyageData* data_;
  const VoyageRouteData* route_;
  const wz::CommerceLocal* local_ = nullptr;
  SoloVoyageDeparture departure_;
  int32_t sea_field_;
  VoyageRoster participants_;
  size_t participant_count_;
  mob::ChangeableMobScaler scaler_;
  VoyagePhase phase_ = VoyagePhase::kBoarding;
  bool boarded_ = false;
  std::vector<size_t> order_;
  size_t next_wave_ = 0;
  FieldClock::time_point clock_started_;
  bool clock_running_ = false;
  FieldClock::time_point step_due_;
  FieldClock::time_point wave_started_;
  std::optional<FieldClock::time_point> finished_at_;
  std::array<ObjectId, constants::kMaxVoyageWaveMobs> live_{};
  size_t live_count_ = 0;
  uint32_t kills_ = 0;
  std::chrono::milliseconds shortened_{};
  int32_t freight_ = 0;
  std::optional<voyage_packets::VoyageResultOperands> result_;
  bool rank_dirty_ = false;
  bool rank_timer_armed_ = false;
  FieldClock::time_point last_rank_sent_;
};

struct VoyageRunRef {
  FieldInstance* instance = nullptr;
  VoyageRun* run = nullptr;
  VoyageParticipant* participant = nullptr;
};

std::optional<VoyageRunRef> FindVoyageRun(const user::User& user) {
  const Field* field = user.field();
  FieldInstance* instance = field != nullptr ? field->instance() : nullptr;
  if (instance == nullptr || !instance->open() ||
      instance->name() != kVoyageRunName) {
    return std::nullopt;
  }
  auto* run = dynamic_cast<VoyageRun*>(instance->owner());
  VoyageParticipant* participant =
      run != nullptr ? run->Participant(user.character_id()) : nullptr;
  if (participant == nullptr) {
    return std::nullopt;
  }
  return VoyageRunRef{
      .instance = instance, .run = run, .participant = participant};
}

FieldInstanceConfig VoyageInstanceConfig(
    const int32_t sea_field, const int32_t return_field,
    const std::chrono::milliseconds nominal, const InstanceLivesConfig& lives) {
  FieldInstanceConfig config;
  config.field_ids = {sea_field};
  config.return_field = return_field;
  config.name = std::string(kVoyageRunName);
  config.time_limit =
      std::chrono::ceil<std::chrono::seconds>(nominal) + kVoyageOverrun;
  config.revive_on_warp = true;
  config.lives = lives;
  return config;
}

// The sea copy must take the run's scaler before its first mob spawns
bool PrepareVoyageSea(FieldInstance& instance, VoyageRun& run,
                      const int32_t sea_field,
                      const FieldClock::time_point now) {
  Field* sea = instance.GetField(sea_field, now);
  if (sea == nullptr) {
    return false;
  }
  sea->mob_pool().set_respawn(false);
  sea->mob_pool().set_mob_scaler(&run.scaler());
  return true;
}

VoyageParticipant MakeVoyageParticipant(const user::User& user,
                                        const int32_t action_bar) {
  return VoyageParticipant{
      .character_id = user.character_id(),
      .name = user.character_data().character_stat().character_name,
      .action_bar = action_bar};
}

using VoyageCrew = std::array<user::User*, constants::kMerchantUnionMembers>;

std::optional<commerce::CommerceRefusal> GatherMerchantUnionCrew(
    const user::User& leader, const int64_t now_ms, VoyageCrew& crew) {
  const Field* field = leader.field();
  if (field == nullptr || field->instance() != nullptr ||
      field->field_id() != constants::kMerchantUnionDockField) {
    return commerce::CommerceRefusal::kWrongPlace;
  }
  const world::party::PartyMembers& party = leader.party().party_members();
  if (party.party_id == 0) {
    return commerce::CommerceRefusal::kPartySize;
  }
  if (party.leader_id != leader.character_id()) {
    return commerce::CommerceRefusal::kNotLeader;
  }
  const auto members = static_cast<size_t>(std::ranges::count_if(
      party.character_ids, [](const uint32_t id) { return id != 0; }));
  if (members != crew.size()) {
    return commerce::CommerceRefusal::kPartySize;
  }
  size_t count = 0;
  for (const uint32_t id : party.character_ids) {
    if (id == 0) {
      continue;
    }
    user::User* member = field->user_pool().Find(id);
    if (member == nullptr || member->dead() ||
        member->state() != user::UserState::kInField ||
        member->party().party_members().party_id != party.party_id) {
      return commerce::CommerceRefusal::kPartyMember;
    }
    crew[count++] = member;
  }
  for (const user::User* member : crew) {
    if (const std::optional<commerce::CommerceRefusal> refused =
            commerce::CheckMerchantUnionMember(*member, now_ms)) {
      util::LogInfo("[Voyage] Merchant Union member {} of {} refused",
                    member->character_id(), leader.character_id());
      return refused;
    }
  }
  return std::nullopt;
}

}  // namespace

FieldInstance* CreateSoloVoyage(FieldManager& manager, const user::User& user,
                                const SoloVoyageDeparture& departure) {
  const VoyageData* data = VoyageData::Get();
  const auto* const route =
      std::ranges::find(constants::kSoloVoyageRoutes, departure.destination,
                        &constants::VoyageRoute::destination);
  const VoyageRouteData* route_data =
      data != nullptr ? data->FindSolo(departure.destination) : nullptr;
  if (route == constants::kSoloVoyageRoutes.end() || route_data == nullptr ||
      user.field() == nullptr) {
    util::LogWarn("[Voyage] {} cannot sail to {}: no route",
                  user.character_id(), departure.destination);
    return nullptr;
  }
  const FieldClock::time_point now = FieldClock::now();
  VoyageRoster roster{};
  roster.front() = MakeVoyageParticipant(
      user, constants::kSoloActionBarBase + departure.vessel_rank);
  auto owner = std::make_unique<VoyageRun>(
      VoyageKind::kSolo, *data, route_data, departure, route->sea_field,
      std::move(roster), 1, user.character_data().character_stat().level);
  VoyageRun& run = *owner;
  const InstanceLivesConfig lives{.count = route->ko_allowance + 1,
                                  .field_ids = {route->sea_field},
                                  .display = LivesDisplay::kDeathCountInfo,
                                  .respawn_in_room = true,
                                  .pool = LivesPool::kPerMember};
  const auto created = manager.CreateInstance(
      VoyageInstanceConfig(route->sea_field, constants::kTradingPostField,
                           route_data->nominal, lives),
      std::move(owner), user.character_id(), now);
  if (!created) {
    util::LogInfo("[Voyage] {} cannot sail to {}: {}", user.character_id(),
                  departure.destination,
                  InstanceCreateErrorName(created.error()));
    return nullptr;
  }
  FieldInstance& instance = **created;
  if (!instance.open() ||
      !PrepareVoyageSea(instance, run, route->sea_field, now)) {
    instance.Finish(FieldInstanceEndReason::kFailed);
    return nullptr;
  }
  util::LogInfo("[Voyage] instance {}: {} prepares a voyage to {}",
                instance.id(), user.character_id(), departure.destination);
  return &instance;
}

bool BoardSoloVoyage(FieldManager& manager, user::User& user,
                     FieldInstance& instance) {
  auto* run = dynamic_cast<VoyageRun*>(instance.owner());
  if (run == nullptr || run->kind() != VoyageKind::kSolo ||
      run->Participant(user.character_id()) == nullptr ||
      !manager.EnterInstance(user, instance, std::nullopt, FieldClock::now())) {
    util::LogWarn("[Voyage] instance {}: {} could not board", instance.id(),
                  user.character_id());
    instance.Finish(FieldInstanceEndReason::kFailed);
    return false;
  }
  run->set_boarded();
  util::LogInfo("[Voyage] instance {}: {} boarded for {}", instance.id(),
                user.character_id(), run->departure().destination);
  return true;
}

std::optional<commerce::CommerceRefusal> StartMerchantUnionVoyage(
    FieldManager& manager, user::User& leader) {
  const int64_t now_ms = util::NowUnixMillis();
  VoyageCrew crew{};
  if (const std::optional<commerce::CommerceRefusal> refused =
          GatherMerchantUnionCrew(leader, now_ms, crew)) {
    util::LogInfo("[Voyage] Merchant Union start of {} refused",
                  leader.character_id());
    return refused;
  }
  const VoyageData* data = VoyageData::Get();
  if (data == nullptr || data->merchant_union_routes().empty()) {
    return commerce::CommerceRefusal::kUnavailable;
  }
  VoyageRoster roster{};
  int32_t level = 0;
  for (size_t i = 0; i < crew.size(); ++i) {
    roster[i] = MakeVoyageParticipant(*crew[i], 0);
    level = std::max<int32_t>(level,
                              crew[i]->character_data().character_stat().level);
  }
  const FieldClock::time_point now = FieldClock::now();
  auto owner = std::make_unique<VoyageRun>(
      VoyageKind::kMerchantUnion, *data, nullptr, SoloVoyageDeparture{},
      constants::kMerchantUnionSeaField, std::move(roster), crew.size(), level);
  VoyageRun& run = *owner;
  const InstanceLivesConfig lives{
      .count = constants::kMerchantUnionLives,
      .field_ids = {constants::kMerchantUnionSeaField},
      .display = LivesDisplay::kDeathCountInfo,
      .respawn_in_room = true,
      .pool = LivesPool::kShared};
  std::chrono::milliseconds nominal{};
  for (const VoyageRouteData& route : data->merchant_union_routes()) {
    nominal = std::max(nominal, route.nominal);
  }
  const auto created = manager.CreateInstance(
      VoyageInstanceConfig(constants::kMerchantUnionSeaField,
                           constants::kMerchantUnionDockField, nominal, lives),
      std::move(owner), leader.character_id(), now);
  if (!created) {
    util::LogInfo("[Voyage] Merchant Union start of {}: {}",
                  leader.character_id(),
                  InstanceCreateErrorName(created.error()));
    return created.error() == InstanceCreateError::kTooFast
               ? commerce::CommerceRefusal::kBusy
               : commerce::CommerceRefusal::kUnavailable;
  }
  FieldInstance& instance = **created;
  if (!instance.open() ||
      !PrepareVoyageSea(instance, run, constants::kMerchantUnionSeaField,
                        now)) {
    instance.Finish(FieldInstanceEndReason::kFailed);
    return commerce::CommerceRefusal::kUnavailable;
  }
  for (user::User* member : crew) {
    if (!manager.EnterInstance(*member, instance, std::nullopt, now)) {
      util::LogWarn("[Voyage] instance {}: {} could not board, no start used",
                    instance.id(), member->character_id());
      InstanceWarp rollback;
      rollback.field_id = constants::kMerchantUnionDockField;
      rollback.inside = false;
      instance.QueueWarp(rollback);
      instance.Finish(FieldInstanceEndReason::kFailed);
      return commerce::CommerceRefusal::kPartyMember;
    }
  }
  run.set_boarded();
  for (user::User* member : crew) {
    commerce::CountMerchantUnionStart(*member, now_ms);
  }
  util::LogInfo("[Voyage] instance {}: Merchant Union of {} sets sail",
                instance.id(), leader.character_id());
  return std::nullopt;
}

void OnCommerciOutRequest(user::User& user, const CommerciOutRequest request) {
  const std::optional<VoyageRunRef> ref = FindVoyageRun(user);
  if (!ref) {
    util::LogInfo("[Voyage] {} sent CP 808 {} outside a voyage",
                  user.character_id(), std::to_underlying(request));
    return;
  }
  const FieldClock::time_point now = FieldClock::now();
  switch (request) {
    case CommerciOutRequest::kReady:
      ref->run->OnReady(*ref->instance, user, *ref->participant, now);
      return;
    case CommerciOutRequest::kWaveTimeout:
      ref->run->OnWaveTimeout(*ref->instance, user.character_id(), now);
      return;
    case CommerciOutRequest::kCashShop:
      ref->run->Retreat(*ref->instance, user, *ref->participant);
      ref->instance->manager().TransferUser(user, ref->instance->ExitTarget(),
                                            now);
      return;
    case CommerciOutRequest::kDismiss:
      if (ref->run->phase() != VoyagePhase::kCompleted) {
        util::LogInfo("[Voyage] {} dismissed a result before arrival",
                      user.character_id());
        return;
      }
      ref->instance->manager().TransferUser(user, ref->instance->ExitTarget(),
                                            now);
      return;
  }
  util::LogInfo("[Voyage] {} sent an unknown CP 808 {}", user.character_id(),
                std::to_underlying(request));
}

bool OnVoyageActionBarExit(user::User& user, const int32_t action_bar) {
  const std::optional<VoyageRunRef> ref = FindVoyageRun(user);
  if (!ref || ref->participant->action_bar != action_bar) {
    return false;
  }
  return RetreatVoyage(user);
}

bool RetreatVoyage(user::User& user) {
  const std::optional<VoyageRunRef> ref = FindVoyageRun(user);
  if (!ref) {
    return false;
  }
  ref->run->Retreat(*ref->instance, user, *ref->participant);
  ref->instance->manager().TransferUser(user, ref->instance->ExitTarget(),
                                        FieldClock::now());
  return true;
}

bool IsInVoyage(const user::User& user) {
  return FindVoyageRun(user).has_value();
}

std::optional<VoyageSkillContext> GetVoyageSkillContext(
    const user::User& user) {
  const std::optional<VoyageRunRef> ref = FindVoyageRun(user);
  if (!ref || ref->run->terminal()) {
    return std::nullopt;
  }
  return ref->run->SkillContext(user, *ref->participant);
}

}  // namespace lonems::game::field
