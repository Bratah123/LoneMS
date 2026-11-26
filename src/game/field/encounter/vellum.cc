#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "game/constants/boss/boss_constants.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/encounter/falling_catcher_rain.h"
#include "game/field/field_data.h"
#include "game/field/object_slots.h"
#include "game/field/pool/falling_catcher_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/reactor_info.h"
#include "wz/skill_info.h"
#include "wz/wz_package.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kVellumNormalGarden = 105200400;
constexpr int32_t kVellumChaosGarden = 105200800;
constexpr std::string_view kVellumStoneEffect = "DropStone";
constexpr std::string_view kVellumAltarIdleState = "0";
constexpr std::string_view kVellumAltarHitAnimation = "hit";
constexpr std::string_view kVellumFrameDelay = "delay";
constexpr int32_t kVellumMissingFrameDelay = -1;
constexpr int32_t kVellumNoAttackGate = -1;
constexpr size_t kVellumGateCount = 3;
constexpr size_t kVellumMaxBlockableAttacks = 32;
constexpr uint8_t kVellumFullHpPercent = 100;
constexpr int64_t kVellumMaxHpPercent = 100;
constexpr int64_t kVellumMaxTemplateId = std::numeric_limits<int32_t>::max();
constexpr int64_t kVellumMaxTailCap = 32;
constexpr int64_t kVellumMinStoneIntervalMs = 1000;
constexpr int64_t kVellumMaxStoneIntervalMs = 600'000;
constexpr int64_t kVellumMaxStoneSpacing = 4000;
constexpr int64_t kVellumMaxMobSkillLevel = std::numeric_limits<uint8_t>::max();
constexpr int64_t kVellumMinWeatherMs = 1000;
constexpr int64_t kVellumMaxWeatherMs = 60'000;
constexpr int64_t kVellumStoneLayoutRandom = 0;
constexpr int64_t kVellumStoneLayoutRow = 1;
constexpr std::chrono::milliseconds kVellumRetryDelay{1000};
constexpr std::chrono::milliseconds kVellumDeepBreathCommandWait =
    constants::kMobSkillCommandTimeout + std::chrono::seconds(1);

constexpr std::string_view kVellumSummonText =
    "You ignore my warnings?! I will show you no mercy!";
constexpr std::string_view kVellumDeepBreathText =
    "Vellum is taking a deep breath.";

constexpr EncounterParamSpec MakeVellumTemplateParam(const std::string_view key,
                                                     const int64_t low) {
  return RequiredParam(key, low, kVellumMaxTemplateId);
}

constexpr EncounterParamSpec MakeVellumPercentParam(
    const std::string_view key) {
  return OptionalParam(key, 0, kVellumMaxHpPercent, 0);
}

constexpr EncounterParamSpec MakeVellumGateAttackParam(
    const std::string_view key) {
  return OptionalParam(key, kVellumNoAttackGate,
                       static_cast<int64_t>(kVellumMaxBlockableAttacks) - 1,
                       kVellumNoAttackGate);
}

constexpr EncounterParamSpec MakeVellumStoneCountParam(
    const std::string_view key) {
  return RequiredParam(key, 1, static_cast<int64_t>(kMaxFallingCatcherPoints));
}

constexpr EncounterParamSpec kVellumGardenParam =
    MakeVellumTemplateParam("garden", 1);
constexpr EncounterParamSpec kVellumCaveParam =
    MakeVellumTemplateParam("cave", 1);
constexpr EncounterParamSpec kVellumBossParam =
    MakeVellumTemplateParam("boss", 1);
constexpr EncounterParamSpec kVellumTailParam =
    MakeVellumTemplateParam("tail", 0);
constexpr EncounterParamSpec kVellumAltarParam =
    MakeVellumTemplateParam("altar", 1);
constexpr EncounterParamSpec kVellumWeatherItemParam =
    MakeVellumTemplateParam("weatherItem", 1);
constexpr EncounterParamSpec kVellumWeatherMsParam =
    RequiredParam("weatherMs", kVellumMinWeatherMs, kVellumMaxWeatherMs);
constexpr EncounterParamSpec kVellumTailCapParam =
    RequiredParam("tailCap", 0, kVellumMaxTailCap);
