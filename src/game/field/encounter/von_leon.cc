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
#include "game/field/encounter/damage_ledger.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/encounter/fsm_skill_driver.h"
#include "game/field/field_config.h"
#include "game/field/field_data.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "server/server_settings.h"
#include "util/find.h"
#include "util/fixed_vector.h"
#include "util/log.h"
#include "util/rng.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kVonLeonNormalFightRoom = 211070100;
constexpr int32_t kVonLeonEasyFightRoom = 211070102;
constexpr std::string_view kVonLeonRoomPortalName = "sp";
constexpr int32_t kVonLeonTeleportToTargetLevel = 1;
constexpr int32_t kVonLeonTeleportFromEdgeLevel = 3;
constexpr size_t kVonLeonMaxAddTemplates = 8;
constexpr size_t kVonLeonMaxConsumeTemplates = 4;
constexpr size_t kVonLeonMaxGolemScan = 64;
constexpr size_t kVonLeonMaxKeyBoxes = 6;
constexpr int64_t kVonLeonMaxParamMs = 3'600'000;
constexpr int64_t kVonLeonMinFsmTickMs = 100;
constexpr int64_t kVonLeonMaxFsmTickMs = 60'000;
constexpr int64_t kVonLeonMaxDistance = std::numeric_limits<int16_t>::max();
constexpr int64_t kVonLeonMaxTemplateId = std::numeric_limits<int32_t>::max();
constexpr int64_t kVonLeonMinCoordinate = std::numeric_limits<int16_t>::min();
constexpr int64_t kVonLeonMaxCoordinate = std::numeric_limits<int16_t>::max();

constexpr EncounterParamSpec kVonLeonStatueParam =
    RequiredParam("statue", 1, kVonLeonMaxTemplateId);
constexpr EncounterParamSpec kVonLeonStartNpcParam =
    OptionalParam("startNpc", 1, kVonLeonMaxTemplateId, 2161000);
constexpr EncounterParamSpec kVonLeonBossXParam =
    OptionalParam("bossX", kVonLeonMinCoordinate, kVonLeonMaxCoordinate, 6);
constexpr EncounterParamSpec kVonLeonBossYParam =
    OptionalParam("bossY", kVonLeonMinCoordinate, kVonLeonMaxCoordinate, -183);
constexpr EncounterParamSpec kVonLeonPrisonBoxParam =
    OptionalParam("prisonBox", 1, kVonLeonMaxTemplateId, 2112018);
constexpr EncounterParamSpec kVonLeonConsumeTemplateParam =
    OptionalParam("consumeTemplate", 0, kVonLeonMaxTemplateId, 0);
constexpr EncounterParamSpec kVonLeonConsumeEveryParam =
    OptionalParam("consumeEvery", 0, kVonLeonMaxParamMs, 0);
constexpr EncounterParamSpec kVonLeonConsumeDelayParam =
    OptionalParam("consumeDelay", 0, kVonLeonMaxParamMs, 0);
