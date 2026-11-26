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
#include "game/field/encounter/boss_forms.h"
#include "game/field/encounter/dazzle.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field.h"
#include "game/field/field_data.h"
#include "game/field/field_instance.h"
#include "game/field/object_slots.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_geometry.h"
#include "game/mob/mob_skill.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/npc_info.h"
#include "wz/reactor_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kCrimsonQueenNormalGarden = 105200300;
constexpr int32_t kCrimsonQueenChaosGarden = 105200700;
constexpr size_t kCrimsonQueenFaceCount = 4;
constexpr size_t kCrimsonQueenWakeLineCount = 4;
constexpr size_t kCrimsonQueenRefusalLogSlots = 8;
constexpr int32_t kCrimsonQueenBoxShownState = 1;
constexpr uint32_t kCrimsonQueenEveryUser = 0;
constexpr int64_t kCrimsonQueenMaxId = std::numeric_limits<int32_t>::max();
constexpr int64_t kCrimsonQueenMinLineMs = 1000;
constexpr int64_t kCrimsonQueenMaxLineMs = 60'000;
constexpr std::chrono::seconds kCrimsonQueenRefusalLogEvery{10};
constexpr int32_t kCrimsonQueenFireBombSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kFireBomb);
constexpr int32_t kCrimsonQueenDazzleSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kDazzle);

constexpr std::string_view kCrimsonQueenEntryText =
    "Attempt to wake the Crimson Queen.";

struct CrimsonQueenLine {
  int32_t item = 0;
  std::string_view text;
};

constexpr std::array<CrimsonQueenLine, kCrimsonQueenWakeLineCount>
    kCrimsonQueenWakeLines{{
        {.item = 5120099, .text = "Oh my, what lovely guests."},
        {.item = 5120100, .text = "How dare you barge into my hall!"},
        {.item = 5120101,
         .text = "Heh heh, you don't even know you came here to die."},
        {.item = 5120102,
         .text = "Please allow me to mourn over your imminent demise."},
    }};

constexpr std::array<CrimsonQueenLine, kCrimsonQueenFaceCount>
    kCrimsonQueenFaceLines{{
        {.item = 5120099, .text = "I'll be your opponent."},
        {.item = 5120101, .text = "I'll destroy you all!"},
        {.item = 5120100, .text = "To ashes!"},
        {.item = 5120102, .text = "Feel my pain!"},
    }};

constexpr EncounterParamSpec MakeCrimsonQueenIdParam(
    const std::string_view key) {
  return RequiredParam(key, 1, kCrimsonQueenMaxId);
}

constexpr EncounterParamSpec MakeCrimsonQueenLineParam(
    const std::string_view key) {
  return RequiredParam(key, kCrimsonQueenMinLineMs, kCrimsonQueenMaxLineMs);
}

constexpr EncounterParamSpec kCrimsonQueenGardenParam =
    MakeCrimsonQueenIdParam("garden");
constexpr EncounterParamSpec kCrimsonQueenCaveParam =
    MakeCrimsonQueenIdParam("cave");
constexpr EncounterParamSpec kCrimsonQueenFirstFaceParam =
    MakeCrimsonQueenIdParam("firstFace");
constexpr EncounterParamSpec kCrimsonQueenFigureParam =
    MakeCrimsonQueenIdParam("figure");
constexpr EncounterParamSpec kCrimsonQueenBoxParam =
    MakeCrimsonQueenIdParam("box");
constexpr EncounterParamSpec kCrimsonQueenMirrorParam =
    MakeCrimsonQueenIdParam("mirror");
constexpr EncounterParamSpec kCrimsonQueenBombParam =
    MakeCrimsonQueenIdParam("bomb");
constexpr EncounterParamSpec kCrimsonQueenPigParam =
    MakeCrimsonQueenIdParam("pig");
constexpr EncounterParamSpec kCrimsonQueenEntryItemParam =
    MakeCrimsonQueenIdParam("entryItem");
constexpr EncounterParamSpec kCrimsonQueenEntryLineParam =
    MakeCrimsonQueenLineParam("entryLineMs");
constexpr EncounterParamSpec kCrimsonQueenWakeLineParam =
    MakeCrimsonQueenLineParam("wakeLineMs");