constexpr EncounterParamSpec kVellumStoneIntervalParam = RequiredParam(
    "stoneIntervalMs", kVellumMinStoneIntervalMs, kVellumMaxStoneIntervalMs);
constexpr EncounterParamSpec kVellumStoneCountMinParam =
    MakeVellumStoneCountParam("stoneCountMin");
constexpr EncounterParamSpec kVellumStoneCountMaxParam =
    MakeVellumStoneCountParam("stoneCountMax");
constexpr EncounterParamSpec kVellumStoneLayoutParam = RequiredParam(
    "stoneLayout", kVellumStoneLayoutRandom, kVellumStoneLayoutRow);
constexpr EncounterParamSpec kVellumStoneSlotsParam = OptionalParam(
    "stoneSlots", 0, static_cast<int64_t>(kMaxFallingCatcherPoints), 0);
constexpr EncounterParamSpec kVellumStoneSpacingParam =
    OptionalParam("stoneSpacing", 0, kVellumMaxStoneSpacing, 0);
constexpr EncounterParamSpec kVellumStoneStunSkillParam =
    MakeVellumTemplateParam("stoneStunSkill", 1);
constexpr EncounterParamSpec kVellumStoneStunLevelParam =
    RequiredParam("stoneStunLevel", 1, kVellumMaxMobSkillLevel);
constexpr EncounterParamSpec kVellumDeepBreathLevelParam =
    OptionalParam("deepBreathLevel", 0, kVellumMaxMobSkillLevel, 0);
constexpr EncounterParamSpec kVellumDeepBreathHpParam =
    MakeVellumPercentParam("deepBreathHp");

constexpr std::array<EncounterParamSpec, kVellumGateCount>
    kVellumGateAttackParams = {MakeVellumGateAttackParam("gate1Attack"),
                               MakeVellumGateAttackParam("gate2Attack"),
                               MakeVellumGateAttackParam("gate3Attack")};
constexpr std::array<EncounterParamSpec, kVellumGateCount>
    kVellumGateHpParams = {MakeVellumPercentParam("gate1Hp"),
                           MakeVellumPercentParam("gate2Hp"),
                           MakeVellumPercentParam("gate3Hp")};

enum class VellumPhase : uint8_t {
  kAltar,
  kSummoning,
  kFight,
};

struct VellumAttackGate {
  int32_t attack = kVellumNoAttackGate;
  int32_t hp_percent = 0;
};

[[nodiscard]] bool IsVellumSummonSkill(const int32_t skill) {
  return skill == mob::MobSkillIdValue(mob::MobSkillId::kSummon) ||
         skill == mob::MobSkillIdValue(mob::MobSkillId::kSummon2);
}

[[nodiscard]] std::optional<int32_t> VellumAltarSummonDelayMs(
    const wz::ReactorTemplate& altar) {
  const wz::WzProperty hit =
      altar.property()[kVellumAltarIdleState][kVellumAltarHitAnimation];
  if (!hit || hit.child_count() == 0) {
    return std::nullopt;
  }
  int64_t total = 0;
  for (const wz::WzProperty frame : hit) {
    const int32_t delay =
        frame.GetInt(kVellumFrameDelay, kVellumMissingFrameDelay);
    if (delay < 0) {
      return std::nullopt;
    }
    total += delay;
  }
  if (total <= 0 || !std::in_range<int32_t>(total)) {
    return std::nullopt;
  }
  return static_cast<int32_t>(total);
}

[[nodiscard]] const wz::FieldReactor* FindVellumAltarPlacement(
    const wz::FieldTemplate& cave, const int32_t altar) {
  const std::span<const wz::FieldReactor> reactors = cave.reactors();
  const auto found =
      std::ranges::find(reactors, altar, &wz::FieldReactor::id);
  return found != reactors.end() ? &*found : nullptr;
}

class VellumEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    ready_ = true;
    util::LogInfo(
        "[Instance {}] vellum: garden {}, cave {}, boss {} (appear {}) rises "
        "{} ms after altar {} at ({}, {}), tail {} capped at {}, stones every "
        "{} ms ({} to {}, layout {}), attack block {:#x}, deep breath {}",
        context.instance_id(), garden_, cave_, boss_template_,
        static_cast<int32_t>(boss_appear_), summon_delay_.count(), altar_,
        altar_x_, altar_floor_y_, tail_, tail_cap_, stone_plan_.interval_ms,
        stone_plan_.count_min, stone_plan_.count_max,
        static_cast<int32_t>(stone_plan_.layout),
        BlockedAttacks(kVellumFullHpPercent),
        deep_breath_level_ != 0
            ? std::format("{}/{} at {}% every {} ms", deep_breath_skill_,
                          deep_breath_level_, deep_breath_hp_,
                          deep_breath_interval_.count())
            : std::string("off"));
  }

  void OnUpdate(EncounterContext& context) override {
    if (!ready_ || !running()) {
      return;
    }
    const FieldClock::time_point now = context.now();
    if (phase_ == VellumPhase::kSummoning && now >= summon_at_) {
      Rise(context, now);
    } else if (phase_ == VellumPhase::kFight) {
      FireStones(context, now);
      UpdateDeepBreath(context, now);
    }
    ScheduleWake();
  }

  bool OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id, const int32_t field_id,
                const int32_t signal, const int64_t value) override {
    if (!ready_ || !running()) {
      return true;
    }
    if (signal != constants::kVellumSummonSignal) {
      util::LogDebug("[Instance {}] vellum: unknown signal {}, ignored",
                     context.instance_id(), signal);
      return true;
    }
    OnSummonSignal(context, field_id, value);
    return true;
  }

  void OnReactorChanged(EncounterContext& context,
                        const EncounterReactorEvent& event) override {
    if (!ready_ || !running() || phase_ != VellumPhase::kAltar ||
        event.field_id != cave_ || event.template_id != altar_ ||
        !event.destroyed || event.character_id == 0) {
      return;
    }
    OnSummonSignal(context, cave_, event.character_id);
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running() || field_id != cave_ ||
        phase_ != VellumPhase::kFight || boss_mob_id_ != 0 ||
        mob.template_id() != boss_template_) {
      return;
    }
    boss_mob_id_ = mob.object_id();
    lowest_hp_percent_ = kVellumFullHpPercent;
    deep_breath_ready_at_ = context.now();
    SendAttackBlock(context);
    util::LogInfo("[Instance {}] vellum: boss {} is object {} in cave {}",
                  context.instance_id(), boss_template_, boss_mob_id_, cave_);
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (!IsLiveBoss(mob, field_id) ||
        event.hp_percent_after >= lowest_hp_percent_) {
      return;
    }
    const bool deep_breath_was_open = DeepBreathOpen();
    lowest_hp_percent_ = event.hp_percent_after;
    SendAttackBlock(context);
    if (!deep_breath_was_open && DeepBreathOpen()) {
      util::LogInfo("[Instance {}] vellum: boss at {}% HP, deep breath opens",
                    context.instance_id(), lowest_hp_percent_);
      WakeAt(std::max(deep_breath_ready_at_, context.now()));
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!IsLiveBoss(mob, field_id)) {
      return;
    }
    ClearCave(context, event);
  }

  void OnMobSkillUsed(EncounterContext& context, const mob::Mob& caster,
                      const int32_t field_id, const int32_t skill,
                      const int32_t level) override {
    if (!IsLiveBoss(caster, field_id) || deep_breath_level_ == 0 ||
        skill != deep_breath_skill_ || level != deep_breath_level_) {
      return;
    }
    deep_breath_ready_at_ = context.now() + deep_breath_interval_;
    WakeAt(deep_breath_ready_at_);
    if (!context.BlowWeather(cave_, weather_item_, kVellumDeepBreathText,
                             weather_ms_)) {
      util::LogWarn("[Instance {}] vellum: deep breath line not queued",
                    context.instance_id());
    }
    util::LogInfo("[Instance {}] vellum: deep breath {}/{} cast, next in {} ms",
                  context.instance_id(), skill, level,
                  deep_breath_interval_.count());
  }

  bool AllowCallSkill(EncounterContext& context, const mob::Mob& caster,
                      const int32_t field_id, const int32_t skill,
                      const int32_t level) override {
    if (!IsVellumSummonSkill(skill)) {
      return running();
    }
    if (!ready_ || !running() || field_id != cave_ || tail_ == 0) {
      return running();
    }
    const size_t tails = context.CountMobs(cave_, tail_);
    if (std::cmp_greater_equal(tails, tail_cap_)) {
      util::LogDebug(
          "[Instance {}] vellum: call skill {}/{} of {} refused, {} of {} "
          "tails alive",
          context.instance_id(), skill, level, caster.object_id(), tails,
          tail_cap_);
      return false;
    }
    return true;
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    ClearWake();
    if (!ready_) {
      return;
    }
    StopStones();
    util::LogInfo("[Instance {}] vellum: the run ended uncleared",
                  context.instance_id());
  }

 private:
  [[nodiscard]] bool IsLiveBoss(const mob::Mob& mob,
                                const int32_t field_id) const {
    return ready_ && running() && field_id == cave_ && boss_mob_id_ != 0 &&
           mob.object_id() == boss_mob_id_;
  }

  [[nodiscard]] bool DeepBreathOpen() const {
    return deep_breath_level_ != 0 && boss_mob_id_ != 0 &&
           std::cmp_less_equal(lowest_hp_percent_, deep_breath_hp_);
  }

  [[nodiscard]] uint32_t BlockedAttacks(const uint8_t hp_percent) const {
    uint32_t mask = 0;
    for (const VellumAttackGate& gate : gates_) {
      if (gate.attack != kVellumNoAttackGate &&
          std::cmp_greater(hp_percent, gate.hp_percent)) {
        mask |= uint32_t{1} << static_cast<uint32_t>(gate.attack);
      }
    }
    return mask;
  }

  void SendAttackBlock(EncounterContext& context) {
    const uint32_t mask = BlockedAttacks(lowest_hp_percent_);
    if (mask == sent_attack_block_) {
      return;
    }
    if (!context.SetMobAttackBlock(cave_, boss_mob_id_, mask)) {
      util::LogWarn("[Instance {}] vellum: attack block {:#x} not queued",
                    context.instance_id(), mask);
      return;
    }
    util::LogInfo("[Instance {}] vellum: boss at {}% HP, attack block {:#x} "
                  "(was {:#x})",
                  context.instance_id(), lowest_hp_percent_, mask,
                  sent_attack_block_);
    sent_attack_block_ = mask;
  }

  void ScheduleWake() {
    if (phase_ == VellumPhase::kSummoning) {
      WakeAt(summon_at_);
      return;
    }
    if (phase_ != VellumPhase::kFight) {
      return;
    }
    if (stones_ && stones_->running()) {
      WakeAt(stones_->next_wave());
    }
    if (DeepBreathOpen()) {
      WakeAt(deep_breath_ready_at_);
    }
  }

  void OnSummonSignal(EncounterContext& context, const int32_t field_id,
                      const int64_t value) {
    const std::optional<uint32_t> character_id =
        field_id == cave_ ? SignalingUser(context, cave_, value) : std::nullopt;
    if (!character_id) {
      util::LogDebug(
          "[Instance {}] vellum: summon from field {} names {}, who is no "
          "living user in the cave, ignored",
          context.instance_id(), field_id, value);
      return;
    }
    if (phase_ != VellumPhase::kAltar) {
      util::LogDebug(
          "[Instance {}] vellum: {} touched the altar again, the summon was "
          "already asked for",
          context.instance_id(), *character_id);
      return;
    }
    phase_ = VellumPhase::kSummoning;
    summon_at_ = context.now() + summon_delay_;
    WakeAt(summon_at_);
    if (!context.BlowWeather(cave_, weather_item_, kVellumSummonText,
                             weather_ms_)) {
      util::LogWarn("[Instance {}] vellum: summon line not queued",
                    context.instance_id());
    }
    util::LogInfo("[Instance {}] vellum: {} woke the altar, boss {} rises in "
                  "{} ms",
                  context.instance_id(), *character_id, boss_template_,
                  summon_delay_.count());
  }

  void Rise(EncounterContext& context, const FieldClock::time_point now) {
    if (!context.SpawnMob(cave_, boss_template_, altar_x_, altar_floor_y_,
                          boss_appear_, 0, 0)) {
      util::LogWarn("[Instance {}] vellum: boss {} not queued, retried",
                    context.instance_id(), boss_template_);
      summon_at_ = now + kVellumRetryDelay;
      return;
    }
    phase_ = VellumPhase::kFight;
    if (stones_) {
      stones_->Start(now, context.rng());
    }
    util::LogInfo("[Instance {}] vellum: boss {} rises at ({}, {}) in cave {}",
                  context.instance_id(), boss_template_, altar_x_,
                  altar_floor_y_, cave_);
  }

  void FireStones(EncounterContext& context, const FieldClock::time_point now) {
    if (!stones_ || !stones_->running() || now < stones_->next_wave()) {
      return;
    }
    stones_->Fire(context, cave_, now);
  }

  void StopStones() {
    if (stones_) {
      stones_->Stop();
    }
  }

  void UpdateDeepBreath(EncounterContext& context,
                        const FieldClock::time_point now) {
    if (!DeepBreathOpen() || now < deep_breath_ready_at_) {
      return;
    }
    const std::optional<mob::MobView> boss =
        context.GetMob(cave_, boss_mob_id_);
    if (!boss || !boss->alive) {
      return;
    }
    if (boss->skill_pending || boss->controller == 0 || boss->cast_disabled) {
      deep_breath_ready_at_ = now + kVellumRetryDelay;
      return;
    }
    if (!context.RunMobAction(cave_, boss_mob_id_,
                              mob::CommandSkillAction{
                                  .slot = deep_breath_slot_,
                                  .scripted = true})) {
      util::LogWarn("[Instance {}] vellum: deep breath command not queued",
                    context.instance_id());
      deep_breath_ready_at_ = now + kVellumRetryDelay;
      return;
    }
    deep_breath_ready_at_ = now + kVellumDeepBreathCommandWait;
    util::LogInfo(
        "[Instance {}] vellum: deep breath {}/{} commanded on controller {} at "
        "{}% HP",
        context.instance_id(), deep_breath_skill_, deep_breath_level_,
        boss->controller, boss->hp_percent);
  }

  void ClearCave(EncounterContext& context, const mob::MobDeathEvent& event) {
    StopStones();
    const std::array leftovers = {EncounterLeftover{
        .field_id = cave_,
        .template_id = tail_,
        .leave = mob::MobLeaveType::kDie}};
    const size_t leftover_count = tail_ != 0 ? leftovers.size() : 0;
    Clear(context, std::span(leftovers).first(leftover_count), {});
    ClearWake();
    util::LogInfo("[Instance {}] vellum: boss {} fell to {}, cleared",
                  context.instance_id(), boss_template_, event.last_hitter);
  }

  [[nodiscard]] bool Prepare(EncounterContext& context) {
    return ReadParams(context) && PrepareFields(context) &&
           PrepareMobs(context) && PrepareAltar(context) &&
           PrepareGates(context) && PrepareDeepBreath(context) &&
           PrepareStones(context) && PrepareWeather(context);
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    int64_t tail_cap = 0;
    int64_t weather_ms = 0;
    int64_t layout = 0;
    if (!ReadParam(context, kVellumGardenParam, garden_) ||
        !ReadParam(context, kVellumCaveParam, cave_) ||
        !ReadParam(context, kVellumBossParam, boss_template_) ||
        !ReadParam(context, kVellumTailParam, tail_) ||
        !ReadParam(context, kVellumTailCapParam, tail_cap) ||
        !ReadParam(context, kVellumAltarParam, altar_) ||
        !ReadParam(context, kVellumWeatherItemParam, weather_item_) ||
        !ReadParam(context, kVellumWeatherMsParam, weather_ms) ||
        !ReadParam(context, kVellumStoneIntervalParam,
                   stone_plan_.interval_ms) ||
        !ReadParam(context, kVellumStoneCountMinParam, stone_plan_.count_min) ||
        !ReadParam(context, kVellumStoneCountMaxParam, stone_plan_.count_max) ||
        !ReadParam(context, kVellumStoneLayoutParam, layout) ||
        !ReadParam(context, kVellumStoneSlotsParam, stone_plan_.slots) ||
        !ReadParam(context, kVellumStoneSpacingParam, stone_plan_.spacing) ||
        !ReadParam(context, kVellumStoneStunSkillParam,
                   stone_plan_.hit.skill) ||
        !ReadParam(context, kVellumStoneStunLevelParam,
                   stone_plan_.hit.level) ||
        !ReadParam(context, kVellumDeepBreathLevelParam, deep_breath_level_) ||
        !ReadParam(context, kVellumDeepBreathHpParam, deep_breath_hp_)) {
      return false;
    }
    for (size_t index = 0; index < kVellumGateCount; ++index) {
      if (!ReadParam(context, kVellumGateAttackParams[index],
                     gates_[index].attack) ||
          !ReadParam(context, kVellumGateHpParams[index],
                     gates_[index].hp_percent)) {
        return false;
      }
    }
    tail_cap_ = static_cast<size_t>(tail_cap);
    weather_ms_ = static_cast<int32_t>(weather_ms);
    stone_plan_.layout = layout == kVellumStoneLayoutRow
                             ? FallingCatcherLayout::kRow
                             : FallingCatcherLayout::kRandom;
    stone_plan_.effect = kVellumStoneEffect;
    return true;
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
      FailStart(context, std::format("the cave {} is no listed Map.wz field "
                                     "beside the garden",
                                     cave_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareMobs(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    boss_ = mobs.GetMobTemplate(boss_template_);
    if (boss_ == nullptr) {
      FailStart(context,
                std::format("the boss {} is no Mob.wz template",
                            boss_template_));
      return false;
    }
    const int32_t summon_type = boss_->summon_type();
    if (summon_type <= 0 || !std::in_range<int8_t>(summon_type)) {
      FailStart(context, std::format("the boss {} has no usable summonType "
                                     "({})",
                                     boss_template_, summon_type));
      return false;
    }
    boss_appear_ = static_cast<mob::MobAppearType>(summon_type);
    if (tail_ != 0 && mobs.GetMobTemplate(tail_) == nullptr) {
      FailStart(context,
                std::format("the tail {} is no Mob.wz template", tail_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareAltar(EncounterContext& context) {
    const wz::ReactorTemplate* altar =
        wz::ReactorInfo::Get().GetReactorTemplate(altar_);
    if (altar == nullptr) {
      FailStart(context,
                std::format("the altar {} is no Reactor.wz template", altar_));
      return false;
    }
    const std::optional<int32_t> delay_ms = VellumAltarSummonDelayMs(*altar);
    if (!delay_ms) {
      FailStart(context, std::format("the altar {} has no timed state {} {} "
                                     "animation",
                                     altar_, kVellumAltarIdleState,
                                     kVellumAltarHitAnimation));
      return false;
    }
    summon_delay_ = std::chrono::milliseconds(*delay_ms);
    const wz::FieldReactor* placement =
        FindVellumAltarPlacement(*cave_template_, altar_);
    if (placement == nullptr) {
      FailStart(context, std::format("the cave {} places no altar {}", cave_,
                                     altar_));
      return false;
    }
    const std::optional<FootholdPoint> floor =
        GetSpawnFloor(*cave_template_, placement->x, placement->y);
    if (!floor) {
      FailStart(context,
                std::format("the cave {} has no floor under the altar at ({}, "
                            "{})",
                            cave_, placement->x, placement->y));
      return false;
    }
    altar_x_ = placement->x;
    altar_floor_y_ = floor->y;
    return true;
  }

  [[nodiscard]] bool PrepareGates(EncounterContext& context) {
    const size_t attacks = boss_->attacks().size();
    bool gated = false;
    for (const VellumAttackGate& gate : gates_) {
      if (gate.attack == kVellumNoAttackGate) {
        continue;
      }
      if (std::cmp_greater_equal(gate.attack, attacks)) {
        FailStart(context, std::format("the boss {} has no attack {} to gate",
                                       boss_template_, gate.attack));
        return false;
      }
      gated = true;
    }
    if (gated && boss_->use_reaction() == 0) {
      FailStart(context, std::format("the boss {} has gated attacks but no "
                                     "useReaction",
                                     boss_template_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareDeepBreath(EncounterContext& context) {
    if (deep_breath_level_ == 0) {
      return true;
    }
    deep_breath_skill_ = mob::MobSkillIdValue(mob::MobSkillId::kTeleport);
    const std::span<const wz::MobSkillInfo> skills = boss_->skills();
    const auto entry =
        std::ranges::find_if(skills, [this](const wz::MobSkillInfo& skill) {
          return skill.skill == deep_breath_skill_ &&
                 skill.level == deep_breath_level_;
        });
    const auto slot = static_cast<size_t>(entry - skills.begin());
    if (entry == skills.end() || slot >= constants::kMaxMobSkillSlots ||
        !std::in_range<uint8_t>(slot)) {
      FailStart(context, std::format("the boss {} has no skill slot {}/{}",
                                     boss_template_, deep_breath_skill_,
                                     deep_breath_level_));
      return false;
    }
    const wz::MobSkillLevelData* level =
        wz::SkillInfo::Get().GetMobSkillLevelData(deep_breath_skill_,
                                                  deep_breath_level_);
    if (level == nullptr || level->GetInterval() <= 0) {
      FailStart(context, std::format("MobSkill {}/{} has no interval",
                                     deep_breath_skill_, deep_breath_level_));
      return false;
    }
    deep_breath_slot_ = static_cast<uint8_t>(slot);
    deep_breath_interval_ = std::chrono::seconds(level->GetInterval());
    return true;
  }

  [[nodiscard]] bool PrepareStones(EncounterContext& context) {
    if (stone_plan_.count_min > stone_plan_.count_max) {
      FailStart(context, std::format("the stone count {} to {} is reversed",
                                     stone_plan_.count_min,
                                     stone_plan_.count_max));
      return false;
    }
    if (stone_plan_.layout == FallingCatcherLayout::kRow &&
        (stone_plan_.slots < stone_plan_.count_max ||
         stone_plan_.spacing <= 0)) {
      FailStart(context,
                std::format("a stone row needs at least {} slots and a "
                            "spacing, it has {} slots {} px apart",
                            stone_plan_.count_max, stone_plan_.slots,
                            stone_plan_.spacing));
      return false;
    }
    if (wz::SkillInfo::Get().GetMobSkillLevelData(stone_plan_.hit.skill,
                                                  stone_plan_.hit.level) ==
        nullptr) {
      FailStart(context, std::format("the stone stun {}/{} is no MobSkill "
                                     "level",
                                     stone_plan_.hit.skill,
                                     stone_plan_.hit.level));
      return false;
    }
    std::expected<FallingCatcherRain, std::string> rain =
        FallingCatcherRain::Build(stone_plan_, *cave_template_);
    if (!rain) {
      FailStart(context, std::format("the stones of cave {} cannot fall: {}",
                                     cave_, rain.error()));
      return false;
    }
    stones_ = *rain;
    return true;
  }

  [[nodiscard]] bool PrepareWeather(EncounterContext& context) {
    if (!IsBlowWeatherItem(weather_item_)) {
      FailStart(context,
                std::format("the {} {} is no 512 weather item with a path",
                            kVellumWeatherItemParam.key, weather_item_));
      return false;
    }
    return true;
  }

  bool ready_ = false;
  VellumPhase phase_ = VellumPhase::kAltar;
  int32_t garden_ = 0;
  int32_t cave_ = 0;
  const wz::FieldTemplate* cave_template_ = nullptr;
  int32_t boss_template_ = 0;
  const wz::MobTemplate* boss_ = nullptr;
  mob::MobAppearType boss_appear_ = mob::MobAppearType::kRegen;
  int32_t tail_ = 0;
  size_t tail_cap_ = 0;
  int32_t altar_ = 0;
  int32_t altar_x_ = 0;
  int32_t altar_floor_y_ = 0;
  std::chrono::milliseconds summon_delay_{};
  int32_t weather_item_ = 0;
  int32_t weather_ms_ = 0;
  std::array<VellumAttackGate, kVellumGateCount> gates_{};
  FallingCatcherRainPlan stone_plan_;
  std::optional<FallingCatcherRain> stones_;
  int32_t deep_breath_skill_ = 0;
  int32_t deep_breath_level_ = 0;
  int32_t deep_breath_hp_ = 0;
  uint8_t deep_breath_slot_ = 0;
  std::chrono::milliseconds deep_breath_interval_{};
  ObjectId boss_mob_id_ = 0;
  uint8_t lowest_hp_percent_ = kVellumFullHpPercent;
  uint32_t sent_attack_block_ = 0;
  FieldClock::time_point summon_at_ = FieldClock::time_point::max();
  FieldClock::time_point deep_breath_ready_at_ = FieldClock::time_point::max();
};

}

LONEMS_ENCOUNTER(VellumEncounter, kVellumNormalGarden, kVellumChaosGarden);

}
