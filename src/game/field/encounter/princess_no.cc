#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/boss/boss_constants.h"
#include "game/constants/boss/princess_no_constants.h"
#include "game/constants/mob/mob_skill_constants.h"
#include "game/field/encounter/dazzle.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field.h"
#include "game/field/field_config.h"
#include "game/field/field_instance.h"
#include "game/field/pool/mob_pool.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_skill.h"
#include "game/mob/mob_teleport.h"
#include "game/stat/character_temporary_stat.h"
#include "net/packets/field/field_packet.h"
#include "user/user.h"
#include "util/fixed_vector.h"
#include "util/log.h"
#include "wz/effect_art_info.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/npc_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

using constants::PrincessNoTrigram;
using constants::PrincessNoTrigramKind;

constexpr int64_t kPrincessNoMaxTemplateId =
    std::numeric_limits<int32_t>::max();
constexpr int64_t kPrincessNoMinCoordinate =
    std::numeric_limits<int16_t>::min();
constexpr int64_t kPrincessNoMaxCoordinate =
    std::numeric_limits<int16_t>::max();
constexpr int64_t kPrincessNoMaxMobSkillLevel = 999;
constexpr int64_t kPrincessNoMaxPhaseHpPercent = 99;
constexpr int32_t kPrincessNoSealSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kSeal);
constexpr int32_t kPrincessNoPoisonSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kPoison);
constexpr int32_t kPrincessNoTeleportSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kTeleport);
constexpr int32_t kPrincessNoNoHpFloor = 0;
constexpr int32_t kPrincessNoDazzleSkill =
    mob::MobSkillIdValue(mob::MobSkillId::kDazzle);
constexpr int32_t kPrincessNoTrigramLitUntilTurnedOffMs =
    std::numeric_limits<int32_t>::max();

constexpr EncounterParamSpec kPrincessNoRoomParam =
    RequiredParam("room", 1, kPrincessNoMaxTemplateId);
constexpr EncounterParamSpec kPrincessNoBossParam =
    RequiredParam("boss", 1, kPrincessNoMaxTemplateId);
constexpr EncounterParamSpec kPrincessNoBossXParam =
    RequiredParam("bossX", kPrincessNoMinCoordinate, kPrincessNoMaxCoordinate);
constexpr EncounterParamSpec kPrincessNoBossYParam =
    RequiredParam("bossY", kPrincessNoMinCoordinate, kPrincessNoMaxCoordinate);
constexpr EncounterParamSpec kPrincessNoSealLevelParam =
    OptionalParam("sealLevel", 1, kPrincessNoMaxMobSkillLevel,
                  constants::kPrincessNoDefaultSealLevel);
constexpr EncounterParamSpec kPrincessNoPoisonLevelParam =
    OptionalParam("poisonLevel", 1, kPrincessNoMaxMobSkillLevel,
                  constants::kPrincessNoDefaultPoisonLevel);
constexpr EncounterParamSpec kPrincessNoDoomLevelParam =
    OptionalParam("doomLevel", 1, kPrincessNoMaxMobSkillLevel,
                  constants::kPrincessNoDefaultDoomLevel);
constexpr EncounterParamSpec kPrincessNoAscendHpParam =
    OptionalParam("ascendHp", 1, kPrincessNoMaxPhaseHpPercent,
                  constants::kPrincessNoDefaultAscendHpPercent);
constexpr EncounterParamSpec kPrincessNoDescendHpParam =
    OptionalParam("descendHp", 1, kPrincessNoMaxPhaseHpPercent,
                  constants::kPrincessNoDefaultDescendHpPercent);

struct PrincessNoPhaseGate {
  int32_t hp_percent = 0;
  bool fired = false;
};

struct PrincessNoLitTrigram {
  PrincessNoTrigram trigram = PrincessNoTrigram::kSeal;
  uint32_t key = 0;
};

struct PrincessNoDisease {
  int32_t skill = 0;
  int32_t level = 0;
};

