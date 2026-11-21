#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "game/constants/boss/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/encounter/encounter_util.h"
#include "game/field/field_data.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_skill.h"
#include "net/packets/user/user_packet.h"
#include "util/log.h"
#include "wz/field_info.h"
#include "wz/mob_info.h"
#include "wz/skill_info.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kNormalHillaCorridor = 262030100;
constexpr int32_t kHardHillaCorridor = 262031100;
constexpr int32_t kHillaBossRoomFieldType = 45;
constexpr std::string_view kHillaBackPortalName = "st00";
constexpr size_t kMaxHillaAltarTemplates = 4;
constexpr EncounterNotice kHillaAltarNotice{EncounterTextNotice{
    .text = "Hilla's altar has been summoned! You must destroy it "
            "immediately if you wish to win this battle."}};
constexpr size_t kHillaCorridorCount = 2;
constexpr std::string_view kHillaCorridorExitPortalName = "next00";
constexpr std::string_view kHillaArrivalPortalName = "sp";
constexpr int32_t kHillaBloodfangOffsetFromPortal = 560;
constexpr int32_t kHillaBloodfangSummonEffect = 43;
constexpr int64_t kMaxHillaBloodfangCount = 8;
constexpr std::array<std::string_view, kHillaCorridorCount>
    kHillaBloodfangParams{"bloodfang1", "bloodfang2"};
constexpr std::string_view kHillaBloodfangCountParam = "bloodfangCount";
constexpr EncounterNotice kHillaBloodfangNotice{EncounterProgressNotice{
    .text = "The Bloodfang caught your scent! Prepare for battle!"}};

struct HillaCorridor {
  int32_t field_id = 0;
  int32_t next_field_id = 0;
  uint8_t arrival_portal = 0;
  int32_t bloodfang = 0;
  int32_t wave_x = 0;
  int32_t wave_y = 0;
  bool wave_summoned = false;
};

[[nodiscard]] std::optional<int32_t> HillaInt32Param(
    const EncounterContext& context, const std::string_view key) {
  const std::optional<int64_t> value = context.Param(key);
  if (!value || !std::in_range<int32_t>(*value)) {
    return std::nullopt;
  }
  return static_cast<int32_t>(*value);
}

[[nodiscard]] bool IsHillaBossLife(const wz::FieldLife& life) {
  const wz::MobTemplate* mob = wz::MobInfo::Get().GetMobTemplate(life.id);
  return mob != nullptr && mob->hp_tag_color() != 0;
}

[[nodiscard]] size_t CountHillaBossRooms(const EncounterContext& context) {
  const wz::FieldInfo& fields = wz::FieldInfo::Get();
  return static_cast<size_t>(
      std::ranges::count_if(context.field_ids(), [&fields](const int32_t id) {
        const wz::FieldTemplate* field = fields.GetField(id);
        return field != nullptr &&
               field->field_type() == kHillaBossRoomFieldType;
      }));
}

[[nodiscard]] size_t CountHillaAbodes(const EncounterContext& context) {
  const wz::FieldInfo& fields = wz::FieldInfo::Get();
  return static_cast<size_t>(std::ranges::count_if(
      context.field_ids(), [&context, &fields](const int32_t abode) {
        return std::ranges::any_of(
            context.field_ids(), [&fields, abode](const int32_t room) {
              const wz::FieldTemplate* field = fields.GetField(room);
              return room != abode && field != nullptr &&
                     field->return_map() == abode;
            });
      }));
}

class HillaEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    if (!Prepare(context)) {
      return;
    }
    ready_ = true;
    util::LogInfo(
        "[Instance {}] hilla: corridors {} and {}, boss room {}, abode {}, {} "
        "abodes in all, Hilla {}, {} altar templates, {} bloodfangs {} and {} "
        "per wave",
        context.instance_id(), corridors_[0].field_id, corridors_[1].field_id,
        boss_room_, boss_abode_, CountHillaAbodes(context), hilla_template_,
        altar_count_, bloodfang_count_, corridors_[0].bloodfang,
        corridors_[1].bloodfang);
  }

  void OnUserEnter([[maybe_unused]] EncounterContext& context,
                   [[maybe_unused]] const uint32_t character_id,
                   const int32_t field_id) override {
    if (ready_ && field_id == boss_room_) {
      boss_room_entered_ = true;
    }
  }

  void OnMobSpawn(EncounterContext& context, const mob::Mob& mob,
                  const int32_t field_id) override {
    if (!ready_ || !running() || field_id != boss_room_) {
      return;
    }
    boss_room_entered_ = true;
    if (mob.template_id() == hilla_template_) {
      if (hilla_mob_id_ == 0) {
        hilla_mob_id_ = mob.object_id();
        util::LogInfo("[Instance {}] hilla: Hilla {} is object {} in field {}",
                      context.instance_id(), hilla_template_, hilla_mob_id_,
                      field_id);
      }
      return;
    }
    if (std::ranges::contains(altars(), mob.template_id())) {
      context.FieldNotice(boss_room_, kHillaAltarNotice);
      util::LogDebug("[Instance {}] hilla: altar {} summoned in field {}",
                     context.instance_id(), mob.template_id(), field_id);
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                [[maybe_unused]] const mob::MobDeathEvent& event) override {
    if (!ready_ || !running() || field_id != boss_room_) {
      return;
    }
    const bool is_hilla = hilla_mob_id_ != 0
                              ? mob.object_id() == hilla_mob_id_
                              : mob.template_id() == hilla_template_;
    if (!is_hilla) {
      return;
    }
    util::LogInfo("[Instance {}] hilla: Hilla {} died in field {}, cleared",
                  context.instance_id(), hilla_template_, field_id);
    const std::array leftovers{
        EncounterLeftover{.field_id = boss_room_,
                          .template_id = 0,
                          .leave = mob::MobLeaveType::kDie}};
    Clear(context, leftovers, {});
  }

  void OnSignal(EncounterContext& context,
                [[maybe_unused]] const ObjectId mob_id, const int32_t field_id,
                const int32_t signal, const int64_t value) override {
    if (!ready_ || !running()) {
      return;
    }
    switch (signal) {
      case constants::kHillaBackSignal:
        OnBackSignal(context, field_id, value);
        return;
      case constants::kHillaNextRoomSignal:
        OnNextRoomSignal(context, field_id, value);
        return;
      default:
        util::LogDebug("[Instance {}] hilla: unknown signal {}, ignored",
                       context.instance_id(), signal);
        return;
    }
  }

  void OnEnd(EncounterContext& context,
             [[maybe_unused]] const FieldInstanceEndReason reason) override {
    if (ready_ && boss_room_entered_) {
      context.ReleaseVampDeath(boss_room_);
    }
  }

 private:
  [[nodiscard]] std::span<const int32_t> altars() const {
    return std::span(altars_).first(altar_count_);
  }

  [[nodiscard]] HillaCorridor* FindCorridor(const int32_t field_id) {
    const auto found =
        std::ranges::find(corridors_, field_id, &HillaCorridor::field_id);
    return found != corridors_.end() ? &*found : nullptr;
  }

  void OnNextRoomSignal(EncounterContext& context, const int32_t field_id,
                        const int64_t value) {
    const std::optional<uint32_t> character_id =
        SignalingUser(context, field_id, value);
    if (!character_id) {
      util::LogDebug(
          "[Instance {}] hilla: next signal in field {} names {}, who is no "
          "living user there, ignored",
          context.instance_id(), field_id, value);
      return;
    }
    HillaCorridor* corridor = FindCorridor(field_id);
    if (corridor == nullptr) {
      util::LogDebug(
          "[Instance {}] hilla: {} sent the next signal from field {}, not a "
          "corridor, ignored",
          context.instance_id(), *character_id, field_id);
      return;
    }
    if (const size_t mobs = context.CountMobs(field_id, 0); mobs > 0) {
      util::LogDebug(
          "[Instance {}] hilla: {} sent the next signal in corridor {} with {} "
          "mobs alive, ignored",
          context.instance_id(), *character_id, field_id, mobs);
      return;
    }
    if (!corridor->wave_summoned) {
      SummonBloodfangs(context, *corridor, *character_id);
      return;
    }
    context.WarpUsers(*character_id, corridor->next_field_id,
                      corridor->arrival_portal, true);
  }

  void SummonBloodfangs(EncounterContext& context, HillaCorridor& corridor,
                        const uint32_t character_id) const {
    corridor.wave_summoned = true;
    constexpr auto kAppear =
        static_cast<mob::MobAppearType>(kHillaBloodfangSummonEffect);
    for (int64_t index = 0; index < bloodfang_count_; ++index) {
      context.SpawnMob(corridor.field_id, corridor.bloodfang, corridor.wave_x,
                       corridor.wave_y, kAppear);
    }
    context.FieldNotice(corridor.field_id, kHillaBloodfangNotice);
    util::LogInfo(
        "[Instance {}] hilla: {} woke {} bloodfangs {} at ({}, {}) in "
        "corridor {}",
        context.instance_id(), character_id, bloodfang_count_,
        corridor.bloodfang, corridor.wave_x, corridor.wave_y,
        corridor.field_id);
  }

  void OnBackSignal(EncounterContext& context, const int32_t field_id,
                    const int64_t value) {
    const std::optional<uint32_t> character_id =
        SignalingUser(context, field_id, value);
    if (!character_id) {
      util::LogDebug(
          "[Instance {}] hilla: back signal in field {} names {}, who is no "
          "living user there, ignored",
          context.instance_id(), field_id, value);
      return;
    }
    if (field_id != boss_abode_) {
      util::LogDebug(
          "[Instance {}] hilla: {} sent the back signal from field {}, not "
          "the abode {}, refused",
          context.instance_id(), *character_id, field_id, boss_abode_);
      context.RefuseTransfer(
          *character_id,
          net::packets::field::TransferFieldReqIgnoredCode::kPortalClosed);
      return;
    }
    context.WarpUsers(*character_id, boss_room_, back_portal_, true);
  }

  [[nodiscard]] bool Prepare(EncounterContext& context) {
    const size_t boss_rooms = CountHillaBossRooms(context);
    const std::optional<int32_t> boss_room =
        FindFieldByType(context, kHillaBossRoomFieldType);
    if (boss_rooms != 1 || !boss_room) {
      FailStart(context, std::format("the event lists {} fields of type {}, "
                                     "it needs one",
                                     boss_rooms, kHillaBossRoomFieldType));
      return false;
    }
    boss_room_ = *boss_room;
    const wz::FieldTemplate* room = wz::FieldInfo::Get().GetField(boss_room_);
    if (room == nullptr) {
      FailStart(context, std::format("Map.wz lacks field {}", boss_room_));
      return false;
    }
    return PrepareAbode(context, *room) && PrepareHilla(context) &&
           PrepareAltars(context) && PrepareCorridors(context) &&
           PrepareBloodfangs(context);
  }

  [[nodiscard]] bool PrepareCorridors(EncounterContext& context) {
    const wz::FieldInfo& fields = wz::FieldInfo::Get();
    size_t found = 0;
    for (const int32_t field_id : context.field_ids()) {
      const wz::FieldTemplate* field = fields.GetField(field_id);
      if (field == nullptr ||
          field->GetPortalByName(kHillaCorridorExitPortalName) == nullptr) {
        continue;
      }
      if (found == kHillaCorridorCount) {
        FailStart(context, std::format("the event lists over {} fields with a "
                                       "{} portal",
                                       kHillaCorridorCount,
                                       kHillaCorridorExitPortalName));
        return false;
      }
      corridors_[found++].field_id = field_id;
    }
    if (found != kHillaCorridorCount) {
      FailStart(context,
                std::format("the event lists {} fields with a {} portal, it "
                            "needs {}",
                            found, kHillaCorridorExitPortalName,
                            kHillaCorridorCount));
      return false;
    }
    for (size_t index = 0; index < kHillaCorridorCount; ++index) {
      const int32_t next = index + 1 < kHillaCorridorCount
                               ? corridors_[index + 1].field_id
                               : boss_room_;
      if (!PrepareCorridor(context, corridors_[index], next)) {
        return false;
      }
    }
    return true;
  }

  [[nodiscard]] bool PrepareCorridor(EncounterContext& context,
                                     HillaCorridor& corridor,
                                     const int32_t next_field_id) {
    const wz::FieldInfo& fields = wz::FieldInfo::Get();
    const wz::FieldTemplate* field = fields.GetField(corridor.field_id);
    const wz::FieldTemplate* next = fields.GetField(next_field_id);
    const wz::Portal* arrival =
        next != nullptr ? next->GetPortalByName(kHillaArrivalPortalName)
                        : nullptr;
    if (field == nullptr || arrival == nullptr ||
        !std::in_range<uint8_t>(arrival->sn)) {
      FailStart(context, std::format("the room {} after corridor {} has no {} "
                                     "portal",
                                     next_field_id, corridor.field_id,
                                     kHillaArrivalPortalName));
      return false;
    }
    const wz::Portal* exit =
        field->GetPortalByName(kHillaCorridorExitPortalName);
    const int32_t wave_x = exit->x - kHillaBloodfangOffsetFromPortal;
    if (!std::in_range<int16_t>(wave_x) || !std::in_range<int16_t>(exit->y) ||
        !GetFootholdUnderneath(*field, wave_x, exit->y)) {
      FailStart(context,
                std::format("corridor {} has no floor at ({}, {}) for the "
                            "bloodfangs",
                            corridor.field_id, wave_x, exit->y));
      return false;
    }
    corridor.next_field_id = next_field_id;
    corridor.arrival_portal = static_cast<uint8_t>(arrival->sn);
    corridor.wave_x = wave_x;
    corridor.wave_y = exit->y;
    return true;
  }

  [[nodiscard]] bool PrepareBloodfangs(EncounterContext& context) {
    const std::optional<int64_t> count =
        context.Param(kHillaBloodfangCountParam);
    if (!count || *count <= 0 || *count > kMaxHillaBloodfangCount) {
      FailStart(context, std::format("the event lacks a {} param from 1 to {}",
                                     kHillaBloodfangCountParam,
                                     kMaxHillaBloodfangCount));
      return false;
    }
    bloodfang_count_ = *count;
    for (size_t index = 0; index < kHillaCorridorCount; ++index) {
      const std::optional<int32_t> bloodfang =
          HillaInt32Param(context, kHillaBloodfangParams[index]);
      if (!bloodfang ||
          wz::MobInfo::Get().GetMobTemplate(*bloodfang) == nullptr) {
        FailStart(context,
                  std::format("the event lacks a {} param naming a Mob.wz "
                              "template",
                              kHillaBloodfangParams[index]));
        return false;
      }
      corridors_[index].bloodfang = *bloodfang;
    }
    return true;
  }

  [[nodiscard]] bool PrepareAbode(EncounterContext& context,
                                  const wz::FieldTemplate& room) {
    const int32_t abode = room.return_map();
    if (abode == boss_room_ || !IsInstanceField(context, abode)) {
      FailStart(context,
                std::format("the returnMap {} of boss room {} is not a listed "
                            "abode",
                            abode, boss_room_));
      return false;
    }
    if (context.entry_field_id() == boss_room_ ||
        context.entry_field_id() == abode) {
      FailStart(context,
                std::format("the entry field {} is the boss room or its abode",
                            context.entry_field_id()));
      return false;
    }
    const wz::Portal* back = room.GetPortalByName(kHillaBackPortalName);
    if (back == nullptr || !std::in_range<uint8_t>(back->sn)) {
      FailStart(context, std::format("boss room {} has no {} portal",
                                     boss_room_, kHillaBackPortalName));
      return false;
    }
    boss_abode_ = abode;
    back_portal_ = static_cast<uint8_t>(back->sn);
    return true;
  }

  [[nodiscard]] bool PrepareHilla(EncounterContext& context) {
    const wz::FieldLife* hilla = FindLifeMob(boss_room_, IsHillaBossLife);
    if (hilla == nullptr) {
      FailStart(context, std::format("boss room {} has no life mob with an "
                                     "hpTagColor",
                                     boss_room_));
      return false;
    }
    hilla_template_ = hilla->id;
    return true;
  }

  [[nodiscard]] bool PrepareAltars(EncounterContext& context) {
    const wz::MobInfo& mobs = wz::MobInfo::Get();
    const wz::MobTemplate* hilla = mobs.GetMobTemplate(hilla_template_);
    if (hilla == nullptr) {
      FailStart(context, std::format("Mob.wz lacks Hilla {}", hilla_template_));
      return false;
    }
    for (const wz::MobSkillInfo& skill : hilla->skills()) {
      if (skill.skill != static_cast<int32_t>(mob::MobSkillId::kSummon)) {
        continue;
      }
      const wz::MobSkillLevelData* level =
          wz::SkillInfo::Get().GetMobSkillLevelData(skill.skill, skill.level);
      if (level == nullptr) {
        continue;
      }
      for (const int32_t summon : level->summons) {
        if (!AddAltar(context, mobs, summon)) {
          return false;
        }
      }
    }
    return true;
  }

  [[nodiscard]] bool AddAltar(EncounterContext& context,
                              const wz::MobInfo& mobs, const int32_t summon) {
    const wz::MobTemplate* summoned = mobs.GetMobTemplate(summon);
    if (summoned == nullptr || summoned->remove_after() <= 0 ||
        std::ranges::contains(altars(), summon)) {
      return true;
    }
    if (altar_count_ == kMaxHillaAltarTemplates) {
      FailStart(context, std::format("Hilla {} summons over {} altar templates",
                                     hilla_template_, kMaxHillaAltarTemplates));
      return false;
    }
    altars_[altar_count_++] = summon;
    return true;
  }

  bool ready_ = false;
  bool boss_room_entered_ = false;
  int32_t boss_room_ = 0;
  int32_t boss_abode_ = 0;
  uint8_t back_portal_ = 0;
  int32_t hilla_template_ = 0;
  ObjectId hilla_mob_id_ = 0;
  std::array<int32_t, kMaxHillaAltarTemplates> altars_{};
  size_t altar_count_ = 0;
  std::array<HillaCorridor, kHillaCorridorCount> corridors_{};
  int64_t bloodfang_count_ = 0;
};

}  // namespace

LONEMS_ENCOUNTER(HillaEncounter, kNormalHillaCorridor, kHardHillaCorridor);

}  // namespace lonems::game::field