constexpr EncounterParamSpec kVonLeonFocusWindowParam =
    OptionalParam("focusWindow", 1, kVonLeonMaxParamMs, 15'000);
constexpr EncounterParamSpec kVonLeonFocusEveryParam =
    OptionalParam("focusEvery", 1, kVonLeonMaxParamMs, 5'000);
constexpr EncounterParamSpec kVonLeonTeleportMinDistanceParam =
    OptionalParam("teleportMinDistance", 0, kVonLeonMaxDistance, 400);
constexpr EncounterParamSpec kVonLeonEdgeDistanceParam =
    OptionalParam("edgeDistance", 0, kVonLeonMaxDistance, 300);
constexpr EncounterParamSpec kVonLeonFsmTickParam = OptionalParam(
    "fsmTickMs", kVonLeonMinFsmTickMs, kVonLeonMaxFsmTickMs, 1'000);

struct VonLeonKeyBox {
  uint32_t character_id = 0;
  ObjectId object_id = 0;
};

struct VonLeonOutsideUser {
  uint32_t character_id = 0;
  int32_t field_id = 0;
};

[[nodiscard]] bool IsVonLeonPlayerDamage(const mob::MobDamageSource source) {
  switch (source) {
    case mob::MobDamageSource::kAttack:
    case mob::MobDamageSource::kSummonAttack:
    case mob::MobDamageSource::kFamiliarAttack:
    case mob::MobDamageSource::kInstantKill:
    case mob::MobDamageSource::kBurn:
      return true;
    case mob::MobDamageSource::kBehavior:
    case mob::MobDamageSource::kEncounter:
    case mob::MobDamageSource::kLinkHp:
    case mob::MobDamageSource::kExpired:
    case mob::MobDamageSource::kMob:
      return false;
  }
  return false;
}

[[nodiscard]] bool IsVonLeonSummonSkill(const int32_t skill) {
  return skill == mob::MobSkillIdValue(mob::MobSkillId::kSummon) ||
         skill == mob::MobSkillIdValue(mob::MobSkillId::kSummon2);
}

[[nodiscard]] bool HasVonLeonFieldReactor(const wz::FieldTemplate& field,
                                          const int32_t template_id) {
  return std::ranges::any_of(field.reactors(),
                             [template_id](const wz::FieldReactor& reactor) {
                               return reactor.id == template_id;
                             });
}

class VonLeonEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    if (!context.SpawnNpc(room_, start_npc_, boss_x_, boss_y_)) {
      FailStart(context,
                std::format("the start NPC {} was not queued", start_npc_));
      return;
    }
    ready_ = true;
    util::LogInfo(
        "[Instance {}] von_leon: room {}, prison {} with boxes {}, roof {}, "
        "statue {} wakes Von Leon {} at ({}, {}), {} FSM slots, {} add "
        "templates, golem {} eaten every {} ms, start NPC {} waits",
        context.instance_id(), room_, prison_, prison_box_, roof_, statue_,
        boss_template_, boss_x_, boss_y_, driver_.slots().size(),
        add_templates_.size(), consume_templates_[0], consume_every_.count(),
        start_npc_);
  }

  bool OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id, const int32_t field_id,
                const int32_t signal, const int64_t value) override {
    if (!ready_) {
      return true;
    }
    if (signal != constants::kVonLeonSummonSignal) {
      util::LogDebug("[Instance {}] von_leon: unknown signal {}, ignored",
                     context.instance_id(), signal);
      return true;
    }
    OnSummonSignal(context, field_id, value);
    return true;
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running() || field_id != room_) {
      return;
    }
    const FieldClock::time_point now = context.now();
    if (consume_templates_.Contains(mob.template_id())) {
      newest_golem_at_ = now;
      return;
    }
    if (mob.template_id() != boss_template_ || boss_mob_id_ != 0) {
      return;
    }
    boss_mob_id_ = mob.object_id();
    ledger_.Clear();
    focus_ = 0;
    next_focus_at_ = now + focus_every_;
    WakeAt(now + fsm_tick_);
    util::LogInfo("[Instance {}] von_leon: Von Leon {} is object {} in room {}",
                  context.instance_id(), boss_template_, boss_mob_id_, room_);
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (!ready_ || !running() || field_id != room_ || !IsBoss(mob) ||
        !IsVonLeonPlayerDamage(event.source)) {
      return;
    }
    ledger_.Add(event.attacker, event.dealt, context.now());
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!ready_ || !running() || field_id != room_ || !IsBoss(mob)) {
      return;
    }
    util::LogInfo("[Instance {}] von_leon: Von Leon {} fell to {}, cleared",
                  context.instance_id(), boss_template_, event.last_hitter);
    util::FixedVector<EncounterLeftover, kVonLeonMaxAddTemplates> leftovers;
    for (const int32_t add : add_templates_) {
      leftovers.TryPush(EncounterLeftover{.field_id = room_,
                                          .template_id = add,
                                          .leave = mob::MobLeaveType::kDie});
    }
    Clear(context, leftovers.span(), {});
    context.FieldNotice(
        room_, EncounterTextNotice{.text = constants::kVonLeonClearText});
    ReturnOutsideUsers(context);
    ClearWake();
  }

  void OnUpdate(EncounterContext& context) override {
    if (!ready_ || !running() || boss_mob_id_ == 0) {
      return;
    }
    const std::optional<mob::MobView> boss =
        context.GetMob(room_, boss_mob_id_);
    if (!boss || !boss->alive) {
      return;
    }
    const FieldClock::time_point now = context.now();
    if (now >= next_focus_at_) {
      UpdateFocus(context, *boss);
      next_focus_at_ = now + focus_every_;
    }
    CastFsmSkill(context, *boss, now);
    WakeAt(now + fsm_tick_);
  }

  void OnUserEnter(EncounterContext& context, const uint32_t character_id,
                   const int32_t field_id) override {
    if (!ready_ || !running()) {
      return;
    }
    if (field_id == prison_ || field_id == roof_) {
      TrackOutsideUser(character_id, field_id);
    }
    if (field_id == prison_) {
      OnPrisonEnter(context, character_id);
    }
  }

  void OnUserLeave([[maybe_unused]] EncounterContext& context,
                   const uint32_t character_id,
                   const int32_t field_id) override {
    if (!ready_) {
      return;
    }
    ForgetUser(character_id);
    for (VonLeonOutsideUser& outside : outside_) {
      if (outside.character_id == character_id &&
          outside.field_id == field_id) {
        outside = VonLeonOutsideUser{};
      }
    }
    if (field_id == prison_) {
      DropKeyBox(character_id);
    }
  }

  void OnUserDie([[maybe_unused]] EncounterContext& context,
                 const uint32_t character_id,
                 [[maybe_unused]] const int32_t field_id) override {
    if (!ready_) {
      return;
    }
    ForgetUser(character_id);
    DropKeyBox(character_id);
  }

  void OnReactorChanged(EncounterContext& context,
                        const EncounterReactorEvent& event) override {
    if (!ready_ || !running() || event.field_id != prison_ || !event.broken ||
        event.template_id != prison_box_ || event.character_id == 0) {
      return;
    }
    VonLeonKeyBox* box = FindKeyBox(event.character_id);
    if (box == nullptr || box->object_id != event.object_id) {
      util::LogDebug(
          "[Instance {}] von_leon: {} broke box {} in prison {}, not their key "
          "box",
          context.instance_id(), event.character_id, event.object_id, prison_);
      return;
    }
    if (!context.DropItem(prison_, constants::kVonLeonPrisonKey, 1, event.x,
                          event.y, event.character_id)) {
      util::LogWarn("[Instance {}] von_leon: prison key for {} not queued",
                    context.instance_id(), event.character_id);
      return;
    }
    util::LogInfo(
        "[Instance {}] von_leon: {} broke key box {} in prison {}, key {} "
        "dropped at ({}, {})",
        context.instance_id(), event.character_id, event.object_id, prison_,
        constants::kVonLeonPrisonKey, event.x, event.y);
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    ClearWake();
    if (ready_) {
      util::LogInfo("[Instance {}] von_leon: the run ended, the FSM stops",
                    context.instance_id());
    }
  }

 private:
  [[nodiscard]] bool IsBoss(const mob::Mob& mob) const {
    return boss_mob_id_ != 0 ? mob.object_id() == boss_mob_id_
                             : mob.template_id() == boss_template_;
  }

  void OnSummonSignal(EncounterContext& context, const int32_t field_id,
                      const int64_t value) {
    if (!running()) {
      util::LogDebug(
          "[Instance {}] von_leon: summon from {} after the clear, refused",
          context.instance_id(), value);
      return;
    }
    const std::optional<uint32_t> character_id =
        field_id == room_ ? SignalingUser(context, room_, value) : std::nullopt;
    if (!character_id) {
      util::LogDebug(
          "[Instance {}] von_leon: summon from field {} names {}, who is no "
          "living user in the room, ignored",
          context.instance_id(), field_id, value);
      return;
    }
    if (summoned_) {
      util::LogDebug(
          "[Instance {}] von_leon: {} pressed the summon again, ignored",
          context.instance_id(), *character_id);
      return;
    }
    if (!context.NpcEnable(room_, start_npc_, false)) {
      util::LogWarn("[Instance {}] von_leon: start NPC {} vanish not queued",
                    context.instance_id(), start_npc_);
    }
    if (!context.SpawnMob(room_, statue_, boss_x_, boss_y_,
                          mob::MobAppearType::kNormal)) {
      util::LogWarn("[Instance {}] von_leon: statue {} not queued",
                    context.instance_id(), statue_);
      return;
    }
    summoned_ = true;
    util::LogInfo(
        "[Instance {}] von_leon: {} woke the statue {} at ({}, {}) in room {}",
        context.instance_id(), *character_id, statue_, boss_x_, boss_y_, room_);
  }

  void UpdateFocus(EncounterContext& context, const mob::MobView& boss) {
    if (server::GetServerSettings().mob_aggro) {
      focus_ =
          context.IsLivingUserIn(room_, boss.controller) ? boss.controller : 0;
      return;
    }
    const std::optional<uint32_t> top =
        ledger_.Top(context.now(), focus_window_);
    if (!top || !context.IsLivingUserIn(room_, *top)) {
      focus_ = 0;
      return;
    }
    focus_ = *top;
    if (boss.skill_pending && focus_ != boss.controller) {
      return;
    }
    if (!context.SetMobController(room_, boss_mob_id_, focus_,
                                  focus_every_ + fsm_tick_)) {
      util::LogWarn("[Instance {}] von_leon: focus on {} not queued",
                    context.instance_id(), focus_);
      return;
    }
    if (focus_ == boss.controller) {
      return;
    }
    util::LogInfo(
        "[Instance {}] von_leon: Von Leon focuses {} (controller was {}) for "
        "{} ms",
        context.instance_id(), focus_, boss.controller, focus_every_.count());
  }

  void CastFsmSkill(EncounterContext& context, const mob::MobView& boss,
                    const FieldClock::time_point now) {
    if (TryTeleportToFocus(context, boss, now) ||
        TryTeleportFromEdge(context, boss, now)) {
      return;
    }
    static_cast<void>(TryConsume(context, boss, now));
  }

  [[nodiscard]] bool TryTeleportToFocus(EncounterContext& context,
                                        const mob::MobView& boss,
                                        const FieldClock::time_point now) {
    if (focus_ == 0 || !context.IsLivingUserIn(room_, focus_)) {
      return false;
    }
    const std::optional<FsmSkillSlot> slot =
        driver_.Due(FsmSkillGate{.skill = teleport_to_focus_.skill,
                                 .level = teleport_to_focus_.level,
                                 .interval = std::nullopt},
                    boss, now);
    const std::optional<UserPosition> target =
        slot ? context.GetUserPosition(room_, focus_) : std::nullopt;
    if (!target) {
      return false;
    }
    const int64_t dx = int64_t{target->x} - boss.x;
    const int64_t dy = int64_t{target->y} - boss.y;
    if (dx * dx + dy * dy <= teleport_min_distance_ * teleport_min_distance_) {
      return false;
    }
    if (!Command(context, *slot, focus_, 0, now)) {
      return false;
    }
    util::LogInfo(
        "[Instance {}] von_leon: FSM cast {}/{} (slot {}) teleports to focus "
        "{} at ({}, {}) from ({}, {})",
        context.instance_id(), slot->skill, slot->level, slot->slot, focus_,
        target->x, target->y, boss.x, boss.y);
    return true;
  }

  [[nodiscard]] bool TryTeleportFromEdge(EncounterContext& context,
                                         const mob::MobView& boss,
                                         const FieldClock::time_point now) {
    const std::optional<FsmSkillSlot> slot =
        driver_.Due(FsmSkillGate{.skill = teleport_from_edge_.skill,
                                 .level = teleport_from_edge_.level,
                                 .interval = std::nullopt},
                    boss, now);
    const std::optional<FieldBounds> bounds =
        slot ? context.GetFieldBounds(room_) : std::nullopt;
    if (!bounds) {
      return false;
    }
    const bool near_edge = boss.x - bounds->left <= edge_distance_ ||
                           bounds->right - boss.x <= edge_distance_;
    if (!near_edge || !Command(context, *slot, 0, 0, now)) {
      return false;
    }
    util::LogInfo(
        "[Instance {}] von_leon: FSM cast {}/{} (slot {}) leaves the edge at "
        "x {}, the floor spans {} to {}",
        context.instance_id(), slot->skill, slot->level, slot->slot, boss.x,
        bounds->left, bounds->right);
    return true;
  }

  [[nodiscard]] bool TryConsume(EncounterContext& context,
                                const mob::MobView& boss,
                                const FieldClock::time_point now) {
    const std::optional<FsmSkillSlot> slot =
        driver_.Due(FsmSkillGate{.skill = consume_.skill,
                                 .level = consume_.level,
                                 .interval = consume_every_},
                    boss, now);
    if (!slot || consume_level_ == nullptr) {
      return false;
    }
    if (consume_delay_.count() > 0 &&
        (!newest_golem_at_ || now - *newest_golem_at_ < consume_delay_)) {
      return false;
    }
    const size_t in_range = CountGolemsInRange(context, boss);
    if (in_range == 0 ||
        !Command(context, *slot, 0, consume_template_param_, now)) {
      return false;
    }
    util::LogInfo(
        "[Instance {}] von_leon: FSM cast {}/{} (slot {}) consumes, {} golems "
        "in range",
        context.instance_id(), slot->skill, slot->level, slot->slot, in_range);
    return true;
  }

  [[nodiscard]] size_t CountGolemsInRange(const EncounterContext& context,
                                          const mob::MobView& boss) const {
    const mob::MobRect rect = mob::MakeMobSkillRect(*consume_level_, boss.x,
                                                    boss.y, boss.facing_left);
    size_t in_range = 0;
    for (const int32_t golem : consume_templates_) {
      std::array<ObjectId, kVonLeonMaxGolemScan> found{};
      const size_t count = context.FindMobs(room_, golem, found);
      for (const ObjectId mob_id : std::span(found).first(count)) {
        const std::optional<mob::MobView> view = context.GetMob(room_, mob_id);
        if (view && view->alive && rect.Contains(view->x, view->y)) {
          ++in_range;
        }
      }
    }
    return in_range;
  }

  bool Command(EncounterContext& context, const FsmSkillSlot& slot,
               const uint32_t target, const int32_t consume_template,
               const FieldClock::time_point now) {
    if (!context.RunMobAction(
            room_, boss_mob_id_,
            mob::CommandSkillAction{.slot = slot.slot,
                                    .target_character = target,
                                    .consume_template = consume_template,
                                    .scripted = true})) {
      util::LogWarn("[Instance {}] von_leon: FSM cast {}/{} not queued",
                    context.instance_id(), slot.skill, slot.level);
      return false;
    }
    driver_.MarkCast(slot.slot, now);
    return true;
  }

  void OnPrisonEnter(EncounterContext& context, const uint32_t character_id) {
    ForgetUser(character_id);
    context.CancelUserDisease(
        prison_, character_id,
        mob::MobSkillIdValue(mob::MobSkillId::kDispelItemOption));
    std::array<EncounterReactorView, constants::kMaxEncounterReactorViews>
        boxes{};
    const size_t count = context.FindReactors(prison_, prison_box_, boxes);
    if (count == 0) {
      util::LogWarn(
          "[Instance {}] von_leon: prison {} holds no box {}, {} gets no key",
          context.instance_id(), prison_, prison_box_, character_id);
      return;
    }
    VonLeonKeyBox* row = FindKeyBox(character_id);
    if (row == nullptr) {
      row = FindKeyBox(0);
    }
    if (row == nullptr) {
      util::LogWarn(
          "[Instance {}] von_leon: {} key boxes are taken, {} gets no key",
          context.instance_id(), kVonLeonMaxKeyBoxes, character_id);
      return;
    }
    util::Rng* rng = context.rng();
    const auto last_box = static_cast<int32_t>(count - 1);
    const size_t pick =
        rng == nullptr ? 0 : static_cast<size_t>(rng->NextInt(0, last_box));
    *row = VonLeonKeyBox{.character_id = character_id,
                         .object_id = boxes[pick].object_id};
    util::LogInfo(
        "[Instance {}] von_leon: {} entered prison {}, key box {} of {}",
        context.instance_id(), character_id, prison_, row->object_id, count);
  }

  [[nodiscard]] VonLeonKeyBox* FindKeyBox(const uint32_t character_id) {
    return util::FindPtr(key_boxes_, character_id,
                         &VonLeonKeyBox::character_id);
  }

  void DropKeyBox(const uint32_t character_id) {
    if (VonLeonKeyBox* row =
            character_id != 0 ? FindKeyBox(character_id) : nullptr) {
      *row = VonLeonKeyBox{};
    }
  }

  void ForgetUser(const uint32_t character_id) {
    ledger_.Forget(character_id);
    if (focus_ == character_id) {
      focus_ = 0;
    }
  }

  void TrackOutsideUser(const uint32_t character_id, const int32_t field_id) {
    VonLeonOutsideUser* found = util::FindPtr(
        outside_, character_id, &VonLeonOutsideUser::character_id);
    if (found == nullptr) {
      found = util::FindPtr(outside_, uint32_t{0},
                            &VonLeonOutsideUser::character_id);
    }
    if (found != nullptr) {
      *found = VonLeonOutsideUser{.character_id = character_id,
                                  .field_id = field_id};
    }
  }

  void ReturnOutsideUsers(EncounterContext& context) const {
    for (const VonLeonOutsideUser& outside : outside_) {
      if (outside.character_id == 0 ||
          !context.IsLivingUserIn(outside.field_id, outside.character_id)) {
        continue;
      }
      if (!context.WarpUsers(outside.character_id, room_, room_portal_, true,
                             true)) {
        util::LogWarn("[Instance {}] von_leon: return of {} not queued",
                      context.instance_id(), outside.character_id);
        continue;
      }
      util::LogInfo(
          "[Instance {}] von_leon: {} returns from field {} to the room {}",
          context.instance_id(), outside.character_id, outside.field_id, room_);
    }
  }

  [[nodiscard]] bool Prepare(EncounterContext& context) {
    return ReadParams(context) && PrepareRooms(context) &&
           PrepareFsm(context) && PrepareAdds(context) &&
           PrepareConsume(context);
  }

  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    int64_t statue = 0;
    int64_t start_npc = 0;
    int64_t boss_x = 0;
    int64_t boss_y = 0;
    int64_t prison_box = 0;
    int64_t consume_template = 0;
    int64_t consume_every = 0;
    int64_t consume_delay = 0;
    int64_t focus_window = 0;
    int64_t focus_every = 0;
    int64_t teleport_min_distance = 0;
    int64_t edge_distance = 0;
    int64_t fsm_tick = 0;
    if (!ReadParam(context, kVonLeonStatueParam, statue) ||
        !ReadParam(context, kVonLeonStartNpcParam, start_npc) ||
        !ReadParam(context, kVonLeonBossXParam, boss_x) ||
        !ReadParam(context, kVonLeonBossYParam, boss_y) ||
        !ReadParam(context, kVonLeonPrisonBoxParam, prison_box) ||
        !ReadParam(context, kVonLeonConsumeTemplateParam, consume_template) ||
        !ReadParam(context, kVonLeonConsumeEveryParam, consume_every) ||
        !ReadParam(context, kVonLeonConsumeDelayParam, consume_delay) ||
        !ReadParam(context, kVonLeonFocusWindowParam, focus_window) ||
        !ReadParam(context, kVonLeonFocusEveryParam, focus_every) ||
        !ReadParam(context, kVonLeonTeleportMinDistanceParam,
                   teleport_min_distance) ||
        !ReadParam(context, kVonLeonEdgeDistanceParam, edge_distance) ||
        !ReadParam(context, kVonLeonFsmTickParam, fsm_tick)) {
      return false;
    }
    statue_ = static_cast<int32_t>(statue);
    start_npc_ = static_cast<int32_t>(start_npc);
    boss_x_ = static_cast<int32_t>(boss_x);
    boss_y_ = static_cast<int32_t>(boss_y);
    prison_box_ = static_cast<int32_t>(prison_box);
    consume_template_param_ = static_cast<int32_t>(consume_template);
    consume_every_ = std::chrono::milliseconds(consume_every);
    consume_delay_ = std::chrono::milliseconds(consume_delay);
    focus_window_ = std::chrono::milliseconds(focus_window);
    focus_every_ = std::chrono::milliseconds(focus_every);
    teleport_min_distance_ = teleport_min_distance;
    edge_distance_ = static_cast<int32_t>(edge_distance);
    fsm_tick_ = std::chrono::milliseconds(fsm_tick);
    return true;
  }

  [[nodiscard]] bool PrepareRooms(EncounterContext& context) {
    room_ = context.entry_field_id();
    const wz::FieldInfo& fields = wz::FieldInfo::Get();
    const wz::FieldTemplate* room = fields.GetField(room_);
    if (room == nullptr || !IsInstanceField(context, room_)) {
      FailStart(
          context,
          std::format("the entry field {} is no listed Map.wz field", room_));
      return false;
    }
    return PrepareBoss(context) && PreparePrison(context) &&
           PrepareRoof(context, *room) && PrepareRoomPoints(context, *room);
  }

  [[nodiscard]] bool PrepareBoss(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    const wz::MobTemplate* statue = mobs.GetMobTemplate(statue_);
    if (statue == nullptr || statue->revives().empty()) {
      FailStart(context, std::format("the statue {} is no Mob.wz template "
                                     "with a revive",
                                     statue_));
      return false;
    }
    boss_template_ = statue->revives().front();
    boss_ = mobs.GetMobTemplate(boss_template_);
    if (boss_ == nullptr) {
      FailStart(context, std::format("Mob.wz lacks Von Leon {}, the revive "
                                     "of statue {}",
                                     boss_template_, statue_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PreparePrison(EncounterContext& context) {
    const std::span<const wz::MobBanMap> bans = boss_->ban_maps();
    prison_ = bans.empty() ? 0 : bans.front().field;
    if (prison_ == room_ || !IsInstanceField(context, prison_)) {
      FailStart(context, std::format("the ban field {} of Von Leon {} is not "
                                     "a listed prison",
                                     prison_, boss_template_));
      return false;
    }
    const wz::FieldTemplate* prison = wz::FieldInfo::Get().GetField(prison_);
    if (prison == nullptr || !HasVonLeonFieldReactor(*prison, prison_box_)) {
      FailStart(context, std::format("the prison {} places no box {}", prison_,
                                     prison_box_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareRoof(EncounterContext& context,
                                 const wz::FieldTemplate& room) {
    roof_ = room.return_map();
    if (roof_ == room_ || roof_ == prison_ ||
        !IsInstanceField(context, roof_)) {
      FailStart(context,
                std::format("the returnMap {} of room {} is not a listed roof",
                            roof_, room_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareRoomPoints(EncounterContext& context,
                                       const wz::FieldTemplate& room) {
    const wz::Portal* portal = room.GetPortalByName(kVonLeonRoomPortalName);
    if (portal == nullptr || !std::in_range<uint8_t>(portal->sn)) {
      FailStart(context, std::format("the room {} has no {} portal", room_,
                                     kVonLeonRoomPortalName));
      return false;
    }
    room_portal_ = static_cast<uint8_t>(portal->sn);
    if (!GetFootholdUnderneath(room, boss_x_, boss_y_)) {
      FailStart(context, std::format("the room {} has no floor under ({}, {})",
                                     room_, boss_x_, boss_y_));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareFsm(EncounterContext& context) {
    std::expected<FsmSkillDriver, std::string> driver =
        FsmSkillDriver::Build(*boss_);
    if (!driver) {
      FailStart(context, driver.error());
      return false;
    }
    driver_ = *driver;
    const int32_t teleport = mob::MobSkillIdValue(mob::MobSkillId::kTeleport);
    const std::optional<FsmSkillSlot> to_focus =
        driver_.Find(teleport, kVonLeonTeleportToTargetLevel);
    const std::optional<FsmSkillSlot> from_edge =
        driver_.Find(teleport, kVonLeonTeleportFromEdgeLevel);
    const int32_t consume = mob::MobSkillIdValue(mob::MobSkillId::kMobConsume);
    const std::span<const FsmSkillSlot> slots = driver_.slots();
    const auto consume_slot =
        std::ranges::find(slots, consume, &FsmSkillSlot::skill);
    if (!to_focus || !from_edge || consume_slot == slots.end()) {
      FailStart(
          context,
          std::format("Von Leon {} lacks an onlyFsm {}/{}, {}/{} or {} "
                      "the server can cast",
                      boss_template_, teleport, kVonLeonTeleportToTargetLevel,
                      teleport, kVonLeonTeleportFromEdgeLevel, consume));
      return false;
    }
    teleport_to_focus_ = *to_focus;
    teleport_from_edge_ = *from_edge;
    consume_ = *consume_slot;
    consume_level_ = wz::SkillInfo::Get().GetMobSkillLevelData(consume_.skill,
                                                               consume_.level);
    if (consume_level_ == nullptr) {
      FailStart(context, std::format("Skill.wz lacks MobSkill {}/{}",
                                     consume_.skill, consume_.level));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareAdds(EncounterContext& context) {
    for (const wz::MobSkillInfo& skill : boss_->skills()) {
      if (!IsVonLeonSummonSkill(skill.skill)) {
        continue;
      }
      const wz::MobSkillLevelData* level =
          wz::SkillInfo::Get().GetMobSkillLevelData(skill.skill, skill.level);
      if (level == nullptr) {
        continue;
      }
      for (const int32_t summon : level->summons) {
        if (add_templates_.Contains(summon)) {
          continue;
        }
        if (add_templates_.TryPush(summon) == nullptr) {
          FailStart(context,
                    std::format("Von Leon {} summons over {} add "
                                "templates",
                                boss_template_, kVonLeonMaxAddTemplates));
          return false;
        }
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareConsume(EncounterContext& context) {
    if (consume_template_param_ != 0) {
      if (wz::MobInfo::Get().GetMobTemplate(consume_template_param_) ==
          nullptr) {
        FailStart(context,
                  std::format("the event's {} {} is no Mob.wz template",
                              kVonLeonConsumeTemplateParam.key,
                              consume_template_param_));
        return false;
      }
      consume_templates_.TryPush(consume_template_param_);
    } else {
      for (const int32_t listed : consume_level_->summons) {
        if (consume_templates_.Contains(listed)) {
          continue;
        }
        if (consume_templates_.TryPush(listed) == nullptr) {
          FailStart(context, std::format("MobSkill {}/{} lists over {} mobs",
                                         consume_.skill, consume_.level,
                                         kVonLeonMaxConsumeTemplates));
          return false;
        }
      }
    }
    if (consume_templates_.empty()) {
      FailStart(context, std::format("MobSkill {}/{} lists no mob to consume",
                                     consume_.skill, consume_.level));
      return false;
    }
    if (consume_every_.count() > 0) {
      return true;
    }
    const std::optional<std::chrono::milliseconds> wave = GolemWaveInterval();
    if (!wave) {
      FailStart(context,
                std::format("no summon level of Von Leon {} brings golem {}, "
                            "so {} cannot be derived",
                            boss_template_, consume_templates_[0],
                            kVonLeonConsumeEveryParam.key));
      return false;
    }
    consume_every_ = *wave;
    return true;
  }

  [[nodiscard]] std::optional<std::chrono::milliseconds> GolemWaveInterval()
      const {
    for (const wz::MobSkillInfo& skill : boss_->skills()) {
      if (!IsVonLeonSummonSkill(skill.skill)) {
        continue;
      }
      const wz::MobSkillLevelData* level =
          wz::SkillInfo::Get().GetMobSkillLevelData(skill.skill, skill.level);
      if (level == nullptr || level->GetInterval() <= 0) {
        continue;
      }
      const bool brings_golem =
          std::ranges::any_of(level->summons, [this](const int32_t summon) {
            return consume_templates_.Contains(summon);
          });
      if (brings_golem) {
        return std::chrono::seconds(level->GetInterval());
      }
    }
    return std::nullopt;
  }

  bool ready_ = false;
  bool summoned_ = false;
  int32_t room_ = 0;
  int32_t prison_ = 0;
  int32_t roof_ = 0;
  uint8_t room_portal_ = 0;
  int32_t statue_ = 0;
  int32_t boss_template_ = 0;
  const wz::MobTemplate* boss_ = nullptr;
  int32_t start_npc_ = 0;
  int32_t boss_x_ = 0;
  int32_t boss_y_ = 0;
  int32_t prison_box_ = 0;
  int32_t consume_template_param_ = 0;
  std::chrono::milliseconds consume_every_{};
  std::chrono::milliseconds consume_delay_{};
  std::chrono::milliseconds focus_window_{};
  std::chrono::milliseconds focus_every_{};
  int64_t teleport_min_distance_ = 0;
  int32_t edge_distance_ = 0;
  std::chrono::milliseconds fsm_tick_{};
  FsmSkillDriver driver_;
  FsmSkillSlot teleport_to_focus_;
  FsmSkillSlot teleport_from_edge_;
  FsmSkillSlot consume_;
  const wz::MobSkillLevelData* consume_level_ = nullptr;
  util::FixedVector<int32_t, kVonLeonMaxAddTemplates> add_templates_;
  util::FixedVector<int32_t, kVonLeonMaxConsumeTemplates> consume_templates_;
  DamageLedger ledger_;
  ObjectId boss_mob_id_ = 0;
  uint32_t focus_ = 0;
  FieldClock::time_point next_focus_at_;
  std::optional<FieldClock::time_point> newest_golem_at_;
  std::array<VonLeonKeyBox, kVonLeonMaxKeyBoxes> key_boxes_{};
  std::array<VonLeonOutsideUser, kMaxFieldInstanceMembers> outside_{};
};

}  // namespace

LONEMS_ENCOUNTER(VonLeonEncounter, kVonLeonNormalFightRoom,
                 kVonLeonEasyFightRoom);

}  // namespace lonems::game::field
