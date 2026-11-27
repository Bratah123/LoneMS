#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>

#include "game/constants/boss/boss_constants.h"
#include "game/constants/mob/mob_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field_config.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "net/packets/user/user_packet.h"
#include "util/fixed_vector.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

constexpr int64_t kPapulatusMaxTemplateId = std::numeric_limits<int32_t>::max();
constexpr int64_t kPapulatusMinCoordinate = std::numeric_limits<int16_t>::min();
constexpr int64_t kPapulatusMaxCoordinate = std::numeric_limits<int16_t>::max();
constexpr std::chrono::milliseconds kPapulatusMaxSkillGap{60000};
constexpr int32_t kPapulatusCrackFilledState = 1;
constexpr std::chrono::seconds kPapulatusSummonBindWait{3};
constexpr int32_t kMaxPapulatusSummonAttempts = 5;
constexpr size_t kMaxPapulatusBodies = constants::kMaxReviveChainDepth + 1;

constexpr EncounterParamSpec kPapulatusFirstBodyParam =
    RequiredParam("firstBody", 1, kPapulatusMaxTemplateId);
constexpr EncounterParamSpec kPapulatusSummonXParam = RequiredParam(
    "summonX", kPapulatusMinCoordinate, kPapulatusMaxCoordinate);
constexpr EncounterParamSpec kPapulatusSummonYParam = RequiredParam(
    "summonY", kPapulatusMinCoordinate, kPapulatusMaxCoordinate);
constexpr EncounterParamSpec kPapulatusSummonLimitParam = RequiredParam(
    "summonLimit", 1, static_cast<int64_t>(kMaxSpawnedMobsPerField));
constexpr EncounterParamSpec kPapulatusSkillGapParam =
    RequiredParam("skillGapMs", 0, kPapulatusMaxSkillGap.count());

class PapulatusEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    room_ = context.entry_field_id();
    ready_ = ReadParams(context) && FindCrack(context) &&
             ResolveBodies(context);
  }

  bool OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id,
                [[maybe_unused]] const int32_t field_id, const int32_t signal,
                const int64_t value) override {
    if (signal == constants::kPapulatusSummonSignal &&
        SignalingUser(context, room_, value)) {
      Summon(context);
    }
    return true;
  }

  void OnReactorChanged(EncounterContext& context,
                        const EncounterReactorEvent& event) override {
    if (event.field_id != room_ || event.template_id != crack_template_ ||
        event.name != constants::kPapulatusCrackReactorName ||
        event.state != kPapulatusCrackFilledState) {
      return;
    }
    Summon(context);
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || field_id != room_ || !bodies_.Contains(mob.template_id())) {
      return;
    }
    if (mob.template_id() == first_body_ && !first_body_bound_) {
      first_body_bound_ = true;
      ClearWake();
    }
    const std::span<const wz::MobSkillInfo> skills =
        mob.mob_template().skills();
    if (skills.empty()) {
      return;
    }
    if (skill_gap_.count() > 0) {
      QueueBodyAction(context, mob, mob::SetSkillGapAction{.gap = skill_gap_});
    }
    for (const wz::MobSkillInfo& skill : skills) {
      if (skill.skill != mob::MobSkillIdValue(mob::MobSkillId::kSummon)) {
        continue;
      }
      QueueBodyAction(context, mob,
                      mob::SetSkillSummonLimitAction{.skill_id = skill.skill,
                                                     .level = skill.level,
                                                     .limit = summon_limit_});
    }
  }

  void OnUpdate(EncounterContext& context) override {
    if (!ready_ || !running() || !summoned_ || first_body_bound_) {
      return;
    }
    if (summon_attempts_ >= kMaxPapulatusSummonAttempts) {
      util::LogError("[Instance {}] papulatus: the {} summon never spawned "
                     "after {} attempts, ending the run",
                     context.instance_id(), first_body_, summon_attempts_);
      context.SetOutsideBusy(false);
      context.End(EncounterResult::kFailed);
      return;
    }
    QueueFirstBody(context);
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                [[maybe_unused]] const mob::MobDeathEvent& event) override {
    if (!ready_ || !running() || field_id != room_ ||
        mob.template_id() != last_body_) {
      return;
    }
    context.SetOutsideBusy(false);
    Clear(context, {}, {});
  }

 private:
  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    return ReadParam(context, kPapulatusFirstBodyParam, first_body_) &&
           ReadParam(context, kPapulatusSummonXParam, summon_x_) &&
           ReadParam(context, kPapulatusSummonYParam, summon_y_) &&
           ReadParam(context, kPapulatusSummonLimitParam, summon_limit_) &&
           ReadParam(context, kPapulatusSkillGapParam, skill_gap_);
  }

  [[nodiscard]] bool FindCrack(EncounterContext& context) {
    const wz::FieldReactor* crack =
        FindFieldReactor(room_, constants::kPapulatusCrackReactorName);
    if (crack == nullptr) {
      FailStart(context, std::format("room {} has no {} reactor", room_,
                                     constants::kPapulatusCrackReactorName));
      return false;
    }
    crack_template_ = crack->id;
    return true;
  }

  [[nodiscard]] bool ResolveBodies(EncounterContext& context) {
    const std::optional<int32_t> last_body = LastReviveBody(first_body_);
    if (!last_body) {
      FailStart(context,
                std::format("the revive chain from {} forks, loops, passes {} "
                            "steps or names a template Mob.wz lacks",
                            first_body_, constants::kMaxReviveChainDepth));
      return false;
    }
    last_body_ = *last_body;
    int32_t body = first_body_;
    while (bodies_.TryPush(body) != nullptr && body != last_body_) {
      body = wz::MobInfo::Get().GetMobTemplate(body)->revives().front();
    }
    return true;
  }

  void Summon(EncounterContext& context) {
    if (!ready_ || !running() || summoned_) {
      return;
    }
    summoned_ = true;
    QueueFirstBody(context);
    context.FieldNotice(
        room_,
        EncounterTextNotice{.text = constants::kPapulatusSummonNotice,
                            .type = net::packets::user::ChatLogType::kSystem});
    context.FieldEffect(
        room_,
        EncounterBgm{.path = constants::kPapulatusSummonBgm, .keep = true});
    context.CloseEntry();
    context.SetOutsideBusy(true);
    util::LogInfo("[Instance {}] papulatus: {} summoned in {}",
                  context.instance_id(), first_body_, room_);
  }

  void QueueFirstBody(EncounterContext& context) {
    ++summon_attempts_;
    if (!context.SpawnMob(room_, first_body_, summon_x_, summon_y_,
                          mob::MobAppearType::kRegen)) {
      util::LogWarn("[Instance {}] papulatus: the {} summon at ({}, {}) was "
                    "not queued",
                    context.instance_id(), first_body_, summon_x_, summon_y_);
    }
    WakeAt(context.now() + kPapulatusSummonBindWait);
  }

  void QueueBodyAction(EncounterContext& context, const mob::Mob& mob,
                       const mob::MobActionBody& body) const {
    if (!context.RunMobAction(room_, mob.object_id(), body)) {
      util::LogWarn("[Instance {}] papulatus: a skill rule for body {} was "
                    "not queued",
                    context.instance_id(), mob.template_id());
    }
  }

  bool ready_ = false;
  bool summoned_ = false;
  bool first_body_bound_ = false;
  int32_t summon_attempts_ = 0;
  int32_t room_ = 0;
  int32_t crack_template_ = 0;
  int32_t first_body_ = 0;
  int32_t last_body_ = 0;
  int32_t summon_x_ = 0;
  int32_t summon_y_ = 0;
  int32_t summon_limit_ = 0;
  std::chrono::milliseconds skill_gap_{};
  util::FixedVector<int32_t, kMaxPapulatusBodies> bodies_;
};

}

LONEMS_ENCOUNTER(PapulatusEncounter, constants::kOriginOfClocktower);

}
