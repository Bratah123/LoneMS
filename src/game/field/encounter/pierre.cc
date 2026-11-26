#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/boss/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/encounter/falling_catcher_rain.h"
#include "game/field/encounter/linked_mob_pair.h"
#include "game/field/encounter/mob_form_cycle.h"
#include "game/field/field_config.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/field_state.h"
#include "game/field/pool/user_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "net/client_socket.h"
#include "net/packets/user/user_packet.h"
#include "user/combat/user_combat.h"
#include "user/stat/user_buffs.h"
#include "user/user.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/reactor_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kPierreNormalGarden = 105200200;
constexpr int32_t kPierreChaosGarden = 105200600;
constexpr int32_t kPierreBoxShownState = 1;
constexpr uint32_t kPierreEveryUser = 0;
constexpr size_t kPierreRefusalLogSlots = 8;
constexpr size_t kPierreMaxHatSkills = 4;
constexpr int64_t kPierrePercent = 100;
constexpr int64_t kPierreMaxId = std::numeric_limits<int32_t>::max();
constexpr int64_t kPierreMaxSpawnX = 100'000;
constexpr int64_t kPierreMinLineMs = 1000;
constexpr int64_t kPierreMaxLineMs = 60'000;
constexpr int64_t kPierreMaxHatIntervalMs = 600'000;
constexpr int64_t kPierreMaxSkillLevel = 255;
constexpr int64_t kPierreMaxHatSpacing = 2000;
constexpr int64_t kPierreMaxHatDamagePercent = 100;
constexpr std::string_view kPierreEntryPortal = "sp";
constexpr std::chrono::seconds kPierreRefusalLogEvery{10};
constexpr int32_t kPierreSplitSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kSummon2);
constexpr int32_t kPierreTrapSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kLapidification);

constexpr EncounterParamSpec MakePierreIdParam(const std::string_view key) {
  return RequiredParam(key, 1, kPierreMaxId);
}

constexpr EncounterParamSpec kPierreGardenParam = MakePierreIdParam("garden");
constexpr EncounterParamSpec kPierreCaveParam = MakePierreIdParam("cave");
constexpr EncounterParamSpec kPierreWhiteParam = MakePierreIdParam("white");
constexpr EncounterParamSpec kPierreBoxParam = MakePierreIdParam("box");
constexpr EncounterParamSpec kPierreEntryItemParam =
    MakePierreIdParam("entryItem");
constexpr EncounterParamSpec kPierreSpawnXParam =
    RequiredParam("spawnX", -kPierreMaxSpawnX, kPierreMaxSpawnX);
constexpr EncounterParamSpec kPierreEntryLineParam =
    RequiredParam("entryLineMs", kPierreMinLineMs, kPierreMaxLineMs);
constexpr EncounterParamSpec kPierreHatIntervalMinParam =
    RequiredParam("hatIntervalMinMs", 1, kPierreMaxHatIntervalMs);
constexpr EncounterParamSpec kPierreHatIntervalMaxParam =
    RequiredParam("hatIntervalMaxMs", 1, kPierreMaxHatIntervalMs);
constexpr EncounterParamSpec kPierreHatSpacingParam =
    RequiredParam("hatSpacing", 1, kPierreMaxHatSpacing);
constexpr EncounterParamSpec kPierreHatDamageParam =
    RequiredParam("hatDamagePercent", 0, kPierreMaxHatDamagePercent);
constexpr EncounterParamSpec kPierreHatTrapPercentParam =
    RequiredParam("hatTrapPercent", 0, kPierrePercent);
constexpr EncounterParamSpec kPierreHatTrapLevelParam =
    RequiredParam("hatTrapLevel", 1, kPierreMaxSkillLevel);

enum class PierrePhase : uint8_t {
  kGarden,
  kFight,
  kCleared,
};

struct PierreRefusalLog {
  uint32_t character_id = 0;
  FieldClock::time_point at;
};

[[nodiscard]] const wz::FieldReactor* FindPierreReactor(
    const wz::FieldTemplate& cave, const int32_t template_id) {
  const std::span<const wz::FieldReactor> reactors = cave.reactors();
  const auto found =
      std::ranges::find(reactors, template_id, &wz::FieldReactor::id);
  return found != reactors.end() ? &*found : nullptr;
}

[[nodiscard]] const wz::MobSkillInfo* FindPierreSplit(
    const wz::MobTemplate& white) {
  const std::span<const wz::MobSkillInfo> skills = white.skills();
  const auto found =
      std::ranges::find_if(skills, [](const wz::MobSkillInfo& entry) {
        return entry.after_dead != 0 && entry.skill == kPierreSplitSkill;
      });
  return found != skills.end() ? &*found : nullptr;
}