constexpr EncounterParamSpec kCrimsonQueenLastWakeLineParam =
    MakeCrimsonQueenLineParam("lastWakeLineMs");
constexpr EncounterParamSpec kCrimsonQueenFaceLineParam =
    MakeCrimsonQueenLineParam("faceLineMs");

constexpr std::array<EncounterParamSpec, kCrimsonQueenFaceCount>
    kCrimsonQueenFaceParams = {MakeCrimsonQueenIdParam("simmering"),
                               MakeCrimsonQueenIdParam("joyous"),
                               MakeCrimsonQueenIdParam("wrathful"),
                               MakeCrimsonQueenIdParam("sorrowful")};

enum class CrimsonQueenPhase : uint8_t {
  kGarden,
  kAsleep,
  kFight,
  kCleared,
};

struct CrimsonQueenRefusalLog {
  uint32_t character_id = 0;
  FieldClock::time_point at;
};

[[nodiscard]] bool HasCrimsonQueenDazzle(const wz::MobTemplate& mirror) {
  return std::ranges::any_of(
      mirror.skills(), [](const wz::MobSkillInfo& entry) {
        return entry.skill == kCrimsonQueenDazzleSkill &&
               mob::IsEncounterDisease(entry.skill, entry.level) &&
               mob::GetUsableDiseaseLevel(entry.skill, entry.level) != nullptr;
      });
}

[[nodiscard]] const wz::FieldReactor* FindCrimsonQueenReactor(
    const wz::FieldTemplate& cave, const int32_t template_id) {
  const std::span<const wz::FieldReactor> reactors = cave.reactors();
  const auto found =
      std::ranges::find(reactors, template_id, &wz::FieldReactor::id);
  return found != reactors.end() ? &*found : nullptr;
}

class CrimsonQueenEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    ready_ = true;
    util::LogInfo(
        "[Instance {}] crimson queen: garden {}, castle {}, faces {} {} {} {} "
        "(first {}, pool {} HP), figure {} at ({}, {}), box {} '{}', mirror "
        "{}, bomb {}, pig {}",
        context.instance_id(), garden_, cave_, faces_[0], faces_[1],
        faces_[2], faces_[3], first_face_, forms_.max_hp(), figure_,
        figure_x_, floor_y_, box_, box_name_, mirror_, bomb_, pig_);
  }

  [[nodiscard]] bool KeepsReactorHooksAfterClear() const override {
    return true;
  }

  void OnUpdate(EncounterContext& context) override {
    if (!ready_ || !running() || phase_ != CrimsonQueenPhase::kFight) {
      return;
    }
    if (forms_.Due(context, context.now())) {
      SwapFace(context);
    }
    ScheduleWake();
  }

  void OnUserEnter(EncounterContext& context, const uint32_t character_id,
                   const int32_t field_id) override {
    if (!ready_ || !running() || field_id != cave_ ||
        phase_ != CrimsonQueenPhase::kGarden) {
      return;
    }
    phase_ = CrimsonQueenPhase::kAsleep;
    if (!context.BlowWeather(cave_, entry_item_, kCrimsonQueenEntryText,
                             entry_line_ms_)) {
      util::LogWarn("[Instance {}] crimson queen: entry line not queued",
                    context.instance_id());
    }
    util::LogInfo("[Instance {}] crimson queen: {} reached castle {}, the "
                  "queen sleeps",
                  context.instance_id(), character_id, cave_);
  }

  void OnUserLeave([[maybe_unused]] EncounterContext& context,
                   const uint32_t character_id,
                   [[maybe_unused]] const int32_t field_id) override {
    dazzles_.Forget(character_id);
  }

  void OnUserLeaving([[maybe_unused]] EncounterContext& context,
                     user::User& user,
                     [[maybe_unused]] const int32_t field_id) override {
    dazzles_.Forget(user);
  }

  void OnMemberLeaving(user::User& user) override { dazzles_.Forget(user); }

  void OnUserDie(EncounterContext& context, const uint32_t character_id,
                 [[maybe_unused]] const int32_t field_id) override {
    if (user::User* user = context.instance().FindUser(character_id)) {
      dazzles_.Forget(*user);
      return;
    }
    dazzles_.Forget(character_id);
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running() || field_id != cave_) {
      return;
    }
    if (forms_.OnSpawn(context, mob, field_id) != BossFormSpawn::kBound) {
      return;
    }
    ShowFaceLine(context, mob.template_id());
    ScheduleWake();
    util::LogInfo("[Instance {}] crimson queen: face {} is object {} at "
                  "({}, {}) with {}/{} HP",
                  context.instance_id(), mob.template_id(), mob.object_id(),
                  mob.x(), mob.y(), forms_.hp(), forms_.max_hp());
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
    if (ready_) {
      forms_.OnDamaged(mob, field_id);
    }
  }

  void OnMobHealed([[maybe_unused]] EncounterContext& context,
                   const mob::Mob& mob, const int32_t field_id,
                   [[maybe_unused]] const int64_t amount) override {
    if (ready_) {
      forms_.OnHealed(mob, field_id);
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!ready_ || !running() || phase_ != CrimsonQueenPhase::kFight ||
        !forms_.OnDie(mob, field_id)) {
      return;
    }
    ClearCastle(context, mob, event);
  }

  void OnMobRemoved(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id) override {
    if (!ready_ || !forms_.OnRemovedWithoutDeath(mob.object_id(), field_id) ||
        !running() || phase_ != CrimsonQueenPhase::kFight) {
      return;
    }
    util::LogWarn("[Instance {}] crimson queen: face {} (object {}) left "
                  "castle {} without dying, the run fails",
                  context.instance_id(), mob.template_id(), mob.object_id(),
                  cave_);
    StopFight();
    context.End(EncounterResult::kFailed);
  }

  bool ApplyUserDisease(EncounterContext& context,
                        const EncounterDisease& disease) override {
    if (!ready_ || !running() || phase_ != CrimsonQueenPhase::kFight ||
        disease.field_id != cave_ ||
        disease.skill != kCrimsonQueenDazzleSkill) {
      return false;
    }
    user::User* user = context.instance().FindUser(disease.character_id);
    Field* field = context.instance().FindField(cave_);
    if (user == nullptr || field == nullptr || user->field() != field) {
      return false;
    }
    const mob::Mob* caster = field->mob_pool().Find(disease.caster);
    if (caster == nullptr || caster->dead() ||
        caster->template_id() != mirror_) {
      return false;
    }
    return dazzles_.Apply(*user, *field, *caster, disease.level,
                          context.now());
  }

  void OnUserDazzleHit(EncounterContext& context, const uint32_t character_id,
                       const int32_t field_id,
                       const int32_t template_id) override {
    if (!ready_ || !running() || phase_ != CrimsonQueenPhase::kFight ||
        field_id != cave_ || template_id != mirror_) {
      return;
    }
    user::User* user = context.instance().FindUser(character_id);
    Field* field = context.instance().FindField(cave_);
    if (user == nullptr || field == nullptr) {
      return;
    }
    const std::optional<DazzleDrain> drain =
        dazzles_.Hit(*user, *field, template_id, context.now());
    if (!drain) {
      return;
    }
    const int64_t heal = DazzleHealAmount(forms_.max_hp(), drain->boss_heal);
    forms_.Heal(context, heal);
    util::LogInfo("[Instance {}] crimson queen: mirror {} drained {}, face {} "
                  "healed {} to {}/{}",
                  context.instance_id(), drain->caster, character_id,
                  forms_.template_id(), heal, forms_.hp(),
                  forms_.max_hp());
  }

  bool AllowReactorClick(EncounterContext& context,
                         const uint32_t character_id, const int32_t field_id,
                         const EncounterReactorView& reactor) override {
    if (!ready_ || field_id != cave_) {
      return true;
    }
    if (reactor.template_id == figure_) {
      return AllowClick(context, character_id, reactor,
                        running() && phase_ == CrimsonQueenPhase::kAsleep);
    }
    if (reactor.template_id == box_) {
      return AllowClick(context, character_id, reactor,
                        phase_ == CrimsonQueenPhase::kCleared);
    }
    return true;
  }

  void OnReactorChanged(EncounterContext& context,
                        const EncounterReactorEvent& event) override {
    if (!ready_ || event.field_id != cave_) {
      return;
    }
    if (event.template_id == figure_) {
      OnFigureChanged(context, event);
      return;
    }
    if (event.template_id == box_ &&
        (event.destroyed || event.state > kCrimsonQueenBoxShownState)) {
      OpenBox(context, event.object_id, event.character_id);
    }
  }

  bool OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id, const int32_t field_id,
                const int32_t signal, const int64_t value) override {
    if (!ready_) {
      return true;
    }
    const std::optional<uint32_t> character_id =
        field_id == cave_ ? SignalingUser(context, cave_, value)
                          : std::nullopt;
    if (signal == constants::kCrimsonQueenWakeSignal) {
      OnWakeRequest(context, character_id, field_id, value);
      return true;
    }
    if (signal == constants::kCrimsonQueenOpenBoxSignal) {
      OnOpenBoxSignal(context, character_id, field_id, value);
      return true;
    }
    util::LogDebug("[Instance {}] crimson queen: unknown signal {}, ignored",
                   context.instance_id(), signal);
    return true;
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    StopFight();
    if (ready_ && phase_ != CrimsonQueenPhase::kCleared) {
      util::LogInfo("[Instance {}] crimson queen: the run ended uncleared",
                    context.instance_id());
    }
  }

 private:
  void ScheduleWake() {
    if (phase_ == CrimsonQueenPhase::kFight) {
      WakeAt(forms_.next_wake());
    }
  }

  void StopFight() {
    ClearWake();
    dazzles_.Clear();
  }

  [[nodiscard]] int32_t WakeLineMs(const size_t index) const {
    return index + 1 == kCrimsonQueenWakeLineCount ? last_wake_line_ms_
                                                   : wake_line_ms_;
  }

  void ShowFaceLine(EncounterContext& context, const int32_t template_id) {
    const auto found = std::ranges::find(faces_, template_id);
    if (found == faces_.end()) {
      return;
    }
    const CrimsonQueenLine& line =
        kCrimsonQueenFaceLines[static_cast<size_t>(found - faces_.begin())];
    if (!context.BlowWeather(cave_, line.item, line.text, face_line_ms_)) {
      util::LogWarn("[Instance {}] crimson queen: line of face {} not queued",
                    context.instance_id(), template_id);
    }
  }

  void SwapFace(EncounterContext& context) {
    const std::optional<BossFormSwap> swap =
        forms_.Swap(context, context.rng());
    if (!swap) {
      return;
    }
    util::LogInfo("[Instance {}] crimson queen: swap from {} to {} at hp {}/{}",
                  context.instance_id(), swap->from_template,
                  swap->to_template, swap->hp, swap->max_hp);
  }

  [[nodiscard]] bool TakeRefusalLog(const uint32_t character_id,
                                    const FieldClock::time_point now) {
    auto slot = std::ranges::find(refusal_logs_, character_id,
                                   &CrimsonQueenRefusalLog::character_id);
    if (slot != refusal_logs_.end()) {
      if (now - slot->at < kCrimsonQueenRefusalLogEvery) {
        return false;
      }
      slot->at = now;
      return true;
    }
    slot = std::ranges::min_element(refusal_logs_, {},
                                    &CrimsonQueenRefusalLog::at);
    *slot = {.character_id = character_id, .at = now};
    return true;
  }

  [[nodiscard]] bool AllowClick(EncounterContext& context,
                                const uint32_t character_id,
                                const EncounterReactorView& reactor,
                                const bool open) {
    if (open && context.IsLivingUserIn(cave_, character_id)) {
      return true;
    }
    if (TakeRefusalLog(character_id, context.now())) {
      util::LogDebug("[Instance {}] crimson queen: click of {} on reactor {} "
                     "({}) in state {} refused",
                     context.instance_id(), character_id, reactor.object_id,
                     reactor.template_id, reactor.state);
    }
    return false;
  }

  void OnFigureChanged(EncounterContext& context,
                       const EncounterReactorEvent& event) {
    if (!running() || phase_ != CrimsonQueenPhase::kAsleep) {
      return;
    }
    if (event.destroyed) {
      OnWakeRequest(context, SignalingUser(context, cave_, event.character_id),
                    cave_, event.character_id);
      return;
    }
    if (event.state < 1 ||
        std::cmp_greater(event.state, kCrimsonQueenWakeLineCount)) {
      return;
    }
    const auto index = static_cast<size_t>(event.state - 1);
    const CrimsonQueenLine& line = kCrimsonQueenWakeLines[index];
    if (!context.BlowWeather(cave_, line.item, line.text, WakeLineMs(index))) {
      util::LogWarn("[Instance {}] crimson queen: wake line {} not queued",
                    context.instance_id(), event.state);
    }
  }

  void OnWakeRequest(EncounterContext& context,
                     const std::optional<uint32_t> character_id,
                     const int32_t field_id, const int64_t value) {
    if (!character_id) {
      util::LogDebug("[Instance {}] crimson queen: wake from field {} names "
                     "{}, who is no living user in the castle, ignored",
                     context.instance_id(), field_id, value);
      return;
    }
    if (!running() || phase_ != CrimsonQueenPhase::kAsleep) {
      util::LogDebug("[Instance {}] crimson queen: wake from {} while the "
                     "queen is not asleep, ignored",
                     context.instance_id(), *character_id);
      return;
    }
    phase_ = CrimsonQueenPhase::kFight;
    if (!forms_.Start(context, cave_, figure_x_, floor_y_)) {
      util::LogWarn("[Instance {}] crimson queen: first face {} not queued, "
                    "retried",
                    context.instance_id(), first_face_);
    }
    ScheduleWake();
    util::LogInfo("[Instance {}] crimson queen: {} woke the queen, face {} "
                  "rises at ({}, {}) in castle {}",
                  context.instance_id(), *character_id, first_face_,
                  figure_x_, floor_y_, cave_);
  }

  void OnOpenBoxSignal(EncounterContext& context,
                       const std::optional<uint32_t> character_id,
                       const int32_t field_id, const int64_t value) {
    if (!character_id || phase_ != CrimsonQueenPhase::kCleared) {
      util::LogDebug("[Instance {}] crimson queen: box signal from field {} "
                     "naming {} ignored, the queen is not down or the user "
                     "is no living user in the castle",
                     context.instance_id(), field_id, value);
      return;
    }
    std::array<EncounterReactorView, 1> boxes{};
    if (context.FindReactors(cave_, box_, boxes) == 0 ||
        boxes[0].state <= kCrimsonQueenBoxShownState) {
      util::LogDebug("[Instance {}] crimson queen: box signal from {} but "
                     "no box {} is open in castle {}, ignored",
                     context.instance_id(), *character_id, box_, cave_);
      return;
    }
    OpenBox(context, boxes[0].object_id, *character_id);
  }

  void OpenBox(EncounterContext& context, const ObjectId box_id,
               const uint32_t character_id) {
    if (phase_ != CrimsonQueenPhase::kCleared || box_opened_) {
      return;
    }
    if (!context.DropReactorReward(cave_, box_id)) {
      util::LogWarn("[Instance {}] crimson queen: drop of box {} not queued",
                    context.instance_id(), box_id);
      return;
    }
    box_opened_ = true;
    util::LogInfo("[Instance {}] crimson queen: {} opened box {} ({}) in "
                  "castle {}, its reward drops",
                  context.instance_id(), character_id, box_id, box_, cave_);
  }

  void ClearCastle(EncounterContext& context, const mob::Mob& face,
                   const mob::MobDeathEvent& event) {
    const std::array leftovers = {
        EncounterLeftover{.field_id = cave_,
                          .template_id = mirror_,
                          .leave = mob::MobLeaveType::kDie},
        EncounterLeftover{.field_id = cave_,
                          .template_id = bomb_,
                          .leave = mob::MobLeaveType::kDie},
        EncounterLeftover{.field_id = cave_,
                          .template_id = faces_[0],
                          .leave = mob::MobLeaveType::kDie},
        EncounterLeftover{.field_id = cave_,
                          .template_id = faces_[1],
                          .leave = mob::MobLeaveType::kDie},
        EncounterLeftover{.field_id = cave_,
                          .template_id = faces_[2],
                          .leave = mob::MobLeaveType::kDie},
        EncounterLeftover{.field_id = cave_,
                          .template_id = faces_[3],
                          .leave = mob::MobLeaveType::kDie}};
    Clear(context, leftovers, {});
    StopFight();
    context.CancelUserDisease(cave_, kCrimsonQueenEveryUser,
                              kCrimsonQueenFireBombSkill);
    context.CancelUserDisease(cave_, kCrimsonQueenEveryUser,
                              kCrimsonQueenDazzleSkill);
    if (!context.SetReactorState(cave_, box_name_,
                                 kCrimsonQueenBoxShownState)) {
      util::LogWarn("[Instance {}] crimson queen: box '{}' not revealed",
                    context.instance_id(), box_name_);
    }
    if (!context.SpawnNpc(cave_, pig_, figure_x_, floor_y_)) {
      util::LogWarn("[Instance {}] crimson queen: npc {} not queued",
                    context.instance_id(), pig_);
    }
    phase_ = CrimsonQueenPhase::kCleared;
    util::LogInfo("[Instance {}] crimson queen: face {} fell to {} in castle "
                  "{}, cleared",
                  context.instance_id(), face.template_id(), event.last_hitter,
                  cave_);
  }

  [[nodiscard]] bool Prepare(EncounterContext& context) {
    return ReadParams(context) && PrepareFields(context) &&
           PrepareForms(context) && PrepareMobs(context) &&
           PrepareReactors(context) && PrepareLines(context);
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    if (!ReadParam(context, kCrimsonQueenGardenParam, garden_) ||
        !ReadParam(context, kCrimsonQueenCaveParam, cave_) ||
        !ReadParam(context, kCrimsonQueenFirstFaceParam, first_face_) ||
        !ReadParam(context, kCrimsonQueenFigureParam, figure_) ||
        !ReadParam(context, kCrimsonQueenBoxParam, box_) ||
        !ReadParam(context, kCrimsonQueenMirrorParam, mirror_) ||
        !ReadParam(context, kCrimsonQueenBombParam, bomb_) ||
        !ReadParam(context, kCrimsonQueenPigParam, pig_) ||
        !ReadParam(context, kCrimsonQueenEntryItemParam, entry_item_) ||
        !ReadParam(context, kCrimsonQueenEntryLineParam, entry_line_ms_) ||
        !ReadParam(context, kCrimsonQueenWakeLineParam, wake_line_ms_) ||
        !ReadParam(context, kCrimsonQueenLastWakeLineParam,
                   last_wake_line_ms_) ||
        !ReadParam(context, kCrimsonQueenFaceLineParam, face_line_ms_)) {
      return false;
    }
    for (size_t index = 0; index < kCrimsonQueenFaceCount; ++index) {
      if (!ReadParam(context, kCrimsonQueenFaceParams[index], faces_[index])) {
        return false;
      }
    }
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
      FailStart(context, std::format("the castle {} is no listed Map.wz field "
                                     "beside the garden",
                                     cave_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareForms(EncounterContext& context) {
    std::expected<BossFormPlan, std::string> plan =
        BossFormPlan::Build(first_face_);
    if (!plan) {
      FailStart(context, std::format("the faces from {} form no plan: {}",
                                     first_face_, plan.error()));
      return false;
    }
    const std::span<const BossForm> forms = plan->forms();
    const bool same_set =
        forms.size() == kCrimsonQueenFaceCount &&
        std::ranges::all_of(forms, [this](const BossForm& form) {
          return std::ranges::contains(faces_, form.template_id);
        }) &&
        std::ranges::all_of(faces_, [&plan](const int32_t face) {
          return plan->Find(face) != nullptr;
        });
    if (!same_set) {
      FailStart(context, std::format("the faces {} {} {} {} are not the {} "
                                     "forms Mob.wz links from {}",
                                     faces_[0], faces_[1], faces_[2],
                                     faces_[3], forms.size(), first_face_));
      return false;
    }
    forms_ = BossForms(*plan);
    return true;
  }

  [[nodiscard]] bool PrepareMobs(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    if (mobs.GetMobTemplate(bomb_) == nullptr) {
      FailStart(context,
                std::format("the bomb {} is no Mob.wz template", bomb_));
      return false;
    }
    const wz::MobTemplate* mirror = mobs.GetMobTemplate(mirror_);
    if (mirror == nullptr || !mob::ReadMobTemplateBody(*mirror) ||
        !HasCrimsonQueenDazzle(*mirror)) {
      FailStart(context,
                std::format("the mirror {} is no Mob.wz template with a "
                            "loaded body and a usable {} level",
                            mirror_, kCrimsonQueenDazzleSkill));
      return false;
    }
    if (wz::NpcInfo::Get().GetNpcTemplate(pig_) == nullptr) {
      FailStart(context,
                std::format("the npc {} is no Npc.wz template", pig_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareReactors(EncounterContext& context) {
    const wz::ReactorInfo& reactors = wz::ReactorInfo::Get();
    if (reactors.GetReactorTemplate(figure_) == nullptr ||
        reactors.GetReactorTemplate(box_) == nullptr) {
      FailStart(context, std::format("the figure {} or the box {} is no "
                                     "Reactor.wz template",
                                     figure_, box_));
      return false;
    }
    const wz::FieldReactor* figure =
        FindCrimsonQueenReactor(*cave_template_, figure_);
    const wz::FieldReactor* box =
        FindCrimsonQueenReactor(*cave_template_, box_);
    if (figure == nullptr || box == nullptr || box->name.empty()) {
      FailStart(context, std::format("the castle {} places no figure {} or "
                                     "no named box {}",
                                     cave_, figure_, box_));
      return false;
    }
    const std::optional<FootholdPoint> floor =
        GetSpawnFloor(*cave_template_, figure->x, figure->y);
    if (!floor) {
      FailStart(context, std::format("the castle {} has no floor under the "
                                     "figure at ({}, {})",
                                     cave_, figure->x, figure->y));
      return false;
    }
    figure_x_ = figure->x;
    floor_y_ = floor->y;
    box_name_ = box->name;
    return true;
  }

  [[nodiscard]] bool PrepareLines(EncounterContext& context) {
    if (!IsBlowWeatherItem(entry_item_)) {
      FailStart(context,
                std::format("the {} {} is no 512 weather item with a path",
                            kCrimsonQueenEntryItemParam.key, entry_item_));
      return false;
    }
    for (const CrimsonQueenLine& line : kCrimsonQueenWakeLines) {
      if (!IsBlowWeatherItem(line.item)) {
        FailStart(context, std::format("the line item {} is no 512 weather "
                                       "item with a path",
                                       line.item));
        return false;
      }
    }
    for (const CrimsonQueenLine& line : kCrimsonQueenFaceLines) {
      if (!IsBlowWeatherItem(line.item)) {
        FailStart(context, std::format("the line item {} is no 512 weather "
                                       "item with a path",
                                       line.item));
        return false;
      }
    }
    return true;
  }

  bool ready_ = false;
  bool box_opened_ = false;
  CrimsonQueenPhase phase_ = CrimsonQueenPhase::kGarden;
  int32_t garden_ = 0;
  int32_t cave_ = 0;
  const wz::FieldTemplate* cave_template_ = nullptr;
  std::array<int32_t, kCrimsonQueenFaceCount> faces_{};
  int32_t first_face_ = 0;
  int32_t figure_ = 0;
  int32_t box_ = 0;
  std::string_view box_name_;
  int32_t mirror_ = 0;
  int32_t bomb_ = 0;
  int32_t pig_ = 0;
  int32_t entry_item_ = 0;
  int32_t entry_line_ms_ = 0;
  int32_t wake_line_ms_ = 0;
  int32_t last_wake_line_ms_ = 0;
  int32_t face_line_ms_ = 0;
  int32_t figure_x_ = 0;
  int32_t floor_y_ = 0;
  BossForms forms_;
  DazzleCasts dazzles_;
  std::array<CrimsonQueenRefusalLog, kCrimsonQueenRefusalLogSlots>
      refusal_logs_{};
};

}

LONEMS_ENCOUNTER(CrimsonQueenEncounter, kCrimsonQueenNormalGarden,
                 kCrimsonQueenChaosGarden);
LONEMS_ENCOUNTER_DISEASE(mob::MobSkillId::kDazzle, 1, 2);

}
