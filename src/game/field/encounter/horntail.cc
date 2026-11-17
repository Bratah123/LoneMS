#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/encounter/hp_sink.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "net/packets/field/field_packet.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

constexpr size_t kHorntailTrialRoomCount = 2;
constexpr size_t kHorntailCaveIndex = kHorntailTrialRoomCount;
constexpr size_t kHorntailRoomCount = kHorntailTrialRoomCount + 1;
constexpr size_t kHorntailMaxParts = 8;
constexpr size_t kHorntailMaxStages = 5;
static_assert(kHorntailMaxParts <= kMaxHpSinkParts);
static_assert(kHorntailMaxStages <= kMaxHpSinkStages);
constexpr uint8_t kHorntailArrivalPortal = 0;
constexpr std::array<std::string_view, kHorntailTrialRoomCount>
    kHorntailHeadMarkers{"tremble1", "tremble2"};
constexpr std::array<std::string_view, kHorntailTrialRoomCount>
    kHorntailHeadSummonerParams{"headSummoner1", "headSummoner2"};
constexpr std::string_view kHorntailMainSummonerParam = "mainSummoner";
constexpr std::string_view kHorntailSummonXParam = "summonX";
constexpr std::string_view kHorntailSummonYParam = "summonY";
constexpr EncounterNotice kHorntailCaveClosureNotice{EncounterClosingNotice{
    .build = &net::packets::field::HorntailCaveClosureNotice}};

constexpr int32_t kNormalHorntailTrialOne = 240060000;
constexpr int32_t kChaosHorntailTrialOne = 240060001;
constexpr int32_t kEasyHorntailTrialOne = 240060002;

[[nodiscard]] std::optional<int32_t> HorntailInt32Param(
    const EncounterContext& context, const std::string_view key) {
  const std::optional<int64_t> value = context.Param(key);
  if (!value || !std::in_range<int32_t>(*value)) {
    return std::nullopt;
  }
  return static_cast<int32_t>(*value);
}

[[nodiscard]] int64_t HorntailTemplateMaxHp(const wz::MobTemplate& mob) {
  return mob.final_max_hp() > 0 ? mob.final_max_hp() : mob.max_hp();
}

[[nodiscard]] int32_t NextHorntailStage(const wz::MobTemplate& stage) {
  for (const int32_t revive : stage.revives()) {
    const wz::MobTemplate* child = wz::MobInfo::Get().GetMobTemplate(revive);
    if (child != nullptr && child->hp_tag_color() != 0) {
      return revive;
    }
  }
  return 0;
}

enum class HorntailTrialState : uint8_t {
  kHeadNotSummoned,
  kHeadRising,
  kHeadAlive,
  kHeadDead,
  kLeft,
};

enum class HorntailCaveState : uint8_t {
  kNotSummoned,
  kSummoned,
};

struct HorntailTrialRoom {
  int32_t field_id = 0;
  int32_t head_summoner = 0;
  int32_t head = 0;
  int32_t head_x = 0;
  int32_t head_y = 0;
  ObjectId head_mob_id = 0;
  HorntailTrialState state = HorntailTrialState::kHeadNotSummoned;
  bool clock_shown = false;
};

void OnHorntailTrialMobDie(const EncounterContext& context,
                           HorntailTrialRoom& room, const mob::Mob& mob) {
  if (room.state != HorntailTrialState::kHeadRising &&
      room.state != HorntailTrialState::kHeadAlive) {
    return;
  }
  const bool is_head = room.head_mob_id != 0
                           ? mob.object_id() == room.head_mob_id
                           : mob.template_id() == room.head;
  if (!is_head) {
    return;
  }
  room.state = HorntailTrialState::kHeadDead;
  util::LogInfo("[Instance {}] horntail: head {} died in field {}",
                context.instance_id(), room.head, room.field_id);
}

class HorntailEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    ready_ = true;
    trials_.front().clock_shown = true;
    context.ShowTimeLeft(trials_.front().field_id, std::nullopt);
    util::LogInfo(
        "[Instance {}] horntail: rooms {}, {}, {}, {} parts, {} HP stages",
        context.instance_id(), trials_[0].field_id, trials_[1].field_id, cave_,
        sink_.part_count(), sink_.stage_count());
  }

  void OnUpdate(EncounterContext& context) override {
    if (cave_notice_pending_) {
      cave_notice_pending_ = false;
      ShowCaveTimeLeft(context);
    }
    if (const std::optional<uint32_t> attacker = sink_.TakePendingSync()) {
      SyncStage(context, *attacker);
    }
  }

  void OnUserEnter(EncounterContext& context,
                   [[maybe_unused]] const uint32_t character_id,
                   const int32_t field_id) override {
    if (!ready_ || !running()) {
      return;
    }
    if (HorntailTrialRoom* room = FindTrialRoom(field_id)) {
      if (!room->clock_shown) {
        room->clock_shown = true;
        context.ShowTimeLeft(field_id, std::nullopt);
      }
      return;
    }
    if (field_id != cave_ || cave_clock_shown_) {
      return;
    }
    cave_clock_shown_ = true;
    cave_notice_pending_ = true;
    WakeAt(context.now());
  }

  void OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id, const int32_t field_id,
                const int32_t signal, const int64_t value) override {
    if (!ready_ || !running()) {
      return;
    }
    if (signal == constants::kHorntailSummonSignal) {
      SummonDragon(context, field_id);
      return;
    }
    const std::optional<uint32_t> character_id =
        SignalingUser(context, field_id, value);
    if (!character_id) {
      util::LogDebug(
          "[Instance {}] horntail: signal {} in field {} names {}, who is no "
          "living user there, ignored",
          context.instance_id(), signal, field_id, value);
      return;
    }
    switch (signal) {
      case constants::kHorntailSummonHeadSignal:
        SummonHead(context, field_id);
        return;
      case constants::kHorntailNextRoomSignal:
        LeaveTrialRoom(context, field_id, *character_id);
        return;
      default:
        util::LogDebug("[Instance {}] horntail: unknown signal {}, ignored",
                       context.instance_id(), signal);
        return;
    }
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_) {
      return;
    }
    if (HorntailTrialRoom* room = FindTrialRoom(field_id)) {
      if (mob.template_id() == room->head &&
          room->state == HorntailTrialState::kHeadRising) {
        room->head_mob_id = mob.object_id();
        room->state = HorntailTrialState::kHeadAlive;
      }
      return;
    }
    if (sink_.OnSpawn(mob, field_id) == HpSinkMember::kStage) {
      SyncStage(context, sink_.last_attacker());
    }
  }

  int64_t AdjustMobDamage([[maybe_unused]] EncounterContext& context,
                          const mob::Mob& mob, const int32_t field_id,
                          [[maybe_unused]] const uint32_t attacker,
                          const int64_t amount,
                          const mob::MobDamageSource source) override {
    if (!ready_) {
      return amount;
    }
    return sink_.AdjustSinkDamage(mob, field_id, amount, source);
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (ready_ && sink_.OnDamaged(context, mob, field_id, event)) {
      SyncStage(context, event.attacker);
    }
  }

  void OnMobHealed(EncounterContext& context, const mob::Mob& mob,
                   const int32_t field_id, const int64_t healed) override {
    if (ready_ && sink_.OnHealed(mob, field_id, healed)) {
      SyncStage(context, 0);
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!ready_) {
      return;
    }
    if (HorntailTrialRoom* room = FindTrialRoom(field_id)) {
      OnHorntailTrialMobDie(context, *room, mob);
      return;
    }
    switch (sink_.OnDie(context, mob, field_id, event)) {
      case HpSinkMember::kPart:
        OnPartLost(context, event.last_hitter);
        return;
      case HpSinkMember::kLastStage:
        if (running()) {
          util::LogInfo("[Instance {}] horntail: {} died, cleared",
                        context.instance_id(), mob.template_id());
          FinishCleared(context);
        }
        return;
      case HpSinkMember::kNone:
      case HpSinkMember::kStage:
        return;
    }
  }

  bool AllowRevive(EncounterContext& context, const mob::Mob& dead,
                   const int32_t field_id,
                   const int32_t revive_template_id) override {
    if (!running()) {
      return false;
    }
    if (!ready_) {
      return true;
    }
    return sink_.AllowShellRevive(context, dead, field_id, revive_template_id);
  }

 private:
  [[nodiscard]] bool Prepare(EncounterContext& context) {
    const std::span<const int32_t> rooms = context.field_ids();
    if (rooms.size() != kHorntailRoomCount) {
      FailStart(context, std::format("the event gives {} fields, it needs {}",
                                     rooms.size(), kHorntailRoomCount));
      return false;
    }
    if (!ReadParams(context)) {
      return false;
    }
    for (size_t index = 0; index < kHorntailTrialRoomCount; ++index) {
      if (!PrepareTrialRoom(context, index, rooms[index])) {
        return false;
      }
    }
    cave_ = rooms[kHorntailCaveIndex];
    sink_.set_field_id(cave_);
    return PrepareDragon(context);
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    for (size_t index = 0; index < kHorntailTrialRoomCount; ++index) {
      const std::optional<int32_t> summoner =
          HorntailInt32Param(context, kHorntailHeadSummonerParams[index]);
      if (!summoner || *summoner <= 0) {
        FailStart(context, std::format("the event lacks a valid {} param",
                                       kHorntailHeadSummonerParams[index]));
        return false;
      }
      trials_[index].head_summoner = *summoner;
    }
    const std::optional<int32_t> main_summoner =
        HorntailInt32Param(context, kHorntailMainSummonerParam);
    const std::optional<int32_t> summon_x =
        HorntailInt32Param(context, kHorntailSummonXParam);
    const std::optional<int32_t> summon_y =
        HorntailInt32Param(context, kHorntailSummonYParam);
    if (!main_summoner || *main_summoner <= 0 || !summon_x || !summon_y) {
      FailStart(context,
                std::format("the event lacks valid {}, {} or {} params",
                            kHorntailMainSummonerParam, kHorntailSummonXParam,
                            kHorntailSummonYParam));
      return false;
    }
    main_summoner_ = *main_summoner;
    summon_x_ = *summon_x;
    summon_y_ = *summon_y;
    return true;
  }

  [[nodiscard]] bool PrepareTrialRoom(EncounterContext& context,
                                      const size_t index,
                                      const int32_t field_id) {
    HorntailTrialRoom& room = trials_[index];
    room.field_id = field_id;
    const wz::MobTemplate* summoner =
        wz::MobInfo::Get().GetMobTemplate(room.head_summoner);
    if (summoner == nullptr || summoner->revives().size() != 1 ||
        wz::MobInfo::Get().GetMobTemplate(summoner->revives().front()) ==
            nullptr) {
      FailStart(context,
                std::format("head summoner {} needs one Mob.wz revive",
                            room.head_summoner));
      return false;
    }
    room.head = summoner->revives().front();
    const wz::FieldReactor* marker =
        FindFieldReactor(field_id, kHorntailHeadMarkers[index]);
    if (marker == nullptr) {
      FailStart(context, std::format("field {} has no {} reactor", field_id,
                                     kHorntailHeadMarkers[index]));
      return false;
    }
    room.head_x = marker->x;
    room.head_y = marker->y;
    return true;
  }

  [[nodiscard]] bool PrepareDragon(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    const wz::MobTemplate* summoner = mobs.GetMobTemplate(main_summoner_);
    if (summoner == nullptr) {
      FailStart(context,
                std::format("Mob.wz lacks summoner {}", main_summoner_));
      return false;
    }
    int32_t first_stage = 0;
    for (const int32_t revive : summoner->revives()) {
      const wz::MobTemplate* child = mobs.GetMobTemplate(revive);
      if (child == nullptr) {
        FailStart(context, std::format("Mob.wz lacks revive {} of {}", revive,
                                       main_summoner_));
        return false;
      }
      if (child->hp_tag_color() != 0) {
        if (first_stage != 0) {
          FailStart(context, std::format("summoner {} revives two HP bars",
                                         main_summoner_));
          return false;
        }
        first_stage = revive;
        continue;
      }
      if (!AddPart(context, *child)) {
        return false;
      }
    }
    if (sink_.part_count() == 0) {
      FailStart(context,
                std::format("summoner {} revives no part", main_summoner_));
      return false;
    }
    return PrepareStages(context, first_stage);
  }

  [[nodiscard]] bool AddPart(EncounterContext& context,
                             const wz::MobTemplate& part) {
    if (sink_.part_count() == kHorntailMaxParts) {
      FailStart(context, std::format("summoner {} revives over {} parts",
                                     main_summoner_, kHorntailMaxParts));
      return false;
    }
    if (part.revives().size() != 1 || HorntailTemplateMaxHp(part) <= 0) {
      FailStart(context,
                std::format("part {} needs max HP and one shell revive",
                            part.template_id()));
      return false;
    }
    return sink_.AddPart(part.template_id(), part.revives().front(),
                         HorntailTemplateMaxHp(part));
  }

  [[nodiscard]] bool PrepareStages(EncounterContext& context,
                                   const int32_t first_stage) {
    if (first_stage == 0) {
      FailStart(context,
                std::format("summoner {} revives no HP bar", main_summoner_));
      return false;
    }
    for (int32_t stage = first_stage; stage != 0;) {
      const wz::MobTemplate* mob = wz::MobInfo::Get().GetMobTemplate(stage);
      if (sink_.stage_count() == kHorntailMaxStages || mob == nullptr ||
          HorntailTemplateMaxHp(*mob) <= 0 ||
          !sink_.AddStage(stage, HorntailTemplateMaxHp(*mob))) {
        FailStart(context,
                  std::format("HP stage {} is missing, has no max HP or "
                              "passes {} stages",
                              stage, kHorntailMaxStages));
        return false;
      }
      stage = NextHorntailStage(*mob);
    }
    return true;
  }

  void SummonHead(EncounterContext& context, const int32_t field_id) {
    HorntailTrialRoom* room = FindTrialRoom(field_id);
    if (room == nullptr) {
      util::LogDebug(
          "[Instance {}] horntail: head summon from field {}, no trial room",
          context.instance_id(), field_id);
      return;
    }
    if (room->state != HorntailTrialState::kHeadNotSummoned) {
      return;
    }
    if (!context.SpawnMob(field_id, room->head_summoner, room->head_x,
                          room->head_y, mob::MobAppearType::kNormal)) {
      util::LogWarn("[Instance {}] horntail: head summoner {} not queued",
                    context.instance_id(), room->head_summoner);
      return;
    }
    room->state = HorntailTrialState::kHeadRising;
    context.FieldEffect(
        field_id,
        EncounterTremble{.heavy = constants::kHorntailHeadTrembleHeavy,
                         .delay_ms = constants::kHorntailHeadTrembleDelayMs,
                         .force = constants::kHorntailHeadTrembleForce});
    util::LogInfo("[Instance {}] horntail: head summoner {} in field {}",
                  context.instance_id(), room->head_summoner, field_id);
  }

  void LeaveTrialRoom(EncounterContext& context, const int32_t field_id,
                      const uint32_t character_id) {
    const std::optional<size_t> index = FindTrialIndex(field_id);
    if (!index) {
      util::LogDebug(
          "[Instance {}] horntail: next room from field {}, no trial room",
          context.instance_id(), field_id);
      return;
    }
    HorntailTrialRoom* room = &trials_[*index];
    if (room->state == HorntailTrialState::kLeft) {
      return;
    }
    if (room->state != HorntailTrialState::kHeadDead) {
      context.RefuseTransfer(
          character_id,
          net::packets::field::TransferFieldReqIgnoredCode::kPortalClosed);
      return;
    }
    const int32_t next = *index + 1 < kHorntailTrialRoomCount
                             ? trials_[*index + 1].field_id
                             : cave_;
    if (!context.WarpUsers(0, next, kHorntailArrivalPortal, true, true)) {
      util::LogWarn("[Instance {}] horntail: warp to {} not queued",
                    context.instance_id(), next);
      return;
    }
    room->state = HorntailTrialState::kLeft;
    util::LogInfo("[Instance {}] horntail: {} leads the party from {} to {}",
                  context.instance_id(), character_id, field_id, next);
  }

  void SummonDragon(EncounterContext& context, const int32_t field_id) {
    if (field_id != cave_) {
      util::LogDebug(
          "[Instance {}] horntail: summon from field {}, not the cave {}",
          context.instance_id(), field_id, cave_);
      return;
    }
    if (cave_state_ != HorntailCaveState::kNotSummoned) {
      return;
    }
    if (!context.SpawnMob(cave_, main_summoner_, summon_x_, summon_y_,
                          mob::MobAppearType::kNormal)) {
      util::LogWarn("[Instance {}] horntail: summoner {} not queued",
                    context.instance_id(), main_summoner_);
      return;
    }
    cave_state_ = HorntailCaveState::kSummoned;
    context.ShowTimeLeft(cave_, kHorntailCaveClosureNotice,
                         net::packets::field::ClosingNoticeKind::kUntilClose);
    context.FieldEffect(cave_, EncounterBgm{.path = constants::kHorntailBgm});
    util::LogInfo("[Instance {}] horntail: summoner {} in field {}",
                  context.instance_id(), main_summoner_, cave_);
  }

  void ShowCaveTimeLeft(EncounterContext& context) const {
    if (!running()) {
      return;
    }
    if (cave_state_ == HorntailCaveState::kNotSummoned) {
      context.ShowTimeLeft(
          cave_, kHorntailCaveClosureNotice,
          net::packets::field::ClosingNoticeKind::kUntilSummon);
    } else {
      context.ShowTimeLeft(cave_, std::nullopt);
    }
  }

  void OnPartLost(EncounterContext& context, const uint32_t attacker) {
    if (!running()) {
      return;
    }
    if (sink_.RemainingPartHp(context) == 0 && !sink_.FindLiveStage(context)) {
      util::LogWarn(
          "[Instance {}] horntail: the last part died with no HP bar mob, "
          "cleared without its reward",
          context.instance_id());
      FinishCleared(context);
      return;
    }
    SyncStage(context, attacker);
  }

  void FinishCleared(EncounterContext& context) {
    std::array<EncounterLeftover, 2 * kHorntailMaxParts> leftovers{};
    size_t leftover_count = 0;
    for (const HpSinkPart& part : sink_.parts()) {
      leftovers[leftover_count++] =
          EncounterLeftover{.field_id = cave_,
                            .template_id = part.shell,
                            .leave = mob::MobLeaveType::kDie};
      if (part.alive) {
        leftovers[leftover_count++] =
            EncounterLeftover{.field_id = cave_,
                              .template_id = part.template_id,
                              .leave = mob::MobLeaveType::kDie};
      }
    }
    const std::array clocks{trials_[0].field_id, trials_[1].field_id, cave_};
    Clear(context, std::span(leftovers).first(leftover_count), clocks);
  }

  void SyncStage(EncounterContext& context, const uint32_t attacker) {
    if (!running() || cave_state_ != HorntailCaveState::kSummoned) {
      return;
    }
    if (!sink_.Sync(context, attacker)) {
      WakeAt(context.now());
    }
  }

  [[nodiscard]] std::optional<size_t> FindTrialIndex(
      const int32_t field_id) const {
    for (size_t index = 0; index < kHorntailTrialRoomCount; ++index) {
      if (field_id != 0 && trials_[index].field_id == field_id) {
        return index;
      }
    }
    return std::nullopt;
  }

  [[nodiscard]] HorntailTrialRoom* FindTrialRoom(const int32_t field_id) {
    const std::optional<size_t> index = FindTrialIndex(field_id);
    return index ? &trials_[*index] : nullptr;
  }

  bool ready_ = false;
  std::array<HorntailTrialRoom, kHorntailTrialRoomCount> trials_{};
  int32_t cave_ = 0;
  int32_t main_summoner_ = 0;
  int32_t summon_x_ = 0;
  int32_t summon_y_ = 0;
  HorntailCaveState cave_state_ = HorntailCaveState::kNotSummoned;
  bool cave_clock_shown_ = false;
  bool cave_notice_pending_ = false;
  HpSink sink_{HpSinkPolicy::kSyncFromParts};
};

}

LONEMS_ENCOUNTER(HorntailEncounter, kNormalHorntailTrialOne,
                 kChaosHorntailTrialOne, kEasyHorntailTrialOne);

}