struct PrincessNoTeleportSlot {
  uint8_t slot = 0;
  int32_t level = 0;
};

[[nodiscard]] bool PrincessNoGateOpens(const PrincessNoPhaseGate& gate,
                                       const uint8_t hp_percent) {
  return !gate.fired && std::cmp_less_equal(hp_percent, gate.hp_percent);
}

[[nodiscard]] bool PrincessNoTeleportsTo(const wz::MobSkillLevelData& data,
                                         const int32_t point) {
  return data.x > 0 &&
         mob::IsMobTeleportIndexedPointType(static_cast<uint32_t>(data.x)) &&
         data.y == point;
}

[[nodiscard]] std::optional<PrincessNoTeleportSlot> FindPrincessNoTeleportSlot(
    const wz::MobTemplate& boss, const wz::FieldTemplate& room,
    const int32_t point) {
  if (point < 0 || !std::cmp_less(point, room.mob_teleport_points().size())) {
    return std::nullopt;
  }
  const std::span<const wz::MobSkillInfo> skills = boss.skills();
  const size_t slots = std::min(skills.size(), constants::kMaxMobSkillSlots);
  for (size_t index = 0; index < slots; ++index) {
    const wz::MobSkillInfo& entry = skills[index];
    if (entry.skill != kPrincessNoTeleportSkill ||
        !std::in_range<uint8_t>(index) ||
        !mob::MakeMobSkillSlot(boss, index, true).has_value()) {
      continue;
    }
    const wz::MobSkillLevelData* data =
        wz::SkillInfo::Get().GetMobSkillLevelData(entry.skill, entry.level);
    if (data != nullptr && PrincessNoTeleportsTo(*data, point)) {
      return PrincessNoTeleportSlot{.slot = static_cast<uint8_t>(index),
                                    .level = entry.level};
    }
  }
  return std::nullopt;
}

[[nodiscard]] const PrincessNoTrigramKind& PrincessNoKindOf(
    const PrincessNoTrigram trigram) {
  return *std::ranges::find(constants::kPrincessNoTrigramKinds, trigram,
                            &PrincessNoTrigramKind::trigram);
}

class PrincessNoEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!ReadParams(context) || !PrepareRoom(context) ||
        !PrepareTemplates(context) || !PrepareDiseases(context)) {
      return;
    }
    PrepareTeleports(context);
    if (!context.SpawnMob(room_, boss_template_, boss_x_, boss_y_,
                          mob::MobAppearType::kNormal)) {
      FailStart(context,
                std::format("Princess No {} was not queued", boss_template_));
      return;
    }
    for (size_t index = 0; index < points_.size(); ++index) {
      const int32_t npc = constants::kPrincessNoTrigramNpcs[index].template_id;
      if (!context.SpawnNpc(room_, npc, points_[index].x, points_[index].y)) {
        FailStart(context,
                  std::format("the trigram NPC {} was not queued", npc));
        return;
      }
    }
    ready_ = true;
    context.FieldNotice(
        room_, EncounterTextNotice{.text = constants::kPrincessNoAppearedText});
    LightTrigrams(context);
    util::LogInfo(
        "[Instance {}] princess no: Princess No {} in room {} at ({}, {}), "
        "seal level {}, poison level {}, doom level {}, ascends at {} %, "
        "descends at {} %",
        context.instance_id(), boss_template_, room_, boss_x_, boss_y_,
        seal_level_, poison_level_, doom_level_, ascend_.hp_percent,
        descend_.hp_percent);
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running() || field_id != room_ ||
        mob.template_id() != boss_template_ || boss_mob_id_ != 0) {
      return;
    }
    boss_mob_id_ = mob.object_id();
    WindowTeleport(context, upper_teleport_, descend_.hp_percent,
                   ascend_.hp_percent);
    WindowTeleport(context, floor_teleport_, kPrincessNoNoHpFloor,
                   descend_.hp_percent);
    util::LogInfo("[Instance {}] princess no: Princess No is object {}",
                  context.instance_id(), boss_mob_id_);
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (!ready_ || !running() || field_id != room_ || !IsBoss(mob)) {
      return;
    }
    const uint8_t hp_percent = event.hp_percent_after;
    if (PrincessNoGateOpens(ascend_, hp_percent)) {
      ascend_.fired = true;
      Ascend(context, hp_percent);
    }
    if (ascend_.fired && PrincessNoGateOpens(descend_, hp_percent)) {
      descend_.fired = true;
      Descend(context, hp_percent);
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (!ready_ || !running() || field_id != room_ || !IsBoss(mob)) {
      return;
    }
    util::LogInfo("[Instance {}] princess no: Princess No fell to {}, cleared",
                  context.instance_id(), event.last_hitter);
    ClearRoom(context);
    const std::array leftovers{EncounterLeftover{
        .field_id = room_, .template_id = 0, .leave = mob::MobLeaveType::kDie}};
    Clear(context, leftovers, {});
  }

  void OnDebuffObjCollision(EncounterContext& context,
                            const uint32_t character_id, const int32_t field_id,
                            const uint32_t key,
                            const uint32_t data_type) override {
    if (!ready_ || !running() || field_id != room_) {
      return;
    }
    const PrincessNoLitTrigram* const lit =
        std::ranges::find(lit_trigrams_, key, &PrincessNoLitTrigram::key);
    if (lit == lit_trigrams_.end() ||
        data_type != constants::kUnknownDebuffObjDataType ||
        !context.IsLivingUserIn(room_, character_id)) {
      util::LogDebug(
          "[Instance {}] princess no: trigram contact of {} with key {} and "
          "data type {} matches no lit trigram, ignored",
          context.instance_id(), character_id, key, data_type);
      return;
    }
    TriggerTrigram(context, character_id, lit->trigram);
  }

  bool ApplyUserDisease(EncounterContext& context,
                        const EncounterDisease& disease) override {
    if (!ready_ || !running() || disease.field_id != room_ ||
        disease.skill != kPrincessNoDazzleSkill ||
        disease.level != constants::kPrincessNoDazzleLevel) {
      return false;
    }
    user::User* user = context.instance().FindUser(disease.character_id);
    Field* field = context.instance().FindField(room_);
    if (user == nullptr || field == nullptr || user->field() != field ||
        user->dead()) {
      return false;
    }
    const mob::Mob* caster = field->mob_pool().Find(disease.caster);
    if (caster == nullptr || caster->dead() ||
        caster->template_id() != boss_template_) {
      return false;
    }
    const int32_t direction = caster->x() < user->position().x
                                  ? constants::kPrincessNoDazzleWalkLeft
                                  : constants::kPrincessNoDazzleWalkRight;
    SetEncounterStat(*user, stat::CharacterTemporaryStat::kAttract, direction,
                     mob::MobSkillReason(disease.skill, disease.level),
                     constants::kPrincessNoDazzleSeconds, context.now());
    return true;
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    if (!ready_) {
      return;
    }
    ClearRoom(context);
    util::LogInfo(
        "[Instance {}] princess no: the run ended, trigrams, NPCs and adds "
        "cleared",
        context.instance_id());
  }

 private:
  [[nodiscard]] bool ReadParams(EncounterContext& context) {
    if (!ReadParam(context, kPrincessNoRoomParam, room_) ||
        !ReadParam(context, kPrincessNoBossParam, boss_template_) ||
        !ReadParam(context, kPrincessNoBossXParam, boss_x_) ||
        !ReadParam(context, kPrincessNoBossYParam, boss_y_) ||
        !ReadParam(context, kPrincessNoSealLevelParam, seal_level_) ||
        !ReadParam(context, kPrincessNoPoisonLevelParam, poison_level_) ||
        !ReadParam(context, kPrincessNoDoomLevelParam, doom_level_) ||
        !ReadParam(context, kPrincessNoAscendHpParam, ascend_.hp_percent) ||
        !ReadParam(context, kPrincessNoDescendHpParam, descend_.hp_percent)) {
      return false;
    }
    if (descend_.hp_percent >= ascend_.hp_percent) {
      FailStart(context,
                std::format("she descends at {} % HP, it must be below the "
                            "{} % she ascends at",
                            descend_.hp_percent, ascend_.hp_percent));
      return false;
    }
    return true;
  }

  [[nodiscard]] bool PrepareRoom(EncounterContext& context) {
    const wz::FieldTemplate* room = wz::FieldInfo::Get().GetField(room_);
    if (room == nullptr || !IsInstanceField(context, room_)) {
      FailStart(context, std::format("the room {} is no listed Map.wz field "
                                     "of the instance",
                                     room_));
      return false;
    }
    for (const PrincessNoTrigramKind& kind :
         constants::kPrincessNoTrigramKinds) {
      if (!PrepareTrigramKind(context, *room, kind)) {
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareTrigramKind(EncounterContext& context,
                                        const wz::FieldTemplate& room,
                                        const PrincessNoTrigramKind& kind) {
    util::FixedVector<wz::TaggedObject, constants::kPrincessNoTrigramPointCount>
        found;
    for (const wz::TaggedObject& object : room.tagged_objects()) {
      if (object.tag == kind.tag && found.TryPush(object) == nullptr) {
        break;
      }
    }
    if (found.size() != kind.points) {
      FailStart(context,
                std::format("the room {} tags {} '{}' objects, it needs {}",
                            room_, found.size(), kind.tag, kind.points));
      return false;
    }
    if (wz::EffectArtInfo::Get().GetDebuffObjArt(kind.effect) == nullptr) {
      FailStart(context, std::format("Effect.wz has no DebuffObjEff/{} art",
                                     kind.effect));
      return false;
    }
    // GCC 15 -Warray-bounds flags std::sort's 16-element path on 5 slots
    std::array<wz::TaggedObject, constants::kPrincessNoTrigramPointCount>
        by_x{};
    for (size_t index = 0; index < found.size(); ++index) {
      size_t rank = 0;
      for (size_t other = 0; other < found.size(); ++other) {
        if (found[other].x < found[index].x ||
            (found[other].x == found[index].x && other < index)) {
          ++rank;
        }
      }
      by_x[rank] = found[index];
    }
    const std::span<const wz::TaggedObject> left_to_right =
        std::span(by_x).first(found.size());
    for (size_t index = 0; index < points_.size(); ++index) {
      const constants::PrincessNoTrigramNpc& npc =
          constants::kPrincessNoTrigramNpcs[index];
      if (npc.trigram == kind.trigram &&
          npc.rank_from_left < left_to_right.size()) {
        points_[index] = left_to_right[npc.rank_from_left];
      }
    }
    if (kind.trigram == PrincessNoTrigram::kPoison &&
        left_to_right.size() == power_points_.size()) {
      std::ranges::copy(left_to_right, power_points_.begin());
    }
    return true;
  }

  [[nodiscard]] bool PrepareTemplates(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    const wz::MobTemplate* boss = mobs.GetMobTemplate(boss_template_);
    if (boss == nullptr || boss->hp_tag_color() == 0) {
      FailStart(context, std::format("boss {} needs a Mob.wz template with an "
                                     "hpTagColor",
                                     boss_template_));
      return false;
    }
    for (const int32_t eel : constants::kPrincessNoEelTemplates) {
      if (mobs.GetMobTemplate(eel) == nullptr) {
        FailStart(context, std::format("Mob.wz lacks eel {}", eel));
        return false;
      }
    }
    for (const int32_t power : constants::kPrincessNoTrigramOfPowerTemplates) {
      if (mobs.GetMobTemplate(power) == nullptr) {
        FailStart(context,
                  std::format("Mob.wz lacks Trigram of Power {}", power));
        return false;
      }
    }
    for (const constants::PrincessNoTrigramNpc& npc :
         constants::kPrincessNoTrigramNpcs) {
      if (wz::NpcInfo::Get().GetNpcTemplate(npc.template_id) == nullptr) {
        FailStart(context,
                  std::format("Npc.wz lacks trigram NPC {}", npc.template_id));
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareDiseases(EncounterContext& context) {
    for (const PrincessNoTrigramKind& kind :
         constants::kPrincessNoTrigramKinds) {
      const PrincessNoDisease disease = TrigramDisease(kind.trigram);
      if (mob::GetUsableDiseaseLevel(disease.skill, disease.level) == nullptr) {
        FailStart(context,
                  std::format("the '{}' trigram's MobSkill {}/{} is no usable "
                              "disease level",
                              kind.tag, disease.skill, disease.level));
        return false;
      }
    }
    return true;
  }

  void PrepareTeleports(EncounterContext& context) {
    const wz::MobTemplate* boss =
        wz::MobInfo::Get().GetMobTemplate(boss_template_);
    const wz::FieldTemplate* room = wz::FieldInfo::Get().GetField(room_);
    if (boss == nullptr || room == nullptr) {
      return;
    }
    upper_teleport_ = FindPrincessNoTeleportSlot(
        *boss, *room, constants::kPrincessNoUpperTeleportPoint);
    floor_teleport_ = FindPrincessNoTeleportSlot(
        *boss, *room, constants::kPrincessNoFloorTeleportPoint);
    WarnIfNoTeleport(context, upper_teleport_,
                     constants::kPrincessNoUpperTeleportPoint);
    WarnIfNoTeleport(context, floor_teleport_,
                     constants::kPrincessNoFloorTeleportPoint);
  }

  void WarnIfNoTeleport(EncounterContext& context,
                        const std::optional<PrincessNoTeleportSlot>& teleport,
                        const int32_t point) const {
    if (teleport) {
      return;
    }
    util::LogWarn(
        "[Instance {}] princess no: boss {} has no MobSkill {} slot to "
        "mobTeleport point {} of room {}, she will not teleport there",
        context.instance_id(), boss_template_, kPrincessNoTeleportSkill, point,
        room_);
  }

  [[nodiscard]] PrincessNoDisease TrigramDisease(
      const PrincessNoTrigram trigram) const {
    switch (trigram) {
      case PrincessNoTrigram::kPoison:
        return {.skill = kPrincessNoPoisonSkill, .level = poison_level_};
      case PrincessNoTrigram::kDoom:
        return {.skill = kPrincessNoPoisonSkill, .level = doom_level_};
      case PrincessNoTrigram::kSeal:
        break;
    }
    return {.skill = kPrincessNoSealSkill, .level = seal_level_};
  }

  [[nodiscard]] bool IsBoss(const mob::Mob& mob) const {
    return boss_mob_id_ != 0 ? mob.object_id() == boss_mob_id_
                             : mob.template_id() == boss_template_;
  }

  [[nodiscard]] uint32_t NextTrigramKey() {
    const uint32_t key = next_key_;
    next_key_ =
        next_key_ == std::numeric_limits<uint32_t>::max() ? 1 : next_key_ + 1;
    return key;
  }

  void LightTrigrams(EncounterContext& context) {
    lit_trigrams_.clear();
    std::array<EncounterDebuffObj, constants::kPrincessNoTrigramKindCount>
        entries{};
    std::array<PrincessNoLitTrigram, constants::kPrincessNoTrigramKindCount>
        lit{};
    for (size_t index = 0; index < entries.size(); ++index) {
      const PrincessNoTrigramKind& kind =
          constants::kPrincessNoTrigramKinds[index];
      const uint32_t key = NextTrigramKey();
      entries[index] = EncounterDebuffObj{
          .key = key,
          .data_type = constants::kUnknownDebuffObjDataType,
          .tag = kind.tag,
          .effect = kind.effect,
          .kind = net::packets::field::DebuffObjKind::kPersistent,
          .duration_ms = kPrincessNoTrigramLitUntilTurnedOffMs};
      lit[index] = PrincessNoLitTrigram{.trigram = kind.trigram, .key = key};
    }
    if (!context.DebuffObjOn(room_, entries)) {
      util::LogWarn("[Instance {}] princess no: the trigrams were not queued",
                    context.instance_id());
      return;
    }
    for (const PrincessNoLitTrigram& trigram : lit) {
      lit_trigrams_.TryPush(trigram);
    }
    util::LogInfo(
        "[Instance {}] princess no: trigrams lit with keys {}, {} "
        "and {}",
        context.instance_id(), lit[0].key, lit[1].key, lit[2].key);
  }

  void TurnTrigramsOff(EncounterContext& context) {
    context.DebuffObjOff(room_);
    lit_trigrams_.clear();
  }

  void TriggerTrigram(EncounterContext& context, const uint32_t character_id,
                      const PrincessNoTrigram trigram) const {
    const PrincessNoDisease disease = TrigramDisease(trigram);
    if (!context.ApplyUserDisease(
            room_, character_id, disease.skill, disease.level,
            constants::kPrincessNoTrigramIgnoresResist,
            constants::kPrincessNoTrigramBlocksConsumables)) {
      util::LogWarn("[Instance {}] princess no: trigram '{}' on {} not applied",
                    context.instance_id(), PrincessNoKindOf(trigram).tag,
                    character_id);
      return;
    }
    util::LogDebug("[Instance {}] princess no: {} touched trigram '{}'",
                   context.instance_id(), character_id,
                   PrincessNoKindOf(trigram).tag);
  }

  void SpawnEels(EncounterContext& context) const {
    for (size_t index = 0; index < points_.size(); ++index) {
      const int32_t eel = constants::kPrincessNoEelTemplates[index];
      if (!context.SpawnMob(room_, eel, points_[index].x, points_[index].y,
                            mob::MobAppearType::kNormal)) {
        util::LogWarn("[Instance {}] princess no: eel {} not queued",
                      context.instance_id(), eel);
      }
    }
  }

  void SpawnTrigramsOfPower(EncounterContext& context) const {
    for (size_t index = 0; index < power_points_.size(); ++index) {
      const int32_t power =
          constants::kPrincessNoTrigramOfPowerTemplates[index];
      if (!context.SpawnMob(room_, power, power_points_[index].x,
                            power_points_[index].y,
                            mob::MobAppearType::kNormal)) {
        util::LogWarn(
            "[Instance {}] princess no: Trigram of Power {} not "
            "queued",
            context.instance_id(), power);
      }
    }
  }

  void RemoveAdds(EncounterContext& context) const {
    for (const int32_t eel : constants::kPrincessNoEelTemplates) {
      context.RemoveMobs(room_, eel, mob::MobLeaveType::kRemove);
    }
    for (const int32_t power : constants::kPrincessNoTrigramOfPowerTemplates) {
      context.RemoveMobs(room_, power, mob::MobLeaveType::kRemove);
    }
  }

  void WindowTeleport(EncounterContext& context,
                      const std::optional<PrincessNoTeleportSlot>& teleport,
                      const int32_t above_percent,
                      const int32_t at_most_percent) const {
    if (!teleport) {
      return;
    }
    const mob::SetSkillHpWindowAction window{
        .skill_id = kPrincessNoTeleportSkill,
        .level = teleport->level,
        .window = mob::MobSkillHpWindow{
            .above_percent = static_cast<uint8_t>(above_percent),
            .at_most_percent = static_cast<uint8_t>(at_most_percent)}};
    if (!context.RunMobAction(room_, boss_mob_id_, window)) {
      util::LogWarn(
          "[Instance {}] princess no: the hp window of {}/{} not "
          "queued",
          context.instance_id(), kPrincessNoTeleportSkill, teleport->level);
    }
  }

  void CommandTeleport(EncounterContext& context,
                       const std::optional<PrincessNoTeleportSlot>& teleport,
                       const int32_t point) const {
    if (!teleport || boss_mob_id_ == 0) {
      return;
    }
    const std::optional<mob::MobView> boss =
        context.GetMob(room_, boss_mob_id_);
    if (!boss || !boss->alive) {
      return;
    }
    if (boss->skill_pending || boss->controller == 0 || boss->cast_disabled) {
      util::LogDebug(
          "[Instance {}] princess no: teleport {}/{} to point {} not "
          "commanded while she is busy, her hp window lets her cast it",
          context.instance_id(), kPrincessNoTeleportSkill, teleport->level,
          point);
      return;
    }
    const mob::CommandSkillAction command{.slot = teleport->slot,
                                          .scripted = true};
    if (!context.RunMobAction(room_, boss_mob_id_, command)) {
      util::LogWarn(
          "[Instance {}] princess no: teleport {}/{} to point {} "
          "not queued",
          context.instance_id(), kPrincessNoTeleportSkill, teleport->level,
          point);
    }
  }

  void Ascend(EncounterContext& context, const uint8_t hp_percent) {
    TurnTrigramsOff(context);
    SpawnTrigramsOfPower(context);
    SpawnEels(context);
    CommandTeleport(context, upper_teleport_,
                    constants::kPrincessNoUpperTeleportPoint);
    util::LogInfo(
        "[Instance {}] princess no: ascended at {} % (the {} % phase), "
        "trigrams off, Trigrams of Power and eels out",
        context.instance_id(), hp_percent, ascend_.hp_percent);
  }

  void Descend(EncounterContext& context, const uint8_t hp_percent) {
    RemoveAdds(context);
    LightTrigrams(context);
    CommandTeleport(context, floor_teleport_,
                    constants::kPrincessNoFloorTeleportPoint);
    util::LogInfo(
        "[Instance {}] princess no: descended at {} % (the {} % phase), adds "
        "removed, trigrams relit",
        context.instance_id(), hp_percent, descend_.hp_percent);
  }

  void ClearRoom(EncounterContext& context) {
    TurnTrigramsOff(context);
    for (const constants::PrincessNoTrigramNpc& npc :
         constants::kPrincessNoTrigramNpcs) {
      context.RemoveNpc(room_, npc.template_id);
    }
    RemoveAdds(context);
  }

  bool ready_ = false;
  int32_t room_ = 0;
  int32_t boss_template_ = 0;
  ObjectId boss_mob_id_ = 0;
  int32_t boss_x_ = 0;
  int32_t boss_y_ = 0;
  int32_t seal_level_ = 0;
  int32_t poison_level_ = 0;
  int32_t doom_level_ = 0;
  PrincessNoPhaseGate ascend_;
  PrincessNoPhaseGate descend_;
  std::optional<PrincessNoTeleportSlot> upper_teleport_;
  std::optional<PrincessNoTeleportSlot> floor_teleport_;
  std::array<wz::TaggedObject, constants::kPrincessNoTrigramPointCount>
      points_{};
  std::array<wz::TaggedObject, constants::kPrincessNoPoisonPointCount>
      power_points_{};
  util::FixedVector<PrincessNoLitTrigram,
                    constants::kPrincessNoTrigramKindCount>
      lit_trigrams_;
  uint32_t next_key_ = 1;
};

}  // namespace

LONEMS_ENCOUNTER(PrincessNoEncounter, constants::kPrincessNoFirstFloor);
LONEMS_ENCOUNTER_DISEASE(mob::MobSkillId::kDazzle,
                         constants::kPrincessNoDazzleLevel);

}  // namespace lonems::game::field
