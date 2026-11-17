#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "net/packets/field/field_packet.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"

namespace lonems::game::field {

namespace {

__extension__ typedef __int128 HorntailWideHp;  // NOLINT(modernize-use-using)

constexpr size_t kHorntailTrialRoomCount = 2;
constexpr size_t kHorntailCaveIndex = kHorntailTrialRoomCount;
constexpr size_t kHorntailRoomCount = kHorntailTrialRoomCount + 1;
constexpr size_t kHorntailMaxParts = 8;
constexpr size_t kHorntailMaxStages = 5;
constexpr uint8_t kHorntailArrivalPortal = 0;
constexpr std::array<std::string_view, kHorntailTrialRoomCount>
    kHorntailHeadMarkers{"tremble1", "tremble2"};

struct HorntailVariant {
  int32_t trial_one = 0;
  std::array<int32_t, kHorntailTrialRoomCount> head_summoners{};
  int32_t main_summoner = 0;
  int32_t summon_x = 0;
  int32_t summon_y = 0;
};

constexpr HorntailVariant kNormalHorntail{
    .trial_one = 240060000,
    .head_summoners = {8810024, 8810025},
    .main_summoner = 8810026,
    .summon_x = constants::kHorntailSummonX,
    .summon_y = constants::kHorntailSummonY};
constexpr HorntailVariant kChaosHorntail{
    .trial_one = 240060001,
    .head_summoners = {8810128, 8810129},
    .main_summoner = 8810130,
    .summon_x = constants::kChaosHorntailSummonX,
    .summon_y = constants::kChaosHorntailSummonY};
constexpr HorntailVariant kEasyHorntail{
    .trial_one = 240060002,
    .head_summoners = {8810212, 8810213},
    .main_summoner = 8810215,
    .summon_x = constants::kHorntailSummonX,
    .summon_y = constants::kHorntailSummonY};
constexpr std::array kHorntailVariants{kNormalHorntail, kChaosHorntail,
                                       kEasyHorntail};

[[nodiscard]] const HorntailVariant* FindHorntailVariant(
    const int32_t trial_one) {
  const auto found = std::ranges::find(kHorntailVariants, trial_one,
                                       &HorntailVariant::trial_one);
  return found == kHorntailVariants.end() ? nullptr : &*found;
}

[[nodiscard]] int64_t HorntailTemplateMaxHp(const wz::MobTemplate& mob) {
  return mob.final_max_hp() > 0 ? mob.final_max_hp() : mob.max_hp();
}

[[nodiscard]] const wz::FieldReactor* FindHorntailReactor(
    const int32_t field_id, const std::string_view name) {
  const wz::FieldTemplate* field = wz::FieldInfo::Get().GetField(field_id);
  if (field == nullptr) {
    return nullptr;
  }
  const auto found =
      std::ranges::find(field->reactors(), name, &wz::FieldReactor::name);
  return found == field->reactors().end() ? nullptr : &*found;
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

struct HorntailPart {
  int32_t template_id = 0;
  int32_t shell = 0;
  int64_t max_hp = 0;
  ObjectId mob_id = 0;
  bool spawned = false;
  bool alive = false;
};

struct HorntailStage {
  int32_t template_id = 0;
  int64_t max_hp = 0;
};

[[nodiscard]] std::optional<uint32_t> HorntailSignalingCharacter(
    const EncounterContext& context, const int32_t field_id,
    const int64_t value) {
  if (value <= 0 ||
      std::cmp_greater(value, std::numeric_limits<uint32_t>::max())) {
    return std::nullopt;
  }
  const auto character_id = static_cast<uint32_t>(value);
  if (!context.IsLivingUserIn(field_id, character_id)) {
    return std::nullopt;
  }
  return character_id;
}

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
      context.End(EncounterResult::kFailed);
      return;
    }
    ready_ = true;
    trials_.front().clock_shown = true;
    context.ShowTimeLeft(trials_.front().field_id, std::nullopt);
    util::LogInfo(
        "[Instance {}] horntail: rooms {}, {}, {}, {} parts, {} HP stages",
        context.instance_id(), trials_[0].field_id, trials_[1].field_id, cave_,
        part_count_, stage_count_);
  }