[[nodiscard]] bool PierreHasLinkedTarget(const wz::MobTemplate& white) {
  const wz::MobTransInfo* trans = white.trans();
  if (trans == nullptr) {
    return false;
  }
  return std::ranges::any_of(trans->target_list(), [](const int32_t target) {
    const wz::MobTemplate* mob = wz::MobInfo::Get().GetMobTemplate(target);
    return mob != nullptr && mob->link_mob() != nullptr;
  });
}

[[nodiscard]] mob::MobAppearType PierreSplitAppear(
    const wz::MobSkillLevelData& data) {
  return data.summon_effect < 0 && std::in_range<int8_t>(data.summon_effect)
             ? static_cast<mob::MobAppearType>(data.summon_effect)
             : mob::MobAppearType::kRegen;
}

[[nodiscard]] size_t PierrePick(util::Rng* rng, const size_t count) {
  if (rng == nullptr || count <= 1) {
    return 0;
  }
  return static_cast<size_t>(
      rng->NextInt(0, static_cast<int32_t>(count) - 1));
}

class PierreEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    ready_ = true;
    util::LogInfo(
        "[Instance {}] pierre: garden {}, tea room {}, white {} ({}), floor "
        "({}, {}), box {} '{}', hats {} px apart every {}-{} ms for {} % "
        "HP or trap {}/{} at {} %, {} forms",
        context.instance_id(), garden_, cave_, white_,
        chaos_ ? std::format("splits at {} % into {} and {}", split_hp_percent_,
                             split_homes_[0], split_homes_[1])
               : std::string("one body"),
        spawn_x_, floor_y_, box_, box_name_, hat_plan_.spacing,
        hat_plan_.interval_ms, hat_plan_.interval_max_ms, hat_damage_percent_,
        kPierreTrapSkill, hat_trap_level_, hat_trap_percent_, form_count_);
  }

  [[nodiscard]] bool KeepsReactorHooksAfterClear() const override {
    return true;
  }

  [[nodiscard]] bool PlacesMobTeleports() const override { return true; }

  void OnUpdate(EncounterContext& context) override {
    if (!ready_ || !running() || phase_ != PierrePhase::kFight) {
      return;
    }
    const FieldClock::time_point now = context.now();
    forms_.Pump(context, now);
    StepBodies(context, now);
    if (split_) {
      ReviveBodies(context, now);
    }
    FireHats(context, now);
    ScheduleWake();
  }

  void OnCatchDebuffCollision(EncounterContext& context,
                              const uint32_t character_id,
                              const int32_t field_id,
                              const uint32_t key) override {
    if (!ready_ || !running() || field_id != cave_ ||
        phase_ != PierrePhase::kFight) {
      return;
    }
    user::User* user = context.instance().FindUser(character_id);
    if (user == nullptr || user->dead()) {
      return;
    }
    if (TrapsUnderHat(context, *user)) {
      return;
    }
    const int32_t damage = BossPercentDamage(*user, hat_damage_percent_);
    if (damage <= 0) {
      util::LogDebug("[Instance {}] pierre: hat {} lands on {}, no trap and "
                     "no damage",
                     context.instance_id(), key, character_id);
      return;
    }
    user->socket().SendPacket(
        net::packets::user::UserEffectLocalIncDecHpEx(-damage));
    if (const Field* field = user->field(); field != nullptr) {
      field->user_pool().BroadcastCoalesced(
          net::packets::user::UserEffectRemoteIncDecHpEx(character_id, -damage),
          user);
    }
    user->combat().OnHit(damage);
    util::LogDebug("[Instance {}] pierre: hat {} lands on {} for {}",
                   context.instance_id(), key, character_id, damage);
  }

  void OnUserEnter(EncounterContext& context, const uint32_t character_id,
                   const int32_t field_id) override {
    if (!ready_ || !running() || field_id != cave_ ||
        phase_ != PierrePhase::kGarden) {
      return;
    }
    phase_ = PierrePhase::kFight;
    const FieldClock::time_point now = context.now();
    if (!context.FieldEffect(
            cave_, EncounterScreen{.path = constants::kPierreFireworkScreen})) {
      util::LogWarn("[Instance {}] pierre: firework screen not queued",
                    context.instance_id());
    }
    if (!context.FieldEffect(
            cave_, EncounterSound{.path = constants::kPierreFireworkSound})) {
      util::LogWarn("[Instance {}] pierre: firework sound not queued",
                    context.instance_id());
    }
    if (!context.BlowWeather(cave_, entry_item_, constants::kPierreWelcomeText,
                             entry_line_ms_)) {
      util::LogWarn("[Instance {}] pierre: welcome line not queued",
                    context.instance_id());
    }
    if (!forms_.Begin(context, 0, cave_, white_, spawn_x_, floor_y_,
                      mob::MobAppearType::kNormal, white_hp_, now)) {
      util::LogWarn("[Instance {}] pierre: white {} not queued, retried",
                    context.instance_id(), white_);
    }
    FireHatRow(context, 0, now);
    ScheduleWake();
    util::LogInfo("[Instance {}] pierre: {} reached tea room {}, white {} "
                  "appears at ({}, {})",
                  context.instance_id(), character_id, cave_, white_, spawn_x_,
                  floor_y_);
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running() || field_id != cave_ ||
        phase_ != PierrePhase::kFight) {
      return;
    }
    const FormSpawnResult spawn = forms_.OnSpawn(context, mob, field_id);
    if (spawn.bind != FormSpawnBind::kBound) {
      return;
    }
    MarkSplitReady();
    ScheduleWake();
    util::LogInfo("[Instance {}] pierre: form {} is object {} (body {}) at "
                  "({}, {}) with {}/{} HP",
                  context.instance_id(), mob.template_id(), mob.object_id(),
                  spawn.body, mob.x(), mob.y(), forms_.body(spawn.body).hp,
                  forms_.body(spawn.body).max_hp);
  }

  int64_t AdjustMobDamage([[maybe_unused]] EncounterContext& context,
                          const mob::Mob& mob, const int32_t field_id,
                          [[maybe_unused]] const uint32_t attacker,
                          const int64_t amount,
                          [[maybe_unused]] const mob::MobDamageSource source)
      override {
    if (ready_ && field_id == cave_ && forms_.IsLeaving(mob.object_id())) {
      return 0;
    }
    return amount;
  }

  void OnMobDamaged([[maybe_unused]] EncounterContext& context,
                    const mob::Mob& mob, const int32_t field_id,
                    [[maybe_unused]] const mob::MobDamagedEvent& event)
      override {
    OnBodyHpChanged(mob, field_id);
  }

  void OnMobHealed([[maybe_unused]] EncounterContext& context,
                   const mob::Mob& mob, const int32_t field_id,
                   [[maybe_unused]] const int64_t amount) override {
    OnBodyHpChanged(mob, field_id);
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!ready_ || !running() || phase_ != PierrePhase::kFight ||
        field_id != cave_) {
      return;
    }
    const std::optional<size_t> body = forms_.OnDie(mob, field_id);
    if (!body) {
      return;
    }
    if (!chaos_) {
      ClearRoom(context, mob, event);
      return;
    }
    if (!split_) {
      if (mob.template_id() != white_) {
        util::LogInfo("[Instance {}] pierre: colour form {} fell to {} "
                      "before the split, no split",
                      context.instance_id(), mob.template_id(),
                      event.last_hitter);
        ClearRoom(context, mob, event);
        return;
      }
      util::LogInfo("[Instance {}] pierre: form {} fell to {} before the "
                    "split, it splits at {} %",
                    context.instance_id(), mob.template_id(), event.last_hitter,
                    split_hp_percent_);
      SplitBody(context, true);
      ScheduleWake();
      return;
    }
    OnLinkedDeath(context, mob, *body, event);
  }

  void OnMobRemoved(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id) override {
    if (!ready_) {
      return;
    }
    const FormRemovalResult removal =
        forms_.OnRemoved(mob.object_id(), field_id);
    if (!running() || phase_ != PierrePhase::kFight) {
      return;
    }
    if (removal.removal == FormRemoval::kDeparted) {
      if (split_) {
        LinkedMobPair::OnBodyLeft(context, forms_, removal.body);
      }
      return;
    }
    if (removal.removal != FormRemoval::kLiveLost) {
      return;
    }
    util::LogWarn("[Instance {}] pierre: form {} (object {}) left tea room "
                  "{} without dying, the run fails",
                  context.instance_id(), mob.template_id(), mob.object_id(),
                  cave_);
    StopFight();
    context.End(EncounterResult::kFailed);
  }

  bool AllowAfterDeadSkill([[maybe_unused]] EncounterContext& context,
                           const mob::Mob& mob, const int32_t field_id,
                           const int32_t skill,
                           [[maybe_unused]] const int32_t level) override {
    return !ready_ || field_id != cave_ || skill != kPierreSplitSkill ||
           !forms_.IsForm(mob.template_id());
  }

  std::optional<FieldPoint> PlaceMobTeleport(
      EncounterContext& context, const mob::Mob& mob, const int32_t field_id,
      [[maybe_unused]] const int32_t skill,
      [[maybe_unused]] const int32_t level) override {
    if (!ready_ || !running() || phase_ != PierrePhase::kFight ||
        field_id != cave_ || !forms_.IsForm(mob.template_id())) {
      return std::nullopt;
    }
    std::array<EncounterUserView, kMaxFieldInstanceMembers> users{};
    const size_t count = context.FindLivingUsers(cave_, users);
    if (count == 0) {
      return std::nullopt;
    }
    const EncounterUserView& target = users[PierrePick(context.rng(), count)];
    int32_t x = target.x;
    if (const std::optional<FieldBounds> bounds =
            context.GetFieldBounds(cave_)) {
      x = std::clamp(x, bounds->left, std::max(bounds->left, bounds->right));
    }
    const std::optional<FootholdPoint> floor =
        GetFootholdUnderneath(*cave_template_, x, target.y);
    const FieldPoint point{.x = x, .y = floor ? floor->y : floor_y_};
    util::LogDebug("[Instance {}] pierre: form {} (object {}) teleports to "
                   "{} at ({}, {})",
                   context.instance_id(), mob.template_id(), mob.object_id(),
                   target.character_id, point.x, point.y);
    return point;
  }

  bool AllowReactorClick(EncounterContext& context,
                         const uint32_t character_id, const int32_t field_id,
                         const EncounterReactorView& reactor) override {
    if (!ready_ || field_id != cave_ || reactor.template_id != box_) {
      return true;
    }
    if (phase_ == PierrePhase::kCleared &&
        context.IsLivingUserIn(cave_, character_id)) {
      return true;
    }
    if (TakeRefusalLog(character_id, context.now())) {
      util::LogDebug("[Instance {}] pierre: click of {} on reactor {} ({}) in "
                     "state {} refused",
                     context.instance_id(), character_id, reactor.object_id,
                     reactor.template_id, reactor.state);
    }
    return false;
  }

  void OnReactorChanged(EncounterContext& context,
                        const EncounterReactorEvent& event) override {
    if (!ready_ || event.field_id != cave_ || event.template_id != box_) {
      return;
    }
    if (event.destroyed || event.state > kPierreBoxShownState) {
      OpenBox(context, event.object_id, event.character_id);
    }
  }

  bool OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id, const int32_t field_id,
                const int32_t signal, const int64_t value) override {
    if (!ready_) {
      return true;
    }
    if (signal != constants::kPierreOpenBoxSignal) {
      util::LogDebug("[Instance {}] pierre: unknown signal {}, ignored",
                     context.instance_id(), signal);
      return true;
    }
    const std::optional<uint32_t> character_id =
        field_id == cave_ ? SignalingUser(context, cave_, value)
                          : std::nullopt;
    OnOpenBoxSignal(context, character_id, field_id, value);
    return true;
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    StopFight();
    if (ready_ && phase_ != PierrePhase::kCleared) {
      util::LogInfo("[Instance {}] pierre: the run ended uncleared",
                    context.instance_id());
    }
  }

 private:
  void ScheduleWake() {
    if (!running() || phase_ != PierrePhase::kFight) {
      return;
    }
    FieldClock::time_point wake = std::min(
        {forms_.NextWake(), linked_.NextWake(), split_retry_at_});
    for (const std::optional<FallingCatcherRain>& rain : hat_rains_) {
      if (rain && rain->running()) {
        wake = std::min(wake, rain->next_wave());
      }
    }
    WakeAt(wake);
  }

  void StopFight() {
    ClearWake();
    forms_.Stop();
    linked_.Reset();
    split_retry_at_ = FieldClock::time_point::max();
    for (std::optional<FallingCatcherRain>& rain : hat_rains_) {
      if (rain) {
        rain->Stop();
      }
    }
  }

  [[nodiscard]] bool SplitReady() const {
    if (!chaos_ || split_) {
      return false;
    }
    const FormBody& body = forms_.body(0);
    return body.used && !body.dead && body.max_hp > 0 &&
           body.hp * kPierrePercent <= split_hp_percent_ * body.max_hp;
  }

  void MarkSplitReady() {
    if (chaos_ && !split_) {
      forms_.SetStepForced(0, SplitReady());
    }
  }

  void OnBodyHpChanged(const mob::Mob& mob, const int32_t field_id) {
    if (!ready_ || field_id != cave_) {
      return;
    }
    forms_.OnDamaged(mob, field_id);
    MarkSplitReady();
    ScheduleWake();
  }

  void StepBodies(EncounterContext& context, const FieldClock::time_point now) {
    MarkSplitReady();
    for (size_t index = 0; index < MobFormCycle::size(); ++index) {
      const bool splits = index == 0 && SplitReady();
      if (splits && split_retry_at_ != FieldClock::time_point::max()) {
        if (now < split_retry_at_) {
          continue;
        }
        split_retry_at_ = FieldClock::time_point::max();
      }
      const FormStep step = forms_.Due(context, index, now);
      if (step == FormStep::kNone) {
        continue;
      }
      if (splits && step == FormStep::kTransform) {
        SplitBody(context, false);
        continue;
      }
      const std::optional<FormStepResult> result =
          forms_.Step(context, index, step, context.rng());
      LogStep(context, result);
      if (result) {
        FireHatRow(context, result->body, now);
        if (result->partner_stepped) {
          RestartHatTimer(context, forms_.body(result->body).partner, now);
        }
      }
    }
  }

  static void LogStep(EncounterContext& context,
                      const std::optional<FormStepResult>& step) {
    if (!step) {
      return;
    }
    util::LogInfo("[Instance {}] pierre: body {} turns from {} to {} at {}/{} "
                  "HP, {} hats",
                  context.instance_id(), step->body, step->from_template,
                  step->to_template, step->hp, step->max_hp, step->hats);
    if (step->partner_stepped) {
      util::LogInfo("[Instance {}] pierre: its partner turns from {} to {} "
                    "with it",
                    context.instance_id(), step->partner_from,
                    step->partner_to);
    }
  }

  void SplitBody(EncounterContext& context, const bool from_death) {
    const FormBody& body = forms_.body(0);
    const int32_t from_template = body.live_template;
    const int64_t max_hp = std::max<int64_t>(body.max_hp, white_hp_);
    const int64_t hp =
        from_death
            ? std::max<int64_t>(max_hp * split_hp_percent_ / kPierrePercent, 1)
            : forms_.CurrentHp(context, 0);
    const size_t placed = forms_.Replace(context, 0, split_homes_, hp,
                                         split_appear_);
    if (placed != split_homes_.size()) {
      split_retry_at_ = context.now() + constants::kFormStepDeferMs;
      util::LogWarn("[Instance {}] pierre: split of form {} not queued, "
                    "retried",
                    context.instance_id(), from_template);
      return;
    }
    split_ = true;
    split_retry_at_ = FieldClock::time_point::max();
    FireHatRow(context, 0, context.now());
    RestartHatTimer(context, 1, context.now());
    linked_.Reset();
    const size_t hats =
        MobFormCycle::CastHats(context, cave_, split_homes_[0]);
    util::LogInfo("[Instance {}] pierre: form {} splits into {} and {} with "
                  "{} HP each{}, {} hats",
                  context.instance_id(), from_template, split_homes_[0],
                  split_homes_[1], hp, from_death ? " after its death" : "",
                  hats);
  }

  void ReviveBodies(EncounterContext& context,
                    const FieldClock::time_point now) {
    const std::optional<LinkRevive> revive = linked_.Step(context, forms_, now);
    if (!revive) {
      return;
    }
    RestartHatTimer(context, static_cast<int32_t>(revive->body), now);
    util::LogInfo("[Instance {}] pierre: body {} revives as {} with {} HP, "
                  "opposite its partner {}",
                  context.instance_id(), revive->body, revive->template_id,
                  revive->hp, revive->partner_template);
  }

  void OnLinkedDeath(EncounterContext& context, const mob::Mob& mob,
                     const size_t body, const mob::MobDeathEvent& event) {
    StopHatRain(body);
    const LinkDeath death =
        linked_.OnDie(context, forms_, body, mob.template_id(), context.now());
    switch (death) {
      case LinkDeath::kRevivePending:
        util::LogInfo("[Instance {}] pierre: form {} (body {}) fell to {}, "
                      "its partner revives it",
                      context.instance_id(), mob.template_id(), body,
                      event.last_hitter);
        break;
      case LinkDeath::kStaysDead:
        util::LogInfo("[Instance {}] pierre: form {} (body {}) fell to {} "
                      "with its partner outside the revive window, it stays "
                      "dead",
                      context.instance_id(), mob.template_id(), body,
                      event.last_hitter);
        break;
      case LinkDeath::kBothDead:
        ClearRoom(context, mob, event);
        return;
      case LinkDeath::kNotLinked:
        if (forms_.AllDead()) {
          ClearRoom(context, mob, event);
          return;
        }
        break;
    }
    ScheduleWake();
  }

  [[nodiscard]] FallingCatcherRain* HatRain(const size_t index) {
    if (index >= hat_rains_.size()) {
      return nullptr;
    }
    std::optional<FallingCatcherRain>& rain = hat_rains_[index];
    return rain ? &*rain : nullptr;
  }

  void FireHatRow(EncounterContext& context, const size_t index,
                  const FieldClock::time_point now) {
    if (FallingCatcherRain* rain = HatRain(index); rain != nullptr) {
      rain->FireNow(context, cave_, now);
    }
  }

  void RestartHatTimer(EncounterContext& context, const int32_t index,
                       const FieldClock::time_point now) {
    if (index < 0) {
      return;
    }
    if (FallingCatcherRain* rain = HatRain(static_cast<size_t>(index));
        rain != nullptr) {
      rain->Start(now, context.rng());
    }
  }

  void StopHatRain(const size_t index) {
    if (FallingCatcherRain* rain = HatRain(index); rain != nullptr) {
      rain->Stop();
    }
  }

  [[nodiscard]] bool TrapsUnderHat(EncounterContext& context,
                                   const user::User& user) {
    util::Rng* rng = context.rng();
    if (rng == nullptr ||
        !rng->RollIfUncertain(hat_trap_percent_,
                              static_cast<int32_t>(kPierrePercent)) ||
        (trap_stat_ && mob::IsMobDiseaseActive(user.buffs().temporary_stats(),
                                               *trap_stat_, context.now()))) {
      return false;
    }
    if (!context.ApplyUserDisease(cave_, user.character_id(), kPierreTrapSkill,
                                  hat_trap_level_, true, false)) {
      util::LogWarn("[Instance {}] pierre: hat trap on {} not queued",
                    context.instance_id(), user.character_id());
      return false;
    }
    util::LogInfo("[Instance {}] pierre: hat traps {} ({}/{})",
                  context.instance_id(), user.character_id(),
                  kPierreTrapSkill, hat_trap_level_);
    return true;
  }

  void FireHats(EncounterContext& context, const FieldClock::time_point now) {
    for (std::optional<FallingCatcherRain>& rain : hat_rains_) {
      if (rain && rain->running() && now >= rain->next_wave()) {
        rain->Fire(context, cave_, now);
      }
    }
  }

  [[nodiscard]] bool TakeRefusalLog(const uint32_t character_id,
                                    const FieldClock::time_point now) {
    auto slot = std::ranges::find(refusal_logs_, character_id,
                                  &PierreRefusalLog::character_id);
    if (slot != refusal_logs_.end()) {
      if (now - slot->at < kPierreRefusalLogEvery) {
        return false;
      }
      slot->at = now;
      return true;
    }
    slot = std::ranges::min_element(refusal_logs_, {}, &PierreRefusalLog::at);
    *slot = {.character_id = character_id, .at = now};
    return true;
  }

  void OnOpenBoxSignal(EncounterContext& context,
                       const std::optional<uint32_t> character_id,
                       const int32_t field_id, const int64_t value) {
    if (!character_id || phase_ != PierrePhase::kCleared) {
      util::LogDebug("[Instance {}] pierre: box signal from field {} naming "
                     "{} ignored, pierre is not down or the user is no "
                     "living user in the tea room",
                     context.instance_id(), field_id, value);
      return;
    }
    std::array<EncounterReactorView, 1> boxes{};
    if (context.FindReactors(cave_, box_, boxes) == 0 ||
        boxes[0].state <= kPierreBoxShownState) {
      util::LogDebug("[Instance {}] pierre: box signal from {} but no box {} "
                     "is open in tea room {}, ignored",
                     context.instance_id(), *character_id, box_, cave_);
      return;
    }
    OpenBox(context, boxes[0].object_id, *character_id);
  }

  void OpenBox(EncounterContext& context, const ObjectId box_id,
               const uint32_t character_id) {
    if (phase_ != PierrePhase::kCleared || box_opened_) {
      return;
    }
    if (!context.DropReactorReward(cave_, box_id)) {
      util::LogWarn("[Instance {}] pierre: drop of box {} not queued",
                    context.instance_id(), box_id);
      return;
    }
    box_opened_ = true;
    util::LogInfo("[Instance {}] pierre: {} opened box {} ({}) in tea room "
                  "{}, its reward drops",
                  context.instance_id(), character_id, box_id, box_, cave_);
  }

  void ClearRoom(EncounterContext& context, const mob::Mob& last,
                 const mob::MobDeathEvent& event) {
    std::array<EncounterLeftover, kMaxFormCycleTemplates> leftovers{};
    for (size_t index = 0; index < form_count_; ++index) {
      leftovers[index] = EncounterLeftover{.field_id = cave_,
                                           .template_id = forms_list_[index],
                                           .leave = mob::MobLeaveType::kDie};
    }
    Clear(context, std::span(leftovers).first(form_count_), {});
    StopFight();
    for (const int32_t skill : std::span(hat_skills_).first(hat_skill_count_)) {
      context.CancelUserDisease(cave_, kPierreEveryUser, skill);
    }
    if (!context.SetReactorState(cave_, box_name_, kPierreBoxShownState)) {
      util::LogWarn("[Instance {}] pierre: box '{}' not revealed",
                    context.instance_id(), box_name_);
    }
    phase_ = PierrePhase::kCleared;
    util::LogInfo("[Instance {}] pierre: form {} fell to {} in tea room {}, "
                  "cleared",
                  context.instance_id(), last.template_id(), event.last_hitter,
                  cave_);
  }

  [[nodiscard]] bool Prepare(EncounterContext& context) {
    return ReadParams(context) && PrepareFields(context) &&
           PrepareForms(context) && PrepareHats(context) &&
           PrepareReactors(context) && PrepareFloor(context) &&
           PrepareLine(context);
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    return ReadParam(context, kPierreGardenParam, garden_) &&
           ReadParam(context, kPierreCaveParam, cave_) &&
           ReadParam(context, kPierreWhiteParam, white_) &&
           ReadParam(context, kPierreBoxParam, box_) &&
           ReadParam(context, kPierreEntryItemParam, entry_item_) &&
           ReadParam(context, kPierreSpawnXParam, spawn_x_) &&
           ReadParam(context, kPierreEntryLineParam, entry_line_ms_) &&
           ReadParam(context, kPierreHatIntervalMinParam,
                     hat_plan_.interval_ms) &&
           ReadParam(context, kPierreHatIntervalMaxParam,
                     hat_plan_.interval_max_ms) &&
           ReadParam(context, kPierreHatSpacingParam, hat_plan_.spacing) &&
           ReadParam(context, kPierreHatDamageParam, hat_damage_percent_) &&
           ReadParam(context, kPierreHatTrapPercentParam, hat_trap_percent_) &&
           ReadParam(context, kPierreHatTrapLevelParam, hat_trap_level_);
  }

  [[nodiscard]] bool PrepareFields(EncounterContext& context) {
    const wz::FieldInfo& fields = wz::FieldInfo::Get();
    if (garden_ != context.entry_field_id() ||
        fields.GetField(garden_) == nullptr) {
      FailStart(context, std::format("the garden {} is not the entry field {}",
                                     garden_, context.entry_field_id()));
      return false;
    }
    cave_template_ = fields.GetField(cave_);
    if (cave_template_ == nullptr || cave_ == garden_ ||
        !IsInstanceField(context, cave_)) {
      FailStart(context, std::format("the tea room {} is no listed Map.wz "
                                     "field beside the garden",
                                     cave_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool AddForm(EncounterContext& context,
                             const int32_t template_id) {
    const std::span<const int32_t> known =
        std::span(forms_list_).first(form_count_);
    if (template_id == 0 || std::ranges::contains(known, template_id)) {
      return true;
    }
    if (form_count_ == forms_list_.size()) {
      FailStart(context, std::format("form {} passes the {} forms a run "
                                     "holds",
                                     template_id, forms_list_.size()));
      return false;
    }
    forms_list_[form_count_++] = template_id;
    return true;
  }

  [[nodiscard]] bool AddFormWithTargets(EncounterContext& context,
                                        const wz::MobTemplate& mob) {
    const wz::MobTransInfo* trans = mob.trans();
    if (trans == nullptr || trans->target_count == 0) {
      FailStart(context, std::format("form {} has no Mob.wz trans targets",
                                     mob.template_id()));
      return false;
    }
    if (!AddForm(context, mob.template_id())) {
      return false;
    }
    for (const int32_t target : trans->target_list()) {
      if (!AddForm(context, target)) {
        return false;
      }
    }
    for (const wz::MobSkillRef& hat : trans->skill_list()) {
      if (mob::GetUsableDiseaseLevel(hat.skill, hat.level) == nullptr) {
        FailStart(context, std::format("the hat {}/{} of form {} is no usable "
                                       "disease level",
                                       hat.skill, hat.level,
                                       mob.template_id()));
        return false;
      }
      if (!std::ranges::contains(std::span(hat_skills_).first(hat_skill_count_),
                                 hat.skill)) {
        if (hat_skill_count_ == hat_skills_.size()) {
          FailStart(context,
                    std::format("form {} names more than {} hat skills",
                                mob.template_id(), hat_skills_.size()));
          return false;
        }
        hat_skills_[hat_skill_count_++] = hat.skill;
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareForms(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    const wz::MobTemplate* white = mobs.GetMobTemplate(white_);
    if (white == nullptr || !AddFormWithTargets(context, *white)) {
      if (white == nullptr) {
        FailStart(context,
                  std::format("the white {} is no Mob.wz template", white_));
      }
      return false;
    }
    white_hp_ = MobFullHp(*white);
    const wz::MobSkillInfo* split = FindPierreSplit(*white);
    chaos_ = split != nullptr;
    if (!chaos_ && PierreHasLinkedTarget(*white)) {
      FailStart(context, std::format("the white {} turns into linked forms "
                                     "but has no afterDead {} split",
                                     white_, kPierreSplitSkill));
      return false;
    }
    if (chaos_ && !PrepareSplit(context, *split)) {
      return false;
    }
    forms_ = MobFormCycle(std::span(forms_list_).first(form_count_));
    return true;
  }

  [[nodiscard]] bool PrepareSplit(EncounterContext& context,
                                  const wz::MobSkillInfo& split) {
    const wz::MobSkillLevelData* data =
        wz::SkillInfo::Get().GetMobSkillLevelData(split.skill, split.level);
    if (data == nullptr || data->summons.size() != split_homes_.size() ||
        data->GetHpBelow() <= 0 || data->GetHpBelow() > kPierrePercent) {
      FailStart(context, std::format("the split {}/{} of white {} summons no "
                                     "{} forms under an HP percent",
                                     split.skill, split.level, white_,
                                     split_homes_.size()));
      return false;
    }
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    for (size_t index = 0; index < split_homes_.size(); ++index) {
      const int32_t home = data->summons[index];
      const wz::MobTemplate* mob = mobs.GetMobTemplate(home);
      const wz::MobLinkInfo* link = mob != nullptr ? mob->link_mob() : nullptr;
      if (mob == nullptr || link == nullptr || !link->link_revive) {
        FailStart(context, std::format("the split form {} has no Mob.wz "
                                       "linkMob that revives",
                                       home));
        return false;
      }
      if (!AddFormWithTargets(context, *mob) || !AddForm(context, link->mob)) {
        return false;
      }
      split_homes_[index] = home;
    }
    split_hp_percent_ = data->GetHpBelow();
    split_appear_ = PierreSplitAppear(*data);
    return true;
  }

  [[nodiscard]] bool PrepareHats(EncounterContext& context) {
    hat_plan_.effect = constants::kPierreHatEffect;
    hat_plan_.layout = FallingCatcherLayout::kLattice;
    if (mob::GetUsableDiseaseLevel(kPierreTrapSkill, hat_trap_level_) ==
        nullptr) {
      FailStart(context, std::format("the hat trap {}/{} is no usable "
                                     "disease level",
                                     kPierreTrapSkill, hat_trap_level_));
      return false;
    }
    trap_stat_ = mob::GetMobDiseaseStat(kPierreTrapSkill);
    for (std::optional<FallingCatcherRain>& rain : hat_rains_) {
      std::expected<FallingCatcherRain, std::string> built =
          FallingCatcherRain::Build(hat_plan_, *cave_template_);
      if (!built) {
        FailStart(context, std::format("the falling hats: {}", built.error()));
        return false;
      }
      rain = *built;
    }
    return true;
  }

  [[nodiscard]] bool PrepareReactors(EncounterContext& context) {
    if (wz::ReactorInfo::Get().GetReactorTemplate(box_) == nullptr) {
      FailStart(context,
                std::format("the box {} is no Reactor.wz template", box_));
      return false;
    }
    const wz::FieldReactor* box = FindPierreReactor(*cave_template_, box_);
    if (box == nullptr || box->name.empty()) {
      FailStart(context, std::format("the tea room {} places no named box {}",
                                     cave_, box_));
      return false;
    }
    box_name_ = box->name;
    return true;
  }

  [[nodiscard]] bool PrepareFloor(EncounterContext& context) {
    const wz::Portal* entry =
        cave_template_->GetPortalByName(kPierreEntryPortal);
    const std::optional<FootholdPoint> floor =
        entry != nullptr ? GetSpawnFloor(*cave_template_, spawn_x_, entry->y)
                         : std::nullopt;
    if (!floor) {
      FailStart(context, std::format("the tea room {} has no '{}' portal or "
                                     "no floor under x {}",
                                     cave_, kPierreEntryPortal, spawn_x_));
      return false;
    }
    floor_y_ = floor->y;
    return true;
  }

  [[nodiscard]] bool PrepareLine(EncounterContext& context) {
    if (!IsBlowWeatherItem(entry_item_)) {
      FailStart(context,
                std::format("the {} {} is no 512 weather item with a path",
                            kPierreEntryItemParam.key, entry_item_));
      return false;
    }
    return true;
  }

  bool ready_ = false;
  bool chaos_ = false;
  bool split_ = false;
  bool box_opened_ = false;
  PierrePhase phase_ = PierrePhase::kGarden;
  int32_t garden_ = 0;
  int32_t cave_ = 0;
  const wz::FieldTemplate* cave_template_ = nullptr;
  int32_t white_ = 0;
  int64_t white_hp_ = 0;
  int32_t box_ = 0;
  std::string_view box_name_;
  int32_t entry_item_ = 0;
  int32_t entry_line_ms_ = 0;
  int32_t spawn_x_ = 0;
  int32_t floor_y_ = 0;
  FallingCatcherRainPlan hat_plan_;
  int32_t hat_damage_percent_ = 0;
  int32_t hat_trap_percent_ = 0;
  int32_t hat_trap_level_ = 0;
  std::optional<stat::CharacterTemporaryStat> trap_stat_;
  std::array<std::optional<FallingCatcherRain>, constants::kMaxFormBodies>
      hat_rains_;
  int64_t split_hp_percent_ = 0;
  std::array<int32_t, constants::kMaxFormBodies> split_homes_{};
  mob::MobAppearType split_appear_ = mob::MobAppearType::kRegen;
  std::array<int32_t, kMaxFormCycleTemplates> forms_list_{};
  size_t form_count_ = 0;
  std::array<int32_t, kPierreMaxHatSkills> hat_skills_{};
  size_t hat_skill_count_ = 0;
  FieldClock::time_point split_retry_at_ = FieldClock::time_point::max();
  MobFormCycle forms_;
  LinkedMobPair linked_;
  std::array<PierreRefusalLog, kPierreRefusalLogSlots> refusal_logs_{};
};

}

LONEMS_ENCOUNTER(PierreEncounter, kPierreNormalGarden, kPierreChaosGarden);

}
