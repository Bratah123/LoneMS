#include <algorithm>
#include <array>
#include <cstdint>

#include "game/constants/boss_constants.h"
#include "game/field/encounter/encounter.h"
#include "game/field/object_slots.h"
#include "game/mob/mob.h"
#include "game/mob/mob_behavior.h"

namespace lonems::game::field {

namespace {

constexpr int32_t kHorntailCaveField = 240060200;
// The entry field, as encounter actions name it
constexpr int32_t kCave = 0;
// removeAfter 1, reviving the eight parts and the sink
constexpr int32_t kHorntailSpawner = 8810026;
// Max HP 2.09B, the sum of the parts' max HP, no skills
constexpr int32_t kHorntailSink = 8810018;
constexpr std::array<int32_t, 8> kHorntailParts{
    8810002, 8810003, 8810004, 8810005, 8810006, 8810007, 8810008, 8810009};
// Each part revives into one of these shells
constexpr std::array<int32_t, 8> kHorntailShells{
    8810010, 8810011, 8810012, 8810013, 8810014, 8810015, 8810016, 8810017};

[[nodiscard]] bool IsHorntailPart(const int32_t template_id) {
  return std::ranges::contains(kHorntailParts, template_id);
}

// What a part loses also comes off the sink, whose death ends the fight
class HorntailEncounter final : public Encounter {
 public:
  void OnStart(EncounterContext& context) override {
    context.SpawnMob(kCave, kHorntailSpawner, constants::kHorntailSpawnX,
                     constants::kHorntailSpawnY, mob::MobAppearType::kNormal);
    context.ShowTimeLeft(kCave, EncounterNotice::kHorntailCaveClosure);
  }

  void OnMobSpawn([[maybe_unused]] EncounterContext& context,
                  const mob::Mob& mob, const int32_t field_id) override {
    if (mob.template_id() == kHorntailSink) {
      sink_ = mob.object_id();
      sink_field_ = field_id;
    }
  }

  void OnMobDamaged(EncounterContext& context, const mob::Mob& mob,
                    [[maybe_unused]] const int32_t field_id,
                    const mob::MobDamagedEvent& event) override {
    if (IsHorntailPart(mob.template_id())) {
      ToSink(context, event.dealt, event.attacker);
    }
  }

  void OnMobDie(EncounterContext& context, const mob::Mob& mob,
                const int32_t field_id,
                const mob::MobDeathEvent& event) override {
    if (IsHorntailPart(mob.template_id())) {
      ToSink(context, event.dealt, event.last_hitter);
      return;
    }
    if (mob.object_id() != sink_ || finished_) {
      return;
    }
    finished_ = true;
    for (const int32_t part : kHorntailParts) {
      context.RemoveMobs(field_id, part, mob::MobLeaveType::kNoAnimation);
    }
    for (const int32_t shell : kHorntailShells) {
      context.RemoveMobs(field_id, shell, mob::MobLeaveType::kNoAnimation);
    }
    context.DestroyClock(field_id);
    context.End(EncounterResult::kCleared);
  }

  bool AllowRevive([[maybe_unused]] EncounterContext& context,
                   [[maybe_unused]] const mob::Mob& dead,
                   [[maybe_unused]] const int32_t field_id,
                   [[maybe_unused]] const int32_t revive_template_id) override {
    return !finished_;
  }

 private:
  void ToSink(EncounterContext& context, const int64_t dealt,
              const uint32_t attacker) const {
    if (sink_ != 0 && !finished_ && dealt > 0) {
      context.DamageMob(sink_field_, sink_, dealt, attacker);
    }
  }

  ObjectId sink_ = 0;
  int32_t sink_field_ = 0;
  bool finished_ = false;
};

}  // namespace

LONEMS_ENCOUNTER(HorntailEncounter, kHorntailCaveField);

}  // namespace lonems::game::field