  void OnUpdate(EncounterContext& context) override {
    if (cave_notice_pending_) {
      cave_notice_pending_ = false;
      ShowCaveTimeLeft(context);
    }
    if (sync_pending_) {
      sync_pending_ = false;
      SyncStage(context, pending_attacker_);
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
        HorntailSignalingCharacter(context, field_id, value);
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
    const int32_t template_id = mob.template_id();
    if (HorntailTrialRoom* room = FindTrialRoom(field_id)) {
      if (template_id == room->head &&
          room->state == HorntailTrialState::kHeadRising) {
        room->head_mob_id = mob.object_id();
        room->state = HorntailTrialState::kHeadAlive;
      }
      return;
    }
    if (field_id != cave_) {
      return;
    }
    if (HorntailPart* part = FindPartByTemplate(template_id)) {
      if (!part->spawned) {
        part->spawned = true;
        part->alive = true;
        part->mob_id = mob.object_id();
        part->max_hp = mob.max_hp();
      }
      return;
    }
    if (FindStageIndex(template_id)) {
      SyncStage(context, last_part_attacker_);
    }
  }

  int64_t AdjustMobDamage([[maybe_unused]] EncounterContext& context,
                          const mob::Mob& mob, const int32_t field_id,
                          [[maybe_unused]] const uint32_t attacker,
                          const int64_t amount,
                          const mob::MobDamageSource source) override {
    if (ready_ && field_id == cave_ &&
        source != mob::MobDamageSource::kEncounter &&
        FindStageIndex(mob.template_id())) {
      return 0;
    }
    return amount;
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (ready_ && field_id == cave_ && event.dealt > 0 &&
        FindPartByMob(mob.object_id()) != nullptr) {
      SyncStage(context, event.attacker);
    }
  }

  void OnMobHealed(EncounterContext& context, const mob::Mob& mob,
                   const int32_t field_id, const int64_t healed) override {
    if (ready_ && field_id == cave_ && healed > 0 &&
        (FindPartByMob(mob.object_id()) != nullptr ||
         FindStageIndex(mob.template_id()))) {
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
    if (field_id != cave_) {
      return;
    }
    if (HorntailPart* part = FindPartByMob(mob.object_id())) {
      part->alive = false;
      OnPartLost(context, event.last_hitter);
      return;
    }
    const std::optional<size_t> stage = FindStageIndex(mob.template_id());
    if (!stage) {
      return;
    }
    if (*stage + 1 < stage_count_) {
      live_stage_ = std::max(live_stage_, *stage + 1);
      return;
    }
    if (running()) {
      util::LogInfo("[Instance {}] horntail: {} died, cleared",
                    context.instance_id(), mob.template_id());
      FinishCleared(context);
    }
  }

  bool AllowRevive(EncounterContext& context, const mob::Mob& dead,
                   const int32_t field_id,
                   const int32_t revive_template_id) override {
    if (!running()) {
      return false;
    }
    if (!ready_ || field_id != cave_) {
      return true;
    }
    const HorntailPart* part = FindPartByMob(dead.object_id());
    if (part == nullptr || revive_template_id != part->shell) {
      return true;
    }
    return RemainingPartHp(context) > 0;
  }

 private:
  [[nodiscard]] bool Prepare(const EncounterContext& context) {
    const uint32_t instance = context.instance_id();
    variant_ = FindHorntailVariant(context.entry_field_id());
    if (variant_ == nullptr) {
      util::LogError("[Instance {}] horntail: no mode starts at field {}",
                     instance, context.entry_field_id());
      return false;
    }
    const std::span<const int32_t> rooms = context.field_ids();
    if (rooms.size() != kHorntailRoomCount ||
        rooms.front() != variant_->trial_one) {
      util::LogError(
          "[Instance {}] horntail: the event gives {} fields, it needs {} "
          "starting at {}",
          instance, rooms.size(), kHorntailRoomCount, variant_->trial_one);
      return false;
    }
    for (size_t index = 0; index < kHorntailTrialRoomCount; ++index) {
      if (!PrepareTrialRoom(instance, index, rooms[index])) {
        return false;
      }
    }
    cave_ = rooms[kHorntailCaveIndex];
    return PrepareDragon(instance);
  }

  [[nodiscard]] bool PrepareTrialRoom(const uint32_t instance,
                                      const size_t index,
                                      const int32_t field_id) {
    HorntailTrialRoom& room = trials_[index];
    room.field_id = field_id;
    room.head_summoner = variant_->head_summoners[index];
    const wz::MobTemplate* summoner =
        wz::MobInfo::Get().GetMobTemplate(room.head_summoner);
    if (summoner == nullptr || summoner->revives().size() != 1 ||
        wz::MobInfo::Get().GetMobTemplate(summoner->revives().front()) ==
            nullptr) {
      util::LogError(
          "[Instance {}] horntail: head summoner {} needs one Mob.wz revive",
          instance, room.head_summoner);
      return false;
    }
    room.head = summoner->revives().front();
    const wz::FieldReactor* marker =
        FindHorntailReactor(field_id, kHorntailHeadMarkers[index]);
    if (marker == nullptr) {
      util::LogError("[Instance {}] horntail: field {} has no {} reactor",
                     instance, field_id, kHorntailHeadMarkers[index]);
      return false;
    }
    room.head_x = marker->x;
    room.head_y = marker->y;
    return true;
  }

  [[nodiscard]] bool PrepareDragon(const uint32_t instance) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    const wz::MobTemplate* summoner =
        mobs.GetMobTemplate(variant_->main_summoner);
    if (summoner == nullptr) {
      util::LogError("[Instance {}] horntail: Mob.wz lacks summoner {}",
                     instance, variant_->main_summoner);
      return false;
    }
    int32_t first_stage = 0;
    for (const int32_t revive : summoner->revives()) {
      const wz::MobTemplate* child = mobs.GetMobTemplate(revive);
      if (child == nullptr) {
        util::LogError("[Instance {}] horntail: Mob.wz lacks revive {} of {}",
                       instance, revive, variant_->main_summoner);
        return false;
      }
      if (child->hp_tag_color() != 0) {
        if (first_stage != 0) {
          util::LogError(
              "[Instance {}] horntail: summoner {} revives two HP bars",
              instance, variant_->main_summoner);
          return false;
        }
        first_stage = revive;
        continue;
      }
      if (!AddPart(instance, *child)) {
        return false;
      }
    }
    if (part_count_ == 0) {
      util::LogError("[Instance {}] horntail: summoner {} revives no part",
                     instance, variant_->main_summoner);
      return false;
    }
    return PrepareStages(instance, first_stage);
  }

  [[nodiscard]] bool AddPart(const uint32_t instance,
                             const wz::MobTemplate& part) {
    if (part_count_ == kHorntailMaxParts) {
      util::LogError(
          "[Instance {}] horntail: summoner {} revives over {} parts", instance,
          variant_->main_summoner, kHorntailMaxParts);
      return false;
    }
    if (part.revives().size() != 1 || HorntailTemplateMaxHp(part) <= 0) {
      util::LogError(
          "[Instance {}] horntail: part {} needs max HP and one shell revive",
          instance, part.template_id());
      return false;
    }
    parts_[part_count_++] =
        HorntailPart{.template_id = part.template_id(),
                     .shell = part.revives().front(),
                     .max_hp = HorntailTemplateMaxHp(part)};
    return true;
  }

  [[nodiscard]] bool PrepareStages(const uint32_t instance,
                                   const int32_t first_stage) {
    if (first_stage == 0) {
      util::LogError("[Instance {}] horntail: summoner {} revives no HP bar",
                     instance, variant_->main_summoner);
      return false;
    }
    for (int32_t stage = first_stage; stage != 0;) {
      const wz::MobTemplate* mob = wz::MobInfo::Get().GetMobTemplate(stage);
      if (stage_count_ == kHorntailMaxStages || mob == nullptr ||
          HorntailTemplateMaxHp(*mob) <= 0) {
        util::LogError(
            "[Instance {}] horntail: HP stage {} is missing, has no max HP or "
            "passes {} stages",
            instance, stage, kHorntailMaxStages);
        return false;
      }
      stages_[stage_count_++] = HorntailStage{
          .template_id = stage, .max_hp = HorntailTemplateMaxHp(*mob)};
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
    if (!context.SpawnMob(cave_, variant_->main_summoner, variant_->summon_x,
                          variant_->summon_y, mob::MobAppearType::kNormal)) {
      util::LogWarn("[Instance {}] horntail: summoner {} not queued",
                    context.instance_id(), variant_->main_summoner);
      return;
    }
    cave_state_ = HorntailCaveState::kSummoned;
    context.ShowTimeLeft(cave_, EncounterNotice::kHorntailCaveClosure,
                         net::packets::field::ClosingNoticeKind::kUntilClose);
    context.FieldEffect(cave_,
                        EncounterBgm{.path = constants::kHorntailBgm});
    util::LogInfo("[Instance {}] horntail: summoner {} in field {}",
                  context.instance_id(), variant_->main_summoner, cave_);
  }

  void ShowCaveTimeLeft(EncounterContext& context) const {
    if (!running()) {
      return;
    }
    if (cave_state_ == HorntailCaveState::kNotSummoned) {
      context.ShowTimeLeft(
          cave_, EncounterNotice::kHorntailCaveClosure,
          net::packets::field::ClosingNoticeKind::kUntilSummon);
    } else {
      context.ShowTimeLeft(cave_, std::nullopt);
    }
  }

  void OnPartLost(EncounterContext& context, const uint32_t attacker) {
    if (!running()) {
      return;
    }
    if (RemainingPartHp(context) == 0 && !FindLiveStage(context)) {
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
    for (const HorntailPart& part : std::span(parts_).first(part_count_)) {
      context.RemoveMobs(cave_, part.shell, mob::MobLeaveType::kDie);
      if (part.alive) {
        context.RemoveMobs(cave_, part.template_id, mob::MobLeaveType::kDie);
      }
    }
    for (const HorntailTrialRoom& room : trials_) {
      context.DestroyClock(room.field_id);
    }
    context.DestroyClock(cave_);
    context.End(EncounterResult::kCleared);
  }

  void SyncStage(EncounterContext& context, const uint32_t attacker) {
    if (!running() || cave_state_ != HorntailCaveState::kSummoned) {
      return;
    }
    if (attacker != 0) {
      last_part_attacker_ = attacker;
    }
    const std::optional<ObjectId> stage_mob = FindLiveStage(context);
    if (!stage_mob) {
      return;
    }
    const int64_t target = StageTarget(RemainingPartHp(context));
    if (const std::optional<mob::MobView> view =
            context.GetMob(cave_, *stage_mob);
        !view || view->hp == target) {
      return;
    }
    const bool final_stage = live_stage_ + 1 == stage_count_;
    if (!context.SetMobHp(cave_, *stage_mob, target, attacker, final_stage)) {
      util::LogWarn("[Instance {}] horntail: HP sync of {} not queued, retried",
                    context.instance_id(), *stage_mob);
      sync_pending_ = true;
      pending_attacker_ = attacker;
      WakeAt(context.now());
    }
  }

  [[nodiscard]] std::optional<ObjectId> FindLiveStage(
      const EncounterContext& context) const {
    if (live_stage_ >= stage_count_) {
      return std::nullopt;
    }
    std::array<ObjectId, 1> found{};
    if (context.FindMobs(cave_, stages_[live_stage_].template_id, found) ==
        0) {
      return std::nullopt;
    }
    return found.front();
  }

  [[nodiscard]] int64_t RemainingPartHp(const EncounterContext& context) const {
    int64_t remaining = 0;
    for (const HorntailPart& part : std::span(parts_).first(part_count_)) {
      if (!part.spawned) {
        remaining += part.max_hp;
        continue;
      }
      if (!part.alive) {
        continue;
      }
      const std::optional<mob::MobView> view =
          context.GetMob(cave_, part.mob_id);
      if (view) {
        remaining += std::clamp<int64_t>(view->hp, 0, part.max_hp);
      }
    }
    return remaining;
  }

  [[nodiscard]] int64_t StageTarget(const int64_t parts_remaining) const {
    int64_t parts_total = 0;
    for (const HorntailPart& part : std::span(parts_).first(part_count_)) {
      parts_total += part.max_hp;
    }
    int64_t stages_total = 0;
    int64_t later_stages = 0;
    for (size_t index = 0; index < stage_count_; ++index) {
      stages_total += stages_[index].max_hp;
      if (index > live_stage_) {
        later_stages += stages_[index].max_hp;
      }
    }
    int64_t remaining = parts_remaining;
    if (stages_total != parts_total && parts_total > 0) {
      const HorntailWideHp scaled =
          static_cast<HorntailWideHp>(parts_remaining) * stages_total;
      remaining =
          static_cast<int64_t>((scaled + parts_total - 1) / parts_total);
    }
    return std::clamp<int64_t>(remaining - later_stages, 0,
                               stages_[live_stage_].max_hp);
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

  [[nodiscard]] HorntailPart* FindPartByTemplate(const int32_t template_id) {
    const std::span<HorntailPart> parts = std::span(parts_).first(part_count_);
    const auto found =
        std::ranges::find(parts, template_id, &HorntailPart::template_id);
    return found == parts.end() ? nullptr : &*found;
  }

  [[nodiscard]] HorntailPart* FindPartByMob(const ObjectId mob_id) {
    if (mob_id == 0) {
      return nullptr;
    }
    const std::span<HorntailPart> parts = std::span(parts_).first(part_count_);
    const auto found = std::ranges::find(parts, mob_id, &HorntailPart::mob_id);
    return found == parts.end() ? nullptr : &*found;
  }

  [[nodiscard]] std::optional<size_t> FindStageIndex(
      const int32_t template_id) const {
    for (size_t index = 0; index < stage_count_; ++index) {
      if (stages_[index].template_id == template_id) {
        return index;
      }
    }
    return std::nullopt;
  }

  const HorntailVariant* variant_ = nullptr;
  bool ready_ = false;
  std::array<HorntailTrialRoom, kHorntailTrialRoomCount> trials_{};
  int32_t cave_ = 0;
  HorntailCaveState cave_state_ = HorntailCaveState::kNotSummoned;
  bool cave_clock_shown_ = false;
  std::array<HorntailPart, kHorntailMaxParts> parts_{};
  size_t part_count_ = 0;
  std::array<HorntailStage, kHorntailMaxStages> stages_{};
  size_t stage_count_ = 0;
  size_t live_stage_ = 0;
  bool sync_pending_ = false;
  bool cave_notice_pending_ = false;
  uint32_t pending_attacker_ = 0;
  uint32_t last_part_attacker_ = 0;
};

}

LONEMS_ENCOUNTER(HorntailEncounter, kNormalHorntail.trial_one,
                 kChaosHorntail.trial_one, kEasyHorntail.trial_one);

}
